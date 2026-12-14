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

#include <compute/__/backend/registration.hpp>
#include <compute/__/backend/runtime.hpp>
#include <compute/__/resource_manager.hpp>
#include <compute/image/test/kernels/image.hpp>

#include <core/runtime/runtime.hpp>

#include <data/boolean.hpp>
#include <data/helper/medical_image.hpp>
#include <data/image.hpp>
#include <data/integer.hpp>

#include <service/base.hpp>
#include <service/filter.hpp>

#include <utest/service_fixture.hpp>

#include <doctest/doctest.h>

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace sight::compute::ut
{

namespace
{

struct runtime_fixture
{
    runtime_fixture()
    {
        core::runtime::init();
    }

    ~runtime_fixture()
    {
        core::runtime::shutdown();
    }
};

struct filter_fixture final : utest::service_fixture
{
    explicit filter_fixture(const std::string& _implementation) :
        service_fixture(_implementation)
    {
    }
};

} // namespace

//------------------------------------------------------------------------------

static std::optional<backend_t> available_gpu()
{
    REQUIRE(core::runtime::load_module("sight::module::compute"));
    for(const auto backend : {backend_t::cuda, backend_t::hip, backend_t::sycl})
    {
        const auto module = "sight::module::compute::" + std::string(to_string(backend));
        if(core::runtime::find_module(module) && device_available(backend))
        {
            core::runtime::load_module(module);
            REQUIRE(available(backend));
            return backend;
        }
    }

    return std::nullopt;
}

TEST_SUITE("sight::compute::resource_manager")
{
    TEST_CASE_FIXTURE(runtime_fixture, "resident_pipeline_across_service_updates")
    {
        const auto backend = available_gpu();
        if(!backend)
        {
            std::cout << "Skipping resource-manager service pipeline: no usable GPU backend.\n";
            return;
        }

        INFO("GPU backend: ", to_string(*backend));
        REQUIRE(core::runtime::load_module("sight::module::filter::image"));
        REQUIRE_EQ(default_backend(), *backend);

        auto& manager = resource_manager::get();
        manager.drain();
        manager.reset_statistics();
        const std::array images {
            make_compute_test_image(std::vector<std::uint8_t> {1, 2, 3, 4}, {4, 1, 1}),
            std::make_shared<data::image>(),
            std::make_shared<data::image>(),
            std::make_shared<data::image>()
        };
        images.front()->set_spacing({0.5, 1.5, 2.5});
        images.front()->set_origin({10., 20., 30.});

        std::atomic_uint modifications {};
        std::atomic_uint successes {};
        filter_fixture first("sight::module::filter::image::threshold");
        filter_fixture second("sight::module::filter::image::flip");
        filter_fixture third("sight::module::filter::image::threshold");
        const std::array filters {first.m_service, second.m_service, third.m_service};
        const auto lower       = std::make_shared<data::integer>(2);
        const auto final_lower = std::make_shared<data::integer>(3);
        const auto upper       = std::make_shared<data::integer>(4);
        const auto preserve    = std::make_shared<data::boolean>(false);
        const auto binary      = std::make_shared<data::boolean>(true);
        filters[0]->set_input(lower, "config.lower", false);
        filters[0]->set_input(upper, "config.upper", false);
        filters[0]->set_input(preserve, "config.binary", false);
        filters[2]->set_input(final_lower, "config.lower", false);
        filters[2]->set_input(upper, "config.upper", false);
        filters[2]->set_input(binary, "config.binary", false);

        const auto modified  = first.new_slot([&]{++modifications;});
        const auto succeeded = first.new_slot([&]{++successes;});
        const auto worker    = modified->get_worker();
        for(std::size_t i = 0 ; i < filters.size() ; ++i)
        {
            const auto& filter = filters[i];
            filter->set_worker(worker);
            filter->set_input(images[i], "input.image", false);
            filter->set_inout(images[i + 1], "output.image", false);
            filter->configure();
            filter->start().get();
            filter->signal<service::filter::signals::computed_t>(service::filter::signals::SUCCEEDED)->connect(
                succeeded
            );
            images[i + 1]->signal<data::signals::modified_t>(data::signals::MODIFIED)->connect(modified);
            if(i == 1)
            {
                filter->slot("flip_axis_x")->async_run().get();
            }
            else
            {
                filter->update().get();
            }

            worker->wait_barrier();
            CHECK_EQ(manager.statistics().uploads, 1);
            CHECK_EQ(manager.statistics().downloads, 0);
            CHECK_EQ(manager.statistics().bytes, (i + 2) * images.front()->size_in_bytes());
            CHECK_LE(manager.statistics().bytes, manager.budget());
            CHECK_EQ(manager.statistics().evictions, 0);
        }

        CHECK_EQ(modifications.load(), 3);
        CHECK_EQ(successes.load(), 3);
        const auto& output = images.back();
        CHECK_EQ(output->spacing(), images.front()->spacing());
        CHECK_EQ(output->origin(), images.front()->origin());
        namespace medical_image = data::helper::medical_image;
        CHECK_EQ(medical_image::get_slice_index(*output, medical_image::axis_t::sagittal), 2);
        CHECK_EQ(medical_image::get_slice_index(*output, medical_image::axis_t::frontal), 0);
        CHECK_EQ(medical_image::get_slice_index(*output, medical_image::axis_t::axial), 0);
        CHECK_EQ(manager.statistics().downloads, 0);
        CHECK_EQ(compute_test_pixels<std::uint8_t>(*output), (std::vector<std::uint8_t> {255, 255, 0, 0}));
        CHECK_EQ(manager.statistics().downloads, 1);
        CHECK_EQ(compute_test_pixels<std::uint8_t>(*output), (std::vector<std::uint8_t> {255, 255, 0, 0}));
        CHECK_EQ(manager.statistics().downloads, 1);
        manager.drain();
        CHECK_EQ(manager.statistics().bytes, 0);
    }
}

} // namespace sight::compute::ut
