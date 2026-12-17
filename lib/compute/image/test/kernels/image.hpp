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

#include <compute/image/operations.hpp>

#include <data/image.hpp>
#include <data/mt/locked_ptr.hpp>

#include <algorithm>
#include <memory>
#include <vector>

//------------------------------------------------------------------------------

template<typename PixelT>
inline std::shared_ptr<sight::data::image> make_compute_test_image(
    const std::vector<PixelT>& _pixels,
    const sight::data::image::size_t& _size,
    sight::data::image::pixel_format_t _format = sight::data::image::pixel_format_t::gray_scale
)
{
    auto image = std::make_shared<sight::data::image>();
    image->resize(_size, sight::core::type::get<PixelT>(), _format);
    const sight::data::mt::locked_ptr<sight::data::image> lock(image);
    std::copy(_pixels.begin(), _pixels.end(), image->begin<PixelT>());
    return image;
}

//------------------------------------------------------------------------------

template<typename PixelT>
inline std::vector<PixelT> compute_test_pixels(const sight::data::image& _image)
{
    const auto lock = _image.dump_lock();
    return {_image.begin<PixelT>(), _image.end<PixelT>()};
}
