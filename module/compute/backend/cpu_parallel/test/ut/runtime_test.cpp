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

#include <core/runtime/runtime.hpp>

#include <data/mt/locked_ptr.hpp>

#include <doctest/doctest.h>

#include <Kokkos_Core.hpp> // NOLINT(misc-include-cleaner): test uses Kokkos execution-space types and macros

#include <array>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <future>
#include <latch>
#include <stdexcept> // NOLINT(misc-include-cleaner): used by CHECK_THROWS_AS below
#include <thread>

TEST_SUITE("sight::module::compute::cpu_parallel")
{
    TEST_CASE("host_device_buffers_support_multiple_images_and_pixel_types")
    {
        sight::core::runtime::load_module("sight::module::compute::cpu_parallel");

        const std::array<std::uint8_t, 4> first {1, 2, 3, 4};
        const std::array<std::uint16_t, 4> second {10, 20, 30, 40};
        std::array<std::uint32_t, 4> output {};
        using sight::compute::detail::buffer_access;
        using sight::compute::detail::host_device_buffer;
        using sight::compute::detail::with_host_device_buffers;
        host_device_buffer<Kokkos::Threads, std::uint8_t, buffer_access::input> first_buffer(
            first.data(),
            first.size(),
            "first_image"
        );
        host_device_buffer<Kokkos::Threads, std::uint16_t, buffer_access::input> second_buffer(
            second.data(),
            second.size(),
            "second_image"
        );
        host_device_buffer<Kokkos::Threads, std::uint32_t, buffer_access::output> output_buffer(
            output.data(),
            output.size(),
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

        CHECK_EQ(output, (std::array<std::uint32_t, 4> {11, 22, 33, 44}));
    }

    TEST_CASE("runtime_shutdown_waits_for_active_kernel_users")
    {
        sight::core::runtime::load_module("sight::module::compute");
        sight::core::runtime::load_module("sight::module::compute::cpu_parallel");

        constexpr auto backend = sight::compute::backend_t::threads;
        REQUIRE(sight::compute::available(backend));

        const auto provider = sight::compute::extension::get_kernel<
            sight::compute::image::threshold_provider
                              >(backend);
        const auto flip_provider = sight::compute::extension::get_kernel<
            sight::compute::image::flip_provider
                                   >(backend);
        std::latch use_acquired(1);
        std::latch release_use(1);
        auto active_use = std::async(
            std::launch::async,
            [&]
        {
            [[maybe_unused]] const auto use = sight::compute::acquire_kokkos_runtime_use(
                sight::compute::kokkos_provider_t::host
            );
            use_acquired.count_down();
            release_use.wait();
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
        auto image = std::make_shared<sight::data::image>();
        const sight::data::mt::locked_ptr<sight::data::image> locked_image(image);
        CHECK_THROWS_AS(
            provider->threshold(*locked_image, *locked_image, 0, 0, false),
            std::logic_error
        );
        CHECK_THROWS_AS(
            flip_provider->flip(*locked_image, *locked_image, {}),
            std::logic_error
        );
    }
}
