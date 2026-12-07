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

#include <compute/__/backend/operation_provider.hpp>
#include <compute/__/backend/registration.hpp>
#include <compute/__/backend/runtime.hpp>
#include <compute/__/backend/types.hpp>
#include <compute/__/extension/kernel.hpp>
#include <compute/image/flip.hpp>
#include <compute/image/threshold.hpp>

#include <core/runtime/runtime.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <stdexcept>

namespace
{

struct cpu_fixture
{
    cpu_fixture()
    {
        sight::core::runtime::init();
        sight::core::runtime::load_module("sight::module::compute");
    }
};

} // namespace

TEST_SUITE("sight::module::compute::cpu::kernel_registry")
{
    TEST_CASE_FIXTURE(cpu_fixture, "discovers_independent_kernels_from_xml")
    {
        const auto cpu_module = sight::core::runtime::find_module("sight::module::compute::cpu");
        REQUIRE(cpu_module != nullptr);

        constexpr auto backend = sight::compute::backend_t::cpu;
        const auto threshold   =
            sight::compute::extension::kernel::get_kernel<sight::compute::image::threshold_provider>(backend);
        const auto flip = sight::compute::extension::kernel::get_kernel<sight::compute::image::flip_provider>(backend);
        CHECK(sight::compute::available(backend));
        REQUIRE(threshold != nullptr);
        REQUIRE(flip != nullptr);
        CHECK_NE(
            std::static_pointer_cast<sight::compute::operation_provider>(threshold),
            std::static_pointer_cast<sight::compute::operation_provider>(flip)
        );
        CHECK_NE(
            sight::compute::extension::kernel::get_kernel<sight::compute::image::threshold_provider>(backend),
            threshold
        );
        CHECK_EQ(
            sight::compute::default_backend_for_operation<sight::compute::image::threshold_provider>(),
            backend
        );

        sight::core::runtime::unload_module("sight::module::compute");
        sight::core::runtime::unload_module("sight::module::compute::cpu");

        CHECK_FALSE(sight::compute::available(backend));
        CHECK_THROWS_AS(
            sight::compute::extension::kernel::get_kernel<sight::compute::image::threshold_provider>(backend),
            std::logic_error
        );
    }

    TEST_CASE_FIXTURE(cpu_fixture, "discovers_backend_choices_without_a_registration_plugin")
    {
        const auto choices = sight::compute::available_backends();
        CHECK(std::ranges::find(choices, "cpu") != choices.end());
        CHECK(std::ranges::find(choices, "threads") == choices.end());
        for(const auto& choice : choices)
        {
            const auto backend = sight::compute::backend(choice);
            const auto module  = sight::core::runtime::find_module(sight::compute::backend_module(backend));
            REQUIRE(module != nullptr);
            CHECK(module->enabled());
        }
    }
}
