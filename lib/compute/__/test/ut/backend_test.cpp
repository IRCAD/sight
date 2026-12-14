/************************************************************************
 *
 * Copyright (C) 2026 IRCAD France
 *
 * This file is part of Sight.
 *
 * Sight is free software: you can redistribute it and/or modify it under
 * the terms of the GNU Lesser General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * Sight is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public
 * License along with Sight. If not, see <https://www.gnu.org/licenses/>.
 *
 ***********************************************************************/

#include <compute/__/backend/detail/registry.hpp>
#include <compute/__/backend/operation_provider.hpp>
#include <compute/__/backend/registration.hpp>
#include <compute/__/backend/runtime.hpp>
#include <compute/__/backend/types.hpp>
#include <compute/__/extension/kernel.hpp>

#include <core/macros.hpp>
#include <core/thread/worker.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <atomic>
#include <future>
#include <latch>
#include <memory>
#include <optional>
#include <stdexcept>
#include <utility>
#include <vector>

namespace sight::compute::ut
{

namespace
{

//------------------------------------------------------------------------------

struct registry_fixture
{
    registry_fixture()
    {
        auto& reg = detail::get_backend_registry();
        std::scoped_lock lock(reg.mutex);
        reg.kernels_parsed = true;
        reg.kokkos_runtime_owner.reset();
        reg.active_kokkos_runtime_users     = 0;
        reg.kokkos_runtime_accepting_users  = false;
        reg.kokkos_runtime_shutdown_started = false;
    }
};

} // namespace

// Isolate dispatch tests from installed plugins by supplying declarations and instrumented factories.
static void declare_test_kernel(
    backend_t _backend,
    std::string_view _operation,
    std::shared_ptr<operation_provider> _provider,
    std::optional<kokkos_provider_t> _runtime = std::nullopt
)
{
    const auto implementation = std::string(_operation) + "." + std::string(to_string(_backend));
    auto& reg                 = detail::get_backend_registry();
    {
        std::scoped_lock lock(reg.mutex);
        reg.kernels_parsed = true;
        if(std::ranges::any_of(
               reg.kernels,
               [&](const auto& _info)
            {
                return _info.backend == _backend && _info.operation == _operation;
            }))
        {
            throw std::logic_error("Duplicate test kernel declaration");
        }

        reg.kernels.push_back(
            {
                .operation      = std::string(_operation),
                .implementation = implementation,
                .backend        = _backend,
                .runtime        = _runtime,
                .module         = nullptr
            });
    }

    extension::kernel::add_factory(implementation, [provider = std::move(_provider)]{return provider;});
}

//------------------------------------------------------------------------------

static void remove_test_kernel(backend_t _backend, std::string_view _operation)
{
    auto& reg = detail::get_backend_registry();
    decltype(reg.kernel_factories)::node_type removed;
    {
        std::scoped_lock lock(reg.mutex);
        std::erase_if(
            reg.kernels,
            [&](const auto& _info)
            {
                return _info.backend == _backend && _info.operation == _operation;
            });
        removed = reg.kernel_factories.extract(std::string(_operation) + "." + std::string(to_string(_backend)));
    }
}

namespace
{

//------------------------------------------------------------------------------

class stub_custom_operation final : public operation_provider
{
public:

    SIGHT_DECLARE_CLASS(stub_custom_operation, operation_provider);

    //------------------------------------------------------------------------------

    [[nodiscard]] static int value()
    {
        return 42;
    }
};

class incompatible_custom_operation final : public operation_provider
{
public:

    SIGHT_DECLARE_CLASS(incompatible_custom_operation, operation_provider);
};

class reentrant_destruction_probe
{
public:

    explicit reentrant_destruction_probe(bool& _destroyed) :
        m_destroyed(_destroyed)
    {
    }

    ~reentrant_destruction_probe() noexcept
    {
        static_cast<void>(available(backend_t::cpu));
        m_destroyed = true;
    }

private:

    bool& m_destroyed;
};

class reentrant_destruction_provider final : public operation_provider
{
public:

    SIGHT_DECLARE_CLASS(reentrant_destruction_provider, operation_provider);

