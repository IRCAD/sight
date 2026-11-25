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

#include <core/runtime/runtime.hpp>
#include <core/type.hpp>

#include <data/helper/medical_image.hpp>
#include <data/image.hpp>

#include <service/op.hpp>

#include <doctest/doctest.h>

#include <cstdint>
#include <memory>
#include <string>

TEST_SUITE("sight::module::filter::image::flip")
{
    TEST_CASE("initializes_output_slice_indices_and_preserves_pixels")
    {
        sight::core::runtime::init();
        sight::core::runtime::load_module(std::string("sight::module::compute::cpu"));
        sight::core::runtime::load_module(std::string("sight::module::filter::image"));

        const sight::data::image::size_t size {8, 10, 12};
        auto input = std::make_shared<sight::data::image>();
        input->resize(size, sight::core::type::UINT8, sight::data::image::pixel_format_t::gray_scale);
        {
            const auto input_lock = input->dump_lock();
            auto* pixels          = static_cast<std::uint8_t*>(input->buffer());
            for(std::size_t i = 0 ; i < input->num_elements() ; ++i)
            {
                pixels[i] = static_cast<std::uint8_t>(i % 251);
            }
        }

        auto output  = std::make_shared<sight::data::image>();
        auto service = sight::service::add("sight::module::filter::image::flip");
        REQUIRE(service);
        service->set_worker(sight::core::thread::get_default_worker());
        service->set_input(input, "input.image");
        service->set_inout(output, "output.image");
        service->configure();
        service->start().get();
        service->update().get();

        {
            const auto output_lock = output->dump_lock();
            const auto* pixels     = static_cast<const std::uint8_t*>(output->buffer());
            for(std::size_t i = 0 ; i < output->num_elements() ; ++i)
            {
                CHECK_EQ(static_cast<std::uint8_t>(i % 251), pixels[i]);
            }

            namespace medical_image = sight::data::helper::medical_image;
            const auto axial    = medical_image::get_slice_index(*output, medical_image::axis_t::axial);
            const auto frontal  = medical_image::get_slice_index(*output, medical_image::axis_t::frontal);
            const auto sagittal = medical_image::get_slice_index(*output, medical_image::axis_t::sagittal);
            REQUIRE(axial.has_value());
            REQUIRE(frontal.has_value());
            REQUIRE(sagittal.has_value());
            CHECK_EQ(static_cast<std::int64_t>(size[2] / 2), axial.value());
            CHECK_EQ(static_cast<std::int64_t>(size[1] / 2), frontal.value());
            CHECK_EQ(static_cast<std::int64_t>(size[0] / 2), sagittal.value());
        }

        service->slot("flip_axis_y")->run();
        {
            const auto output_lock = output->dump_lock();
            const auto* pixels     = static_cast<const std::uint8_t*>(output->buffer());
            for(std::size_t i = 0 ; i < output->num_elements() ; ++i)
            {
                const auto x         = i % size[0];
                const auto y         = (i / size[0]) % size[1];
                const auto z         = i / (size[0] * size[1]);
                const auto flipped_y = size[1] - y - 1;
                const auto source_i  = (z * size[1] + flipped_y) * size[0] + x;
                CHECK_EQ(static_cast<std::uint8_t>(source_i % 251), pixels[i]);
            }
        }

        input->deep_copy(output);
        service->slot("flip_axis_y")->run();
        {
            const auto output_lock = output->dump_lock();
            const auto* pixels     = static_cast<const std::uint8_t*>(output->buffer());
            for(std::size_t i = 0 ; i < output->num_elements() ; ++i)
            {
                CHECK_EQ(static_cast<std::uint8_t>(i % 251), pixels[i]);
            }
        }

        input->deep_copy(output);
        service->slot("flip_axis_z")->run();
        {
            const auto output_lock = output->dump_lock();
            const auto* pixels     = static_cast<const std::uint8_t*>(output->buffer());
            for(std::size_t i = 0 ; i < output->num_elements() ; ++i)
            {
                const auto x         = i % size[0];
                const auto y         = (i / size[0]) % size[1];
                const auto z         = i / (size[0] * size[1]);
                const auto flipped_z = size[2] - z - 1;
                const auto source_i  = (flipped_z * size[1] + y) * size[0] + x;
                CHECK_EQ(static_cast<std::uint8_t>(source_i % 251), pixels[i]);
            }
        }

        input->deep_copy(output);
        service->slot("flip_axis_y")->run();
        {
            const auto output_lock = output->dump_lock();
            const auto* pixels     = static_cast<const std::uint8_t*>(output->buffer());
            for(std::size_t i = 0 ; i < output->num_elements() ; ++i)
            {
                const auto x         = i % size[0];
                const auto y         = (i / size[0]) % size[1];
                const auto z         = i / (size[0] * size[1]);
                const auto flipped_y = size[1] - y - 1;
                const auto flipped_z = size[2] - z - 1;
                const auto source_i  = (flipped_z * size[1] + flipped_y) * size[0] + x;
                CHECK_EQ(static_cast<std::uint8_t>(source_i % 251), pixels[i]);
            }
        }

        service->stop().get();
        sight::service::remove(service);
    }
}
