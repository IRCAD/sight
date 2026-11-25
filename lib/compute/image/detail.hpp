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

#include <cstring>
#include <limits>
#include <memory>
#include <utility>

namespace sight::compute::image::detail
{

//------------------------------------------------------------------------------

inline std::size_t validate_image(const data::image& _image)
{
    const auto& size = _image.size();
    const bool empty = size[0] == 0;
    SIGHT_THROW_IF(
        "Image dimensions must be canonical.",
        (size[0] == 0 && (size[1] != 0 || size[2] != 0))
        || (size[1] == 0 && size[2] != 0)
    );
    if(empty)
    {
        SIGHT_THROW_IF("Empty image has non-empty storage.", _image.allocated_size_in_bytes() != 0);
        return 0;
    }

    SIGHT_THROW_IF("Image component count must be non-zero.", _image.num_components() == 0);
    SIGHT_THROW_IF(
        "Non-empty image must have a valid pixel format.",
        _image.pixel_format() == data::image::pixel_format_t::undefined
        || _image.pixel_format() >= data::image::pixel_format_t::count
    );
    SIGHT_THROW_IF("Image pixel type must not be NONE.", _image.type() == core::type::NONE);
    std::size_t count = _image.num_components();
    for(const auto extent : size)
    {
        if(extent != 0)
        {
            SIGHT_THROW_IF("Image dimensions overflow.", count > std::numeric_limits<std::size_t>::max() / extent);
            count *= extent;
        }
    }

    SIGHT_THROW_IF(
        "Image byte size overflows.",
        count > std::numeric_limits<std::size_t>::max() / _image.type().size()
    );
    SIGHT_THROW_IF(
        "Image descriptor does not match its storage.",
        count * _image.type().size() != _image.allocated_size_in_bytes()
    );
    return count;
}

//------------------------------------------------------------------------------

template<class Function>
void execute(const data::image& _input, data::image& _output, std::size_t _count, Function&& _function)
{
    const auto& input = _input;
    auto staged       = std::make_shared<data::image>();
    staged->resize(input.size(), input.type(), input.pixel_format());
    const auto unused = staged->dump_lock();
    if(_count != 0)
    {
        std::forward<Function>(_function)(input, *staged);
    }

    if(_output.size() != input.size() || _output.type() != input.type()
       || _output.pixel_format() != input.pixel_format())
    {
        SIGHT_THROW_IF(
            "Cannot change the descriptor of an output sharing the input storage.",
            _output.get_buffer_object() == input.get_buffer_object()
        );
        _output.resize(input.size(), input.type(), input.pixel_format());
    }
    else
    {
        SIGHT_THROW_IF(
            "Output descriptor does not match its storage.",
            _output.allocated_size_in_bytes() != _count * input.type().size()
        );
    }

    if(_count != 0)
    {
        std::memcpy(_output.buffer(), staged->buffer(), _count * input.type().size());
    }
}

} // namespace sight::compute::image::detail