    explicit reentrant_destruction_provider(bool& _destroyed) :
        m_probe(std::make_shared<reentrant_destruction_probe>(_destroyed))
    {
    }

private:

    std::shared_ptr<reentrant_destruction_probe> m_probe;
};

} // namespace

} // namespace sight::compute::ut

namespace sight::compute::ut
{

namespace
{

class guarded_custom_operation final : public operation_provider
{
public:

    SIGHT_DECLARE_CLASS(guarded_custom_operation, operation_provider);

    //------------------------------------------------------------------------------

    void execute(bool _fail = false)
    {
        ++m_calls;
        if(_fail)
        {
            throw std::runtime_error("Custom operation failed");
        }
    }

    unsigned m_calls {};
};

class blocking_custom_operation final : public operation_provider
{
public:

    SIGHT_DECLARE_CLASS(blocking_custom_operation, operation_provider);

    blocking_custom_operation(std::latch& _started, std::latch& _continue) :
        m_started(_started),
        m_continue(_continue)
    {
    }

    //------------------------------------------------------------------------------

    void execute()
    {
        if(m_call_count.fetch_add(1) == 0)
        {
            m_started.count_down();
            m_continue.wait();
        }
    }

    //------------------------------------------------------------------------------

    [[nodiscard]] std::size_t call_count() const noexcept
    {
        return m_call_count.load();
    }

private:

    std::latch& m_started;
    std::latch& m_continue;
    std::atomic_size_t m_call_count {0};
};

class scoped_backend_runtime
{
public:

    explicit scoped_backend_runtime(backend_t _backend) :
        m_backend(_backend),
        m_was_available(available(_backend))
    {
        register_backend_runtime(_backend);
    }

    scoped_backend_runtime(const scoped_backend_runtime&)            = delete;
    scoped_backend_runtime& operator=(const scoped_backend_runtime&) = delete;

    ~scoped_backend_runtime()
    {
        if(!m_was_available)
        {
            unregister_backend_runtime(m_backend);
        }
    }

private:

    backend_t m_backend;
    bool m_was_available;
};

class scoped_custom_operation
{
public:

    scoped_custom_operation(
        backend_t _backend,
        std::shared_ptr<stub_custom_operation> _provider,
        std::optional<kokkos_provider_t> _runtime = std::nullopt
    ) :
        m_backend(_backend)
    {
        declare_test_kernel(m_backend, stub_custom_operation::classname(), std::move(_provider), _runtime);
    }

    scoped_custom_operation(const scoped_custom_operation&)            = delete;
    scoped_custom_operation& operator=(const scoped_custom_operation&) = delete;

    ~scoped_custom_operation()
    {
        remove_test_kernel(m_backend, stub_custom_operation::classname());
    }

private:

    backend_t m_backend;
};

class scoped_kokkos_worker
{
public:

    scoped_kokkos_worker()
    {
        detail::set_kokkos_worker(m_worker);
    }

    scoped_kokkos_worker(const scoped_kokkos_worker&)            = delete;
    scoped_kokkos_worker& operator=(const scoped_kokkos_worker&) = delete;

    ~scoped_kokkos_worker()
    {
        detail::set_kokkos_worker(nullptr);
        m_worker->stop();
    }

    //------------------------------------------------------------------------------

    [[nodiscard]] auto thread_id() const
    {
        return m_worker->get_thread_id();
    }

private:

    const core::thread::worker::sptr m_worker = core::thread::worker::make();
};

} // namespace

} // namespace sight::compute::ut

// ===========================================================================
// to_string
// ===========================================================================

TEST_SUITE("sight::compute::to_string")
{
    TEST_CASE_FIXTURE(sight::compute::ut::registry_fixture, "cpu")
    {
        CHECK_EQ(sight::compute::to_string(sight::compute::backend_t::cpu), "cpu");
    }

    TEST_CASE_FIXTURE(sight::compute::ut::registry_fixture, "cuda")
    {
        CHECK_EQ(sight::compute::to_string(sight::compute::backend_t::cuda), "cuda");
    }

    TEST_CASE_FIXTURE(sight::compute::ut::registry_fixture, "sycl")
    {
        CHECK_EQ(sight::compute::to_string(sight::compute::backend_t::sycl), "sycl");
    }

    TEST_CASE_FIXTURE(sight::compute::ut::registry_fixture, "hip")
    {
        CHECK_EQ(sight::compute::to_string(sight::compute::backend_t::hip), "hip");
    }
}

