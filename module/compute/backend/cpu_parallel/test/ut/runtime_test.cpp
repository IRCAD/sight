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

#include <compute/__/backend/runtime.hpp>
#include <compute/__/backend/types.hpp>
#include <compute/__/extension/kernel.hpp>
#include <compute/image/flip.hpp>
#include <compute/image/threshold.hpp>

#include <compute/__/host_device_buffer.hxx>
#include <compute/image/test/kernels/image.hpp>

#include <core/runtime/runtime.hpp>

#include <data/mt/locked_ptr.hpp>

#include <doctest/doctest.h>

#include <Kokkos_Core.hpp> // NOLINT(misc-include-cleaner): test uses Kokkos execution-space types and macros

#include <atomic>
#include <chrono>
#include <cstdint>
#include <future>
#include <latch>
#include <stdexcept> // NOLINT(misc-include-cleaner): used by CHECK_THROWS_AS below
#include <thread>

TEST_SUITE("sight::module::compute::cpu_parallel")
{
    TEST_CASE("resident_inout_stages_device_data_and_discards_failed_work")
    {
        sight::core::runtime::load_module("sight::module::compute::cpu_parallel");
        auto& manager = sight::compute::resource_manager::get();
        manager.drain();
        manager.reset_statistics();
        auto image = make_compute_test_image(std::vector<std::uint8_t> {1, 2, 3, 4}, {4, 1, 1});
        const sight::data::mt::locked_ptr<sight::data::image> lock(image);
        sight::compute::image::threshold(*lock, 2, 3, false, sight::compute::backend_t::threads);
        using inout_buffer = sight::compute::detail::host_device_buffer<
            Kokkos::Threads,
            std::uint8_t,
            sight::compute::detail::buffer_access::inout
        >;
        sight::compute::extension::dispatch<sight::compute::image::threshold_provider>(
            sight::compute::backend_t::threads,
            [&](auto&)
        {
            {
                auto access = image->write_access();
                inout_buffer buffer(image->get_buffer_object(), access, 4, "failed_inout");
                CHECK_THROWS_AS(
                    sight::compute::detail::with_host_device_buffers(
                        Kokkos::Threads {},
                        [](const Kokkos::Threads&, std::uint8_t* _data)
                {
                    _data[0] = 99;
                    throw std::runtime_error("injected kernel failure");
                },
                        buffer
                    ),
                    std::runtime_error
                );
            }
        });
        CHECK_EQ(manager.statistics().uploads, 1);
        CHECK_EQ(manager.statistics().downloads, 0);
        CHECK_EQ(compute_test_pixels<std::uint8_t>(*image), (std::vector<std::uint8_t> {0, 2, 3, 0}));
        sight::compute::extension::dispatch<sight::compute::image::threshold_provider>(
            sight::compute::backend_t::threads,
            [&](auto&)
        {
            {
                auto access = image->write_access();
                inout_buffer buffer(image->get_buffer_object(), access, 4, "successful_inout");
                sight::compute::detail::with_host_device_buffers(
                    Kokkos::Threads {},
                    [](const Kokkos::Threads&, std::uint8_t* _data)
                {
                    for(std::size_t i = 0 ; i < 4 ; ++i)
                    {
                        ++_data[i];
                    }
                },
                    buffer
                );
            }
        });
        CHECK_EQ(manager.statistics().uploads, 1);
        CHECK_EQ(manager.statistics().downloads, 1);
        CHECK_EQ(compute_test_pixels<std::uint8_t>(*image), (std::vector<std::uint8_t> {1, 3, 4, 1}));
        CHECK_EQ(manager.statistics().downloads, 2);
        manager.drain();
    }

    TEST_CASE("cache_evicts_least_recently_used_dirty_storage_and_enforces_budget")
    {
        sight::core::runtime::load_module("sight::module::compute::cpu_parallel");
        auto& manager = sight::compute::resource_manager::get();
        manager.drain();
        const auto original_budget = manager.budget();
        manager.set_budget(12);
        manager.reset_statistics();
        {
            auto first  = make_compute_test_image(std::vector<std::uint8_t> {1, 2, 3, 4}, {4, 1, 1});
            auto second = make_compute_test_image(std::vector<std::uint8_t> {1, 2, 3, 4}, {4, 1, 1});
            auto third  = make_compute_test_image(std::vector<std::uint8_t> {1, 2, 3, 4}, {4, 1, 1});
            const sight::data::mt::locked_ptr<sight::data::image> first_lock(first);
            const sight::data::mt::locked_ptr<sight::data::image> second_lock(second);
            const sight::data::mt::locked_ptr<sight::data::image> third_lock(third);
            constexpr auto backend = sight::compute::backend_t::threads;
            sight::compute::image::threshold(*first_lock, 2, 3, false, backend);
            sight::compute::image::threshold(*second_lock, 2, 3, false, backend);
            sight::compute::image::threshold(*second_lock, 2, 3, false, backend);
            sight::compute::image::threshold(*third_lock, 2, 3, false, backend);
            CHECK_EQ(manager.statistics().evictions, 1);
            CHECK_EQ(manager.statistics().downloads, 1);
            CHECK_LE(manager.statistics().bytes, 12);
            CHECK_EQ(compute_test_pixels<std::uint8_t>(*first), (std::vector<std::uint8_t> {0, 2, 3, 0}));
            CHECK_EQ(manager.statistics().downloads, 1);
            CHECK(second->read_access().representation());
            manager.drain();
            CHECK_EQ(manager.statistics().bytes, 0);
            manager.set_budget(4);
            CHECK_THROWS(manager.reserve(Kokkos::Threads::name(), 5));
            CHECK_THROWS(sight::compute::image::threshold(*first_lock, 0, 4, true, backend));
            CHECK_EQ(manager.statistics().bytes, 0);
            CHECK_EQ(compute_test_pixels<std::uint8_t>(*first), (std::vector<std::uint8_t> {0, 2, 3, 0}));
        }
        manager.drain();
        manager.set_budget(original_budget);
    }

    TEST_CASE("resident_pipeline_downloads_only_on_host_access")
    {
        sight::core::runtime::load_module("sight::module::compute::cpu_parallel");
        auto& manager = sight::compute::resource_manager::get();
        manager.drain();
        manager.reset_statistics();
        auto image = make_compute_test_image(std::vector<std::uint8_t> {1, 2, 3, 4}, {4, 1, 1});
        const sight::data::mt::locked_ptr<sight::data::image> lock(image);
        constexpr auto backend = sight::compute::backend_t::threads;
        sight::compute::image::threshold(*lock, 2, 4, false, backend);
        sight::compute::image::threshold(*lock, 0, 3, false, backend);
        sight::compute::image::threshold(*lock, 2, 3, true, backend);
        CHECK_EQ(manager.statistics().uploads, 1);
        CHECK_EQ(manager.statistics().downloads, 0);
        CHECK_EQ(compute_test_pixels<std::uint8_t>(*image), (std::vector<std::uint8_t> {0, 255, 255, 0}));
        CHECK_EQ(manager.statistics().downloads, 1);
        CHECK_EQ(compute_test_pixels<std::uint8_t>(*image), (std::vector<std::uint8_t> {0, 255, 255, 0}));
        CHECK_EQ(manager.statistics().downloads, 1);
        manager.drain();
        CHECK_EQ(manager.statistics().bytes, 0);
    }

    TEST_CASE("host_device_buffers_support_multiple_images_and_pixel_types")
    {
        sight::core::runtime::load_module("sight::module::compute::cpu_parallel");

        auto first  = make_compute_test_image(std::vector<std::uint8_t> {1, 2, 3, 4}, {4, 1, 1});
        auto second = make_compute_test_image(std::vector<std::uint16_t> {10, 20, 30, 40}, {4, 1, 1});
        auto output = make_compute_test_image(std::vector<std::uint32_t>(4), {4, 1, 1});
        using sight::compute::detail::buffer_access;
        using sight::compute::detail::host_device_buffer;
        using sight::compute::detail::with_host_device_buffers;
        sight::compute::extension::dispatch<sight::compute::image::threshold_provider>(
            sight::compute::backend_t::threads,
            [&](auto&)
        {
            {
                auto first_access  = first->read_access();
                auto second_access = second->read_access();
                auto output_access = output->write_access();
                host_device_buffer<Kokkos::Threads, std::uint8_t, buffer_access::input> first_buffer(
                    first->get_buffer_object(),
                    first_access,
                    first->num_elements(),
                    "first_image"
                );
                host_device_buffer<Kokkos::Threads, std::uint16_t, buffer_access::input> second_buffer(
                    second->get_buffer_object(),
                    second_access,
                    second->num_elements(),
                    "second_image"
                );
                host_device_buffer<Kokkos::Threads, std::uint32_t, buffer_access::output> output_buffer(
                    output->get_buffer_object(),
                    output_access,
                    output->num_elements(),
                    "output_image"
                );

                with_host_device_buffers(
                    Kokkos::Threads {},
                    [](const Kokkos::Threads& _exec, const std::uint8_t* _first, const std::uint16_t* _second,
                       std::uint32_t* _output)
                {
                    Kokkos::parallel_for(
                        "sight_compute_test_multiple_images",
                        Kokkos::RangePolicy<Kokkos::Threads>(_exec, 0, 4),
                        KOKKOS_LAMBDA(const std::size_t _i)
                    {
                        _output[_i] = static_cast<std::uint32_t>(_first[_i]) + _second[_i];
                    });
                },
                    first_buffer,
                    second_buffer,
                    output_buffer
                );
            }
        });
        CHECK_EQ(compute_test_pixels<std::uint32_t>(*output), (std::vector<std::uint32_t> {11, 22, 33, 44}));
    }

    TEST_CASE("threads_operation_from_a_service_worker")
    {
        sight::core::runtime::load_module("sight::module::compute::cpu_parallel");
        auto image  = make_compute_test_image(std::vector<std::uint8_t> {1, 2, 3, 4}, {4, 1, 1});
        auto result = std::async(
            std::launch::async,
            [&]
        {
            const sight::data::mt::locked_ptr<sight::data::image> lock(image);
            sight::compute::image::threshold(*lock, 2, 3, false, sight::compute::backend_t::threads);
            return compute_test_pixels<std::uint8_t>(*lock);
        });
        CHECK_EQ(result.get(), (std::vector<std::uint8_t> {0, 2, 3, 0}));
    }

    TEST_CASE("runtime_shutdown_waits_for_active_kernel_users")
    {
        sight::core::runtime::load_module("sight::module::compute");
        sight::core::runtime::load_module("sight::module::compute::cpu_parallel");

        constexpr auto backend = sight::compute::backend_t::threads;
        REQUIRE(sight::compute::available(backend));

        auto resident_image = make_compute_test_image(std::vector<std::uint8_t> {1, 2, 3, 4}, {4, 1, 1});
        const sight::data::mt::locked_ptr<sight::data::image> resident_lock(resident_image);
        sight::compute::image::threshold(*resident_lock, 2, 3, false, backend);
        std::latch use_acquired(1);
        std::latch release_use(1);
        auto active_use = std::async(
            std::launch::async,
            [&]
        {
            sight::compute::extension::dispatch<sight::compute::image::threshold_provider>(
                backend,
                [&](sight::compute::image::threshold_provider&)
            {
                use_acquired.count_down();
                release_use.wait();
            });
        });
        use_acquired.wait();

        std::atomic_bool shutdown_returned {false};
        auto stop_monitor = std::async(
            std::launch::async,
            [&]
        {
            const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(1);
            while(sight::compute::available(backend) && std::chrono::steady_clock::now() < deadline)
            {
                std::this_thread::yield();
            }

            const bool backend_stopped = !sight::compute::available(backend);
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
            const bool returned_early = shutdown_returned.load();
            release_use.count_down();
            return backend_stopped && !returned_early;
        });

        sight::core::runtime::unload_module("sight::module::compute::cpu_parallel");
        shutdown_returned = true;
        active_use.get();
        CHECK(stop_monitor.get());
        CHECK_FALSE(sight::compute::available(backend));
        CHECK_EQ(
            compute_test_pixels<std::uint8_t>(*resident_image),
            (std::vector<std::uint8_t> {0, 2, 3, 0})
        );
        CHECK_EQ(sight::compute::resource_manager::get().statistics().bytes, 0);
        auto image = std::make_shared<sight::data::image>();
        const sight::data::mt::locked_ptr<sight::data::image> locked_image(image);
        CHECK_THROWS_AS(
            sight::compute::image::threshold(*locked_image, 0, 0, false, backend),
            std::logic_error
        );
        CHECK_THROWS_AS(
            sight::compute::image::flip(*locked_image, {}, backend),
            std::logic_error
        );
    }
}
