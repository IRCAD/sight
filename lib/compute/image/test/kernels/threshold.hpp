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

#pragma once

#include <compute/__/extension/kernel.hpp>
#include <compute/__/resource_manager.hpp>
#include <compute/image/flip.hpp>
#include <compute/image/test/kernels/image.hpp>
#include <compute/image/threshold.hpp>

#include <doctest/doctest.h>

#include <data/mt/locked_ptr.hpp>

#include <cstdint>
#include <limits>
#include <stdexcept>
#include <vector>

//------------------------------------------------------------------------------

template<typename PixelT>
inline void check_threshold_pixel_type(sight::compute::backend_t _backend)
{
    using sight::compute::image::threshold;
    auto image = make_compute_test_image(std::vector<PixelT> {0, 1, 2}, {3, 1, 1});
    const sight::data::mt::locked_ptr<sight::data::image> lock(image);
    threshold(*lock, 1, std::numeric_limits<PixelT>::max(), true, _backend);
    CHECK_EQ(
        compute_test_pixels<PixelT>(*image),
        (std::vector<PixelT> {0, std::numeric_limits<PixelT>::max(), std::numeric_limits<PixelT>::max()})
    );
}

//------------------------------------------------------------------------------

inline void test_threshold(sight::compute::backend_t _backend)
{
    using sight::compute::image::flip;
    using sight::compute::image::threshold;
    using sight::compute::image::threshold_provider;
    if(_backend != sight::compute::backend_t::cpu)
    {
        auto& manager = sight::compute::resource_manager::get();
        manager.drain();
        manager.reset_statistics();
        auto image = make_compute_test_image(std::vector<std::uint8_t> {1, 2, 3, 4}, {4, 1, 1});
        auto alias = std::make_shared<sight::data::image>();
        alias->shallow_copy(image);
        {
            const sight::data::mt::locked_ptr<sight::data::image> lock(image);
            threshold(*lock, 2, 4, false, _backend);
        }
        {
            const sight::data::mt::locked_ptr<sight::data::image> lock(alias);
            flip(*lock, {true, false, false}, _backend);
        }
        {
            const sight::data::mt::locked_ptr<sight::data::image> lock(image);
            threshold(*lock, 2, 3, true, _backend);
        }
        CHECK_EQ(manager.statistics().uploads, 1);
        CHECK_EQ(manager.statistics().downloads, 0);
        CHECK_EQ(compute_test_pixels<std::uint8_t>(*alias), (std::vector<std::uint8_t> {0, 255, 255, 0}));
        CHECK_EQ(manager.statistics().downloads, 1);
        const sight::data::mt::locked_ptr<sight::data::image> lock(image);
        image->begin<std::uint8_t>()[0] = 2;
        threshold(*lock, 2, 3, false, _backend);
        CHECK_EQ(manager.statistics().uploads, 2);
        CHECK_EQ(compute_test_pixels<std::uint8_t>(*alias), (std::vector<std::uint8_t> {2, 0, 0, 0}));
        CHECK_EQ(manager.statistics().downloads, 2);
    }

    const auto provider = sight::compute::extension::kernel::get_kernel<threshold_provider>(_backend);
    check_threshold_pixel_type<std::int8_t>(_backend);
    check_threshold_pixel_type<std::uint8_t>(_backend);
    check_threshold_pixel_type<std::int16_t>(_backend);
    check_threshold_pixel_type<std::uint16_t>(_backend);
    check_threshold_pixel_type<std::int32_t>(_backend);
    check_threshold_pixel_type<std::uint32_t>(_backend);

    for(const auto type : {
        sight::core::type::INT64, sight::core::type::UINT64, sight::core::type::FLOAT32,
        sight::core::type::FLOAT64, sight::core::type::NONE
    })
    {
        CHECK_FALSE(provider->supports_type(type));
    }

    auto signed_image = make_compute_test_image(std::vector<std::int16_t> {-10, -2, -1, 0, 4, 5, 9}, {7, 1, 1});
    {
        const sight::data::mt::locked_ptr<sight::data::image> lock(signed_image);
        threshold(*lock, -2, 5, false, _backend);
        CHECK_EQ(compute_test_pixels<std::int16_t>(*signed_image), (std::vector<std::int16_t> {0, -2, -1, 0, 4, 5, 0}));
    }

    auto input  = make_compute_test_image(std::vector<std::uint8_t> {1, 2, 10, 28, 29}, {5, 1, 1});
    auto output = std::make_shared<sight::data::image>();
    const sight::data::mt::locked_ptr<const sight::data::image> source {
        std::shared_ptr<const sight::data::image>(input)
    };
    const sight::data::mt::locked_ptr<sight::data::image> target(output);
    threshold(*source, *target, 2, 28, false, _backend);
    CHECK_EQ(compute_test_pixels<std::uint8_t>(*output), (std::vector<std::uint8_t> {0, 2, 10, 28, 0}));
    threshold(*source, *target, 2, 28, true, _backend);
    CHECK_EQ(compute_test_pixels<std::uint8_t>(*output), (std::vector<std::uint8_t> {0, 255, 255, 255, 0}));
    CHECK_THROWS(threshold(*source, *target, 5, 2, true, _backend));

    auto unsupported = make_compute_test_image(std::vector<float> {1.F}, {1, 1, 1});
    const sight::data::mt::locked_ptr<sight::data::image> unsupported_lock(unsupported);
    CHECK_THROWS_AS(threshold(*unsupported_lock, 0, 1, false, _backend), std::invalid_argument);

    auto empty = std::make_shared<sight::data::image>();
    const sight::data::mt::locked_ptr<sight::data::image> empty_lock(empty);
    CHECK_NOTHROW(threshold(*empty_lock, 0, 255, true, _backend));
}
