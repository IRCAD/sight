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
#include <compute/image/flip.hpp>
#include <compute/image/test/kernels/image.hpp>

#include <doctest/doctest.h>

#include <data/mt/locked_ptr.hpp>

#include <array>
#include <cstdint>
#include <stdexcept>
#include <vector>

//------------------------------------------------------------------------------

inline void test_flip(sight::compute::backend_t _backend)
{
    using namespace sight::compute::image;
    const auto check_flip = [_backend](
        const std::vector<std::uint8_t>& _pixels,
        const std::vector<std::uint8_t>& _expected,
        const sight::data::image::size_t& _size,
        sight::data::image::pixel_format_t _format,
        const std::array<bool, 3>& _axes
    )
                            {
                                auto input  = make_compute_test_image(_pixels, _size, _format);
                                auto output = std::make_shared<sight::data::image>();
                                const sight::data::mt::locked_ptr<const sight::data::image> source {
                                    std::shared_ptr<const sight::data::image>(input)
                                };
                                const sight::data::mt::locked_ptr<sight::data::image> target(output);
                                flip(*source, *target, _axes, _backend);
                                CHECK_EQ(compute_test_pixels<std::uint8_t>(*output), _expected);
                                CHECK_EQ(output->size(), _size);
                                CHECK_EQ(output->pixel_format(), _format);
                            };

    using format = sight::data::image::pixel_format_t;
    const std::vector<std::uint8_t> volume {1, 2, 3, 4, 5, 6, 7, 8};
    check_flip(volume, {2, 1, 4, 3, 6, 5, 8, 7}, {2, 2, 2}, format::gray_scale, {true, false, false});
    check_flip(volume, {3, 4, 1, 2, 7, 8, 5, 6}, {2, 2, 2}, format::gray_scale, {false, true, false});
    check_flip(volume, {5, 6, 7, 8, 1, 2, 3, 4}, {2, 2, 2}, format::gray_scale, {false, false, true});

    const std::vector<std::uint8_t> components {1, 10, 2, 20, 3, 30, 4, 40, 5, 50, 6, 60};
    const std::vector<std::uint8_t> expected {4, 40, 5, 50, 6, 60, 1, 10, 2, 20, 3, 30};
    check_flip(components, expected, {3, 2, 0}, format::rg, {false, true, false});
    auto in_place = make_compute_test_image(components, {3, 2, 0}, format::rg);
    {
        const sight::data::mt::locked_ptr<sight::data::image> lock(in_place);
        flip(*lock, {false, true, false}, _backend);
        CHECK_EQ(compute_test_pixels<std::uint8_t>(*in_place), expected);
    }

    auto shared = make_compute_test_image(std::vector<std::uint8_t> {1, 2, 3}, {3, 1, 1});
    auto alias  = std::make_shared<sight::data::image>();
    alias->shallow_copy(shared);
    {
        const sight::data::mt::locked_ptr<const sight::data::image> source {
            std::shared_ptr<const sight::data::image>(shared)
        };
        const sight::data::mt::locked_ptr<sight::data::image> target(alias);
        flip(*source, *target, {true, false, false}, _backend);
        CHECK_EQ(compute_test_pixels<std::uint8_t>(*shared), (std::vector<std::uint8_t> {3, 2, 1}));
    }

    auto doubles = make_compute_test_image(std::vector<double> {1.5, 2.5}, {2, 1, 1});
    const sight::data::mt::locked_ptr<sight::data::image> double_lock(doubles);
    const auto provider = sight::compute::extension::kernel::get_kernel<flip_provider>(_backend);
    CHECK(provider->supports_type(sight::core::type::INT64));
    CHECK(provider->supports_type(sight::core::type::FLOAT32));
    CHECK_FALSE(provider->supports_type(sight::core::type::NONE));
    if(provider->supports_type(sight::core::type::FLOAT64))
    {
        CHECK_NOTHROW(flip(*double_lock, {true, false, false}, _backend));
        CHECK_EQ(compute_test_pixels<double>(*doubles), (std::vector<double> {2.5, 1.5}));
    }
    else
    {
        CHECK_THROWS_AS(flip(*double_lock, {true, false, false}, _backend), std::invalid_argument);
    }

    auto empty = std::make_shared<sight::data::image>();
    const sight::data::mt::locked_ptr<sight::data::image> empty_lock(empty);
    CHECK_NOTHROW(flip(*empty_lock, {}, _backend));
}
