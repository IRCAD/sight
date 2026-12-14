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

#include "compute/__/backend/runtime.hpp"

#include "compute/__/backend/detail/registry.hpp"
#include "compute/__/backend/operation_provider.hpp"

#include <core/thread/worker.hpp>

#include <mutex>
#include <stdexcept>
#include <utility>

namespace sight::compute
{

namespace detail
{

//------------------------------------------------------------------------------

void set_kokkos_worker(const std::shared_ptr<core::thread::worker>& _worker)
{
    auto& runtime = get_backend_registry();
    const std::scoped_lock lock(runtime.mutex);
    runtime.kokkos_worker = _worker;
}

} // namespace detail

//------------------------------------------------------------------------------

void operation_provider::bind_kokkos_runtime(std::optional<kokkos_provider_t> _runtime) noexcept
{
    m_kokkos_runtime = _runtime;
}

//------------------------------------------------------------------------------

void operation_provider::invoke(const std::function<void()>& _operation) const
{
    if(!m_kokkos_runtime.has_value())
    {
        _operation();
        return;
    }

    const auto runtime_use = acquire_kokkos_runtime_use(*m_kokkos_runtime);
    auto& registry         = detail::get_backend_registry();
    std::shared_ptr<core::thread::worker> worker;
    {
        const std::scoped_lock lock(registry.mutex);
        worker = registry.kokkos_worker.lock();
    }

    if(!worker)
    {
        throw std::logic_error("The Kokkos runtime has no owner worker");
    }

    worker->post_task<void>(_operation).get();
}

//------------------------------------------------------------------------------

kokkos_runtime_use::kokkos_runtime_use(kokkos_provider_t _provider) noexcept :
    m_provider(_provider)
{
}

//------------------------------------------------------------------------------

kokkos_runtime_use::kokkos_runtime_use(kokkos_runtime_use&& _other) noexcept :
    m_provider(std::exchange(_other.m_provider, std::nullopt))
{
}

//------------------------------------------------------------------------------

kokkos_runtime_use::~kokkos_runtime_use() noexcept
{
    if(!m_provider.has_value())
    {
        return;
    }

    auto& reg = detail::get_backend_registry();
    std::scoped_lock lock(reg.mutex);
    --reg.active_kokkos_runtime_users;
    if(reg.active_kokkos_runtime_users == 0)
    {
        reg.kokkos_runtime_users_idle.notify_all();
    }
}

//------------------------------------------------------------------------------

void register_backend_runtime(backend_t _backend)
{
    auto& reg = detail::get_backend_registry();
    std::scoped_lock lock(reg.mutex);
    if(detail::is_gpu_backend(_backend))
    {
        for(const auto active_backend : reg.active_backends)
        {
            if(detail::is_gpu_backend(active_backend) && active_backend != _backend)
            {
                throw std::logic_error("A GPU compute backend is already active");
            }
        }
    }

    reg.active_backends.insert(_backend);
}

//------------------------------------------------------------------------------

void unregister_backend_runtime(backend_t _backend)
{
    auto& reg = detail::get_backend_registry();
    std::scoped_lock lock(reg.mutex);
    reg.active_backends.erase(_backend);
}

//------------------------------------------------------------------------------

void acquire_kokkos_runtime(kokkos_provider_t _provider)
{
    auto& reg = detail::get_backend_registry();
    std::scoped_lock lock(reg.mutex);
    if(reg.kokkos_runtime_owner.has_value())
    {
        throw std::logic_error("A Kokkos runtime is already owned by another compute provider");
    }

    reg.kokkos_runtime_owner = _provider;
}

//------------------------------------------------------------------------------

void activate_kokkos_runtime(kokkos_provider_t _provider)
{
    auto& reg = detail::get_backend_registry();
    std::scoped_lock lock(reg.mutex);
    if(reg.kokkos_runtime_owner != _provider || reg.kokkos_runtime_shutdown_started
       || reg.kokkos_runtime_accepting_users)
    {
        throw std::logic_error("Kokkos runtime cannot accept operations in its current state");
    }

    reg.kokkos_runtime_accepting_users = true;
}

//------------------------------------------------------------------------------

void close_kokkos_runtime(kokkos_provider_t _provider)
{
    auto& reg = detail::get_backend_registry();
    std::scoped_lock lock(reg.mutex);
    if(reg.kokkos_runtime_owner != _provider)
    {
        throw std::logic_error("Cannot stop a Kokkos runtime owned by another provider");
    }

    reg.kokkos_runtime_accepting_users  = false;
    reg.kokkos_runtime_shutdown_started = true;
}

//------------------------------------------------------------------------------

void wait_for_kokkos_runtime_users(kokkos_provider_t _provider)
{
    auto& reg = detail::get_backend_registry();
    std::unique_lock lock(reg.mutex);
    if(reg.kokkos_runtime_owner != _provider || !reg.kokkos_runtime_shutdown_started)
    {
        throw std::logic_error("Kokkos runtime must be closed before waiting for its users");
    }

    reg.kokkos_runtime_users_idle.wait(lock, [&]{return reg.active_kokkos_runtime_users == 0;});
}

//------------------------------------------------------------------------------

kokkos_runtime_use acquire_kokkos_runtime_use(kokkos_provider_t _provider)
{
    auto& reg = detail::get_backend_registry();
    std::scoped_lock lock(reg.mutex);
    if(reg.kokkos_runtime_owner != _provider || !reg.kokkos_runtime_accepting_users)
    {
        throw std::logic_error("Kokkos runtime is not accepting operations");
    }

    ++reg.active_kokkos_runtime_users;
    return kokkos_runtime_use(_provider);
}

//------------------------------------------------------------------------------

std::optional<kokkos_provider_t> kokkos_runtime_owner()
{
    auto& reg = detail::get_backend_registry();
    std::scoped_lock lock(reg.mutex);
    return reg.kokkos_runtime_owner;
}

//------------------------------------------------------------------------------

bool available(backend_t _backend)
{
    auto& reg = detail::get_backend_registry();
    std::scoped_lock lock(reg.mutex);
    return reg.active_backends.contains(_backend);
}

//------------------------------------------------------------------------------

void set_selected_backend(backend_t _backend)
{
    auto& reg = detail::get_backend_registry();
    std::scoped_lock lock(reg.mutex);
    reg.selected_backend = _backend;
}

//------------------------------------------------------------------------------

void set_backend_selection_required(bool _required)
{
    auto& reg = detail::get_backend_registry();
    std::scoped_lock lock(reg.mutex);
    reg.backend_selection_required = _required;
}

//------------------------------------------------------------------------------

void clear_selected_backend()
{
    auto& reg = detail::get_backend_registry();
    std::scoped_lock lock(reg.mutex);
    reg.selected_backend.reset();
}

//------------------------------------------------------------------------------

std::optional<backend_t> selected_backend()
{
    auto& reg = detail::get_backend_registry();
    std::scoped_lock lock(reg.mutex);
    return reg.selected_backend;
}

//------------------------------------------------------------------------------

static backend_t select_backend(std::string_view _operation)
{
    auto& reg = detail::get_backend_registry();
    std::scoped_lock lock(reg.mutex);
    const auto supports = [&](backend_t _backend)
                          {
                              return reg.active_backends.contains(_backend)
                                     && (_operation.empty() || detail::find_kernel(
                                             reg,
                                             _backend,
                                             _operation
                                         ) != nullptr);
                          };

    if(reg.selected_backend.has_value())
    {
        if(*reg.selected_backend == backend_t::cpu && supports(backend_t::threads))
        {
            return backend_t::threads;
        }

        if(_operation.empty() || supports(*reg.selected_backend))
        {
            return *reg.selected_backend;
        }

        throw std::logic_error(
                  "The selected compute backend '" + std::string(to_string(*reg.selected_backend))
                  + "' has no active kernel for operation '" + std::string(_operation) + "'"
        );
    }

    if(reg.backend_selection_required)
    {
        throw std::logic_error("An explicit compute backend selection is required");
    }

    for(const auto candidate : {backend_t::cuda, backend_t::sycl, backend_t::hip, backend_t::threads, backend_t::cpu})
    {
        if(supports(candidate))
        {
            return candidate;
        }
    }

    if(_operation.empty())
    {
        return backend_t::cpu;
    }

    throw std::logic_error("No active compute backend provides operation '" + std::string(_operation) + "'");
}

//------------------------------------------------------------------------------

backend_t default_backend()
{
    return select_backend({});
}

//------------------------------------------------------------------------------

backend_t default_backend_for_operation(std::string_view _provider_classname)
{
    if(_provider_classname.empty())
    {
        throw std::invalid_argument("Compute provider class name must not be empty");
    }

    detail::ensure_kernels_parsed();
    return select_backend(_provider_classname);
}

} // namespace sight::compute