// ===========================================================================
// operation provider registration / available
// ===========================================================================

TEST_SUITE("sight::compute::registry")
{
    TEST_CASE_FIXTURE(sight::compute::ut::registry_fixture, "parses_backend_names_without_registration")
    {
        CHECK_EQ(sight::compute::backend("cuda"), sight::compute::backend_t::cuda);
        CHECK_EQ(sight::compute::backend("cpu"), sight::compute::backend_t::cpu);
        CHECK_EQ(sight::compute::backend("threads"), sight::compute::backend_t::threads);
        CHECK_EQ(sight::compute::backend("hip"), sight::compute::backend_t::hip);
        CHECK_EQ(sight::compute::backend("sycl"), sight::compute::backend_t::sycl);
        CHECK_FALSE(sight::compute::available(sight::compute::backend_t::cuda));
        CHECK_THROWS_AS(sight::compute::backend("unknown-test"), std::invalid_argument);
    }

    TEST_CASE_FIXTURE(sight::compute::ut::registry_fixture, "available_returns_false_for_unregistered_backend")
    {
        CHECK_FALSE(sight::compute::available(sight::compute::backend_t::sycl));
        CHECK_FALSE(sight::compute::available(sight::compute::backend_t::hip));
    }

    TEST_CASE_FIXTURE(sight::compute::ut::registry_fixture, "factory_destruction_can_reenter_runtime_registry")
    {
        constexpr auto backend = sight::compute::backend_t::threads;
        bool destroyed         = false;
        auto provider          = std::make_shared<sight::compute::ut::reentrant_destruction_provider>(destroyed);
        sight::compute::ut::declare_test_kernel(
            backend,
            sight::compute::ut::reentrant_destruction_provider::classname(),
            provider
        );
        provider.reset();

        sight::compute::ut::remove_test_kernel(
            backend,
            sight::compute::ut::reentrant_destruction_provider::classname()
        );

        CHECK(destroyed);
    }

    TEST_CASE_FIXTURE(sight::compute::ut::registry_fixture, "kokkos_runtime_cannot_be_reassigned_or_reinitialized")
    {
        CHECK_FALSE(sight::compute::kokkos_runtime_owner().has_value());
        sight::compute::acquire_kokkos_runtime(sight::compute::kokkos_provider_t::cuda);
        CHECK_EQ(sight::compute::kokkos_runtime_owner(), sight::compute::kokkos_provider_t::cuda);
        CHECK_THROWS_AS(
            sight::compute::acquire_kokkos_runtime(sight::compute::kokkos_provider_t::host),
            std::logic_error
        );
        CHECK_THROWS_AS(
            sight::compute::acquire_kokkos_runtime(sight::compute::kokkos_provider_t::cuda),
            std::logic_error
        );
        CHECK_EQ(sight::compute::kokkos_runtime_owner(), sight::compute::kokkos_provider_t::cuda);
    }

    TEST_CASE_FIXTURE(sight::compute::ut::registry_fixture, "kokkos_gpu_operations_run_on_owner_thread")
    {
        using sight::compute::backend_t;
        using sight::compute::extension::dispatch;
        using sight::compute::ut::stub_custom_operation;
        constexpr auto runtime = sight::compute::kokkos_provider_t::cuda;
        const sight::compute::ut::scoped_custom_operation cuda(
            backend_t::cuda,
            std::make_shared<stub_custom_operation>(),
            runtime
        );
        const sight::compute::ut::scoped_custom_operation cpu(
            backend_t::cpu,
            std::make_shared<stub_custom_operation>()
        );
        const sight::compute::ut::scoped_backend_runtime cuda_backend(backend_t::cuda);
        const sight::compute::ut::scoped_backend_runtime cpu_backend(backend_t::cpu);
        const sight::compute::ut::scoped_kokkos_worker worker;
        sight::compute::acquire_kokkos_runtime(runtime);
        sight::compute::activate_kokkos_runtime(runtime);

        using sight::core::thread::get_current_thread_id;
        const auto caller  = get_current_thread_id();
        auto cuda_thread   = caller;
        auto nested_thread = caller;
        dispatch<stub_custom_operation>(
            backend_t::cuda,
            [&](stub_custom_operation&)
        {
            cuda_thread = get_current_thread_id();
            dispatch<stub_custom_operation>(
                backend_t::cuda,
                [&](stub_custom_operation&){nested_thread = get_current_thread_id();});
        });
        CHECK_EQ(cuda_thread, worker.thread_id());
        CHECK_EQ(nested_thread, worker.thread_id());

        auto cpu_thread = worker.thread_id();
        dispatch<stub_custom_operation>(
            backend_t::cpu,
            [&](stub_custom_operation&){cpu_thread = get_current_thread_id();});
        CHECK_EQ(cpu_thread, caller);
        sight::compute::close_kokkos_runtime(runtime);
        sight::compute::wait_for_kokkos_runtime_users(runtime);
    }

    TEST_CASE_FIXTURE(sight::compute::ut::registry_fixture, "custom_kokkos_operation_releases_use_after_exception")
    {
        using sight::compute::backend_t;
        using sight::compute::extension::dispatch;
        using sight::compute::ut::guarded_custom_operation;
        constexpr auto runtime = sight::compute::kokkos_provider_t::host;
        auto operation         = std::make_shared<guarded_custom_operation>();
        sight::compute::ut::declare_test_kernel(
            backend_t::threads,
            guarded_custom_operation::classname(),
            operation,
            runtime
        );
        const sight::compute::ut::scoped_backend_runtime backend(backend_t::threads);
        const auto execute = [](guarded_custom_operation& _operation){_operation.execute();};
        CHECK_THROWS_AS(dispatch<guarded_custom_operation>(backend_t::threads, execute), std::logic_error);

        sight::compute::acquire_kokkos_runtime(runtime);
        sight::compute::activate_kokkos_runtime(runtime);
        CHECK_THROWS_AS(dispatch<guarded_custom_operation>(backend_t::threads, execute), std::logic_error);
        const sight::compute::ut::scoped_kokkos_worker worker;
        CHECK_NOTHROW(dispatch<guarded_custom_operation>(backend_t::threads, execute));
        std::size_t users_during_cleanup = 0;
        CHECK_THROWS_AS(
            dispatch<guarded_custom_operation>(
                backend_t::threads,
                [&](guarded_custom_operation& _operation)
        {
            struct cleanup_probe
            {
                std::size_t& users;

                ~cleanup_probe()
                {
                    auto& reg = sight::compute::detail::get_backend_registry();
                    std::scoped_lock lock(reg.mutex);
                    users = reg.active_kokkos_runtime_users;
                }
            };
            const cleanup_probe cleanup {users_during_cleanup};
            _operation.execute();
            _operation.execute(true);
        }),
            std::runtime_error
        );
        CHECK_EQ(users_during_cleanup, 1);
        {
            auto& reg = sight::compute::detail::get_backend_registry();
            std::scoped_lock lock(reg.mutex);
            CHECK_EQ(reg.active_kokkos_runtime_users, std::size_t(0));
        }

        sight::compute::close_kokkos_runtime(runtime);
        CHECK_THROWS_AS(dispatch<guarded_custom_operation>(backend_t::threads, execute), std::logic_error);
        sight::compute::wait_for_kokkos_runtime_users(runtime);
        CHECK_EQ(operation->m_calls, 3);
        sight::compute::ut::remove_test_kernel(backend_t::threads, guarded_custom_operation::classname());
    }

    TEST_CASE_FIXTURE(sight::compute::ut::registry_fixture, "kokkos_shutdown_waits_for_provider_calls")
    {
        using sight::compute::backend_t;
        using sight::compute::extension::dispatch;
        using sight::compute::ut::blocking_custom_operation;
        constexpr auto runtime = sight::compute::kokkos_provider_t::host;
        std::latch call_started(1);
        std::latch continue_call(1);
        auto provider = std::make_shared<sight::compute::ut::blocking_custom_operation>(call_started, continue_call);
        sight::compute::ut::declare_test_kernel(
            backend_t::threads,
            blocking_custom_operation::classname(),
            provider,
            runtime
        );
        const sight::compute::ut::scoped_backend_runtime backend(backend_t::threads);

        const sight::compute::ut::scoped_kokkos_worker worker;
        sight::compute::acquire_kokkos_runtime(runtime);
        sight::compute::activate_kokkos_runtime(runtime);
        auto operation = std::async(
            std::launch::async,
            []
        {
            dispatch<blocking_custom_operation>(
                backend_t::threads,
                [](blocking_custom_operation& _provider)
            {
                _provider.execute();
                // Already admitted work must complete even after shutdown closes the gate.
                _provider.execute();
            });
        });
        call_started.wait();

        sight::compute::close_kokkos_runtime(runtime);
        CHECK_THROWS_AS(
            dispatch<blocking_custom_operation>(
                backend_t::threads,
                [](blocking_custom_operation& _provider)
        {
            _provider.execute();
        }),
            std::logic_error
        );
        CHECK_EQ(provider->call_count(), std::size_t(1));
        continue_call.count_down();
        operation.get();
        CHECK_EQ(provider->call_count(), std::size_t(2));
        sight::compute::wait_for_kokkos_runtime_users(runtime);
        sight::compute::ut::remove_test_kernel(backend_t::threads, blocking_custom_operation::classname());
    }

    TEST_CASE_FIXTURE(sight::compute::ut::registry_fixture, "kokkos_runtime_use_move_releases_only_once")
    {
        constexpr auto runtime = sight::compute::kokkos_provider_t::host;
        sight::compute::acquire_kokkos_runtime(runtime);
        sight::compute::activate_kokkos_runtime(runtime);
        {
            auto use             = sight::compute::acquire_kokkos_runtime_use(runtime);
            const auto moved_use = std::move(use);
        }

        {
            auto& reg = sight::compute::detail::get_backend_registry();
            std::scoped_lock lock(reg.mutex);
            CHECK_EQ(reg.active_kokkos_runtime_users, std::size_t(0));
        }

        sight::compute::close_kokkos_runtime(runtime);
        sight::compute::wait_for_kokkos_runtime_users(runtime);
    }
}

