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

#include <compute/__/resource_manager.hpp>
#include <compute/image/operations.hpp>

#include <data/image.hpp>

#include <cstring>
#include <functional>
#include <limits>
#include <memory>
#include <utility>

namespace sight::compute::image::detail
{

//------------------------------------------------------------------------------

/// Returns the checked element count; throws for noncanonical dimensions or descriptor/storage mismatch.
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

/**
 * @brief Produces a private result, then publishes its device representation or copies its host contents.
 *
 * @param _input Source image, used only to reject layout changes on shared input/output storage.
 * @param _output Destination, resized to the completed result's dimensions, type and pixel format if needed.
 * @param _provider Provider responsible for allocating and computing the staged result, including its layout
 * and empty-input behavior. All buffer-access guards must be released before the method returns.
 * @param _operation Member function accepting the source, staged result and operation arguments.
 * @param _args Arguments forwarded to the provider method.
 *
 * Object locks, other metadata and signals remain the caller's responsibility.
 * The caller holds runtime-use protection through execution and publication.
 * The destination is not modified until the provider returns and its result passes validation.
 */
template<class Provider, class Operation, class ... Args>
void execute(
    const data::image& _input,
    data::image& _output,
    Provider& _provider,
    Operation _operation,
    Args&& ... _args
)
{
    auto staged = std::make_shared<data::image>();
    std::invoke(_operation, _provider, _input, *staged, std::forward<Args>(_args) ...);
    const auto count  = validate_image(*staged);
    const auto bytes  = staged->allocated_size_in_bytes();
    const auto unused = staged->dump_lock();

    if(_output.size() != staged->size() || _output.type() != staged->type()
       || _output.pixel_format() != staged->pixel_format())
    {
        SIGHT_THROW_IF(
            "Cannot change the descriptor of an output sharing the input storage.",
            _output.get_buffer_object() == _input.get_buffer_object()
        );
        _output.resize(staged->size(), staged->type(), staged->pixel_format());
    }
    else
    {
        SIGHT_THROW_IF(
            "Output descriptor does not match its storage.",
            _output.allocated_size_in_bytes() != bytes
        );
    }

    if(count != 0)
    {
        const auto staged_access = staged->read_access();
        auto output_access       = _output.write_access();
        if(auto representation = staged_access.representation())
        {
            output_access.publish(representation);
            // Move the registry association from the temporary image to the published output.
            compute::resource_manager::get().track(_output.get_buffer_object(), representation, {});
        }
        else
        {
            std::memcpy(output_access.writable_data(), staged_access.data(), bytes);
        }
    }
}

} // namespace sight::compute::image::detail
