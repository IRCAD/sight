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

#include <compute/image/flip.hpp>

#include <core/tools/dispatcher.hpp>

#include <vector>

namespace sight::compute::detail::serial
{

struct flip_cpu_functor
{
    //------------------------------------------------------------------------------

    template<class PixelT>
    void operator()(
        const sight::data::image& _in,
        sight::data::image& _out,
        const std::array<bool, 3>& _axes
    ) const
    {
        const auto& image = _in;
        const auto count  = image.num_elements();
        if(count == 0)
        {
            return;
        }

        const auto input_access = image.read_access();
        auto output_access      = _out.write_access();
        const auto* input       = static_cast<const PixelT*>(input_access.data());
        auto* output            = static_cast<PixelT*>(output_access.writable_data());
        const auto& extents     = image.size();
        const auto components   = image.num_components();
        std::vector<PixelT> input_copy;
        if(input == output)
        {
            input_copy.assign(input, input + count);
            input = input_copy.data();
        }

        const std::size_t size_y = extents[1] == 0 ? 1 : extents[1];
        const std::size_t size_z = extents[2] == 0 ? 1 : extents[2];
        for(std::size_t i = 0 ; i < count ; ++i)
        {
            const std::size_t component    = i % components;
            const std::size_t voxel        = i / components;
            const std::size_t x            = voxel % extents[0];
            const std::size_t y            = (voxel / extents[0]) % size_y;
            const std::size_t z            = voxel / (extents[0] * size_y);
            const std::size_t source_x     = _axes[0] ? extents[0] - x - 1 : x;
            const std::size_t source_y     = _axes[1] ? size_y - y - 1 : y;
            const std::size_t source_z     = _axes[2] ? size_z - z - 1 : z;
            const std::size_t source_index =
                ((source_z * size_y + source_y) * extents[0] + source_x) * components + component;
            output[i] = input[source_index];
        }
    }
};

class flip_kernel final : public sight::compute::image::flip_provider
{
public:

    //------------------------------------------------------------------------------

    void flip(
        const sight::data::image& _in,
        sight::data::image& _out,
        const std::array<bool, 3>& _flip_axes
    ) override
    {
        _out.resize(_in.size(), _in.type(), _in.pixel_format());
        if(_in.num_elements() == 0)
        {
            return;
        }

        using sight::core::tools::dispatcher;
        using sight::core::tools::supported_dispatcher_types;
        dispatcher<supported_dispatcher_types, flip_cpu_functor>::invoke(
            _in.type(),
            _in,
            _out,
            _flip_axes
        );
    }
};

} // namespace sight::compute::detail::serial