// ===========================================================================
// default_backend_for_operation
// ===========================================================================

namespace sight::compute
{

TEST_SUITE("sight::compute::default_backend_for_operation")
{
    TEST_CASE_FIXTURE(sight::compute::ut::registry_fixture, "threads_kernels_must_match_the_active_kokkos_runtime")
    {
        const ut::scoped_custom_operation threads(backend_t::threads, std::make_shared<ut::stub_custom_operation>());
        const ut::scoped_backend_runtime runtime(backend_t::threads);
        auto& reg = detail::get_backend_registry();
        {
            std::scoped_lock lock(reg.mutex);
            reg.kernels.back().runtime = kokkos_provider_t::host;
        }

        acquire_kokkos_runtime(kokkos_provider_t::cuda);
        CHECK_THROWS_AS(default_backend_for_operation<ut::stub_custom_operation>(), std::logic_error);
        CHECK_THROWS_AS(extension::kernel::get_kernel<ut::stub_custom_operation>(backend_t::threads), std::logic_error);
        {
            std::scoped_lock lock(reg.mutex);
            reg.kernels.back().runtime = kokkos_provider_t::cuda;
        }

        CHECK_EQ(default_backend_for_operation<ut::stub_custom_operation>(), backend_t::threads);
        CHECK(extension::kernel::get_kernel<ut::stub_custom_operation>() != nullptr);
    }

    TEST_CASE_FIXTURE(
        sight::compute::ut::registry_fixture,
        "automatic_selection_requires_an_active_provider_for_the_operation"
    )
    {
        const ut::scoped_custom_operation cpu(backend_t::cpu, std::make_shared<ut::stub_custom_operation>());
        const ut::scoped_custom_operation threads(backend_t::threads, std::make_shared<ut::stub_custom_operation>());
        const ut::scoped_custom_operation cuda(backend_t::cuda, std::make_shared<ut::stub_custom_operation>());

        CHECK_THROWS_AS(default_backend_for_operation<ut::stub_custom_operation>(), std::logic_error);
        const ut::scoped_backend_runtime cpu_runtime(backend_t::cpu);
        CHECK_EQ(default_backend_for_operation<ut::stub_custom_operation>(), backend_t::cpu);
        const ut::scoped_backend_runtime threads_runtime(backend_t::threads);
        CHECK_EQ(default_backend_for_operation<ut::stub_custom_operation>(), backend_t::threads);
        {
            const ut::scoped_backend_runtime sycl_runtime(backend_t::sycl);
            CHECK_EQ(default_backend_for_operation<ut::stub_custom_operation>(), backend_t::threads);
        }
        const ut::scoped_backend_runtime cuda_runtime(backend_t::cuda);
        CHECK_EQ(default_backend_for_operation<ut::stub_custom_operation>(), backend_t::cuda);
    }

    TEST_CASE_FIXTURE(
        sight::compute::ut::registry_fixture,
        "cpu_selection_uses_threads_only_when_it_provides_the_operation"
    )
    {
        const ut::scoped_custom_operation cpu(backend_t::cpu, std::make_shared<ut::stub_custom_operation>());
        const ut::scoped_backend_runtime cpu_runtime(backend_t::cpu);
        const ut::scoped_backend_runtime threads_runtime(backend_t::threads);
        set_selected_backend(backend_t::cpu);

        CHECK_EQ(default_backend_for_operation<ut::stub_custom_operation>(), backend_t::cpu);
        {
            const ut::scoped_custom_operation threads(
                backend_t::threads,
                std::make_shared<ut::stub_custom_operation>()
            );
            CHECK_EQ(default_backend_for_operation<ut::stub_custom_operation>(), backend_t::threads);
        }
        CHECK_EQ(default_backend_for_operation<ut::stub_custom_operation>(), backend_t::cpu);
        clear_selected_backend();
    }

    TEST_CASE_FIXTURE(sight::compute::ut::registry_fixture, "explicit_selection_never_falls_back_to_another_backend")
    {
        const ut::scoped_custom_operation cpu(backend_t::cpu, std::make_shared<ut::stub_custom_operation>());
        const ut::scoped_backend_runtime cpu_runtime(backend_t::cpu);
        set_selected_backend(backend_t::cuda);

        CHECK_THROWS_AS(default_backend_for_operation<ut::stub_custom_operation>(), std::logic_error);
        const ut::scoped_custom_operation cuda(backend_t::cuda, std::make_shared<ut::stub_custom_operation>());
        CHECK_THROWS_AS(default_backend_for_operation<ut::stub_custom_operation>(), std::logic_error);
        const ut::scoped_backend_runtime cuda_runtime(backend_t::cuda);
        CHECK_EQ(default_backend_for_operation<ut::stub_custom_operation>(), backend_t::cuda);
        clear_selected_backend();
    }

    TEST_CASE_FIXTURE(
        sight::compute::ut::registry_fixture,
        "required_selection_blocks_automatic_dispatch_even_with_a_provider"
    )
    {
        const ut::scoped_custom_operation cpu(backend_t::cpu, std::make_shared<ut::stub_custom_operation>());
        const ut::scoped_backend_runtime cpu_runtime(backend_t::cpu);
        set_backend_selection_required(true);

        CHECK_THROWS_AS(default_backend_for_operation<ut::stub_custom_operation>(), std::logic_error);
        set_selected_backend(backend_t::cpu);
        CHECK_EQ(default_backend_for_operation<ut::stub_custom_operation>(), backend_t::cpu);
        clear_selected_backend();
        set_backend_selection_required(false);
    }
}

} // namespace sight::compute

// ===========================================================================
// default_backend
// ===========================================================================

TEST_SUITE("sight::compute::default_backend")
{
    TEST_CASE_FIXTURE(sight::compute::ut::registry_fixture, "required_selection_disables_automatic_dispatch")
    {
        sight::compute::clear_selected_backend();
        sight::compute::set_backend_selection_required(true);
        CHECK_THROWS_AS(sight::compute::default_backend(), std::logic_error);
        sight::compute::set_backend_selection_required(false);
        CHECK_EQ(sight::compute::default_backend(), sight::compute::backend_t::cpu);
    }
}

// ===========================================================================
