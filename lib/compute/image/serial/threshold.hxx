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

#include <compute/image/threshold.hpp>

#include <core/tools/dispatcher.hpp>

#include <limits>

namespace sight::compute::detail::serial
{

struct threshold_cpu_functor
{
    //------------------------------------------------------------------------------

    template<class PixelT>
    void operator()(
        const sight::data::image& _in,
        sight::data::image& _out,
        std::int64_t _lower,
        std::int64_t _upper,
        bool _binary
    ) const
    {
        const auto lower           = static_cast<PixelT>(_lower);
        const auto upper           = static_cast<PixelT>(_upper);
        constexpr PixelT max_value = std::numeric_limits<PixelT>::max();

        const auto input_access = _in.read_access();
        auto output_access      = _out.write_access();
        const auto* input       = static_cast<const PixelT*>(input_access.data());
        auto* output            = static_cast<PixelT*>(output_access.writable_data());

        for(std::size_t i = 0 ; i < _in.num_elements() ; ++i)
        {
            const PixelT value = input[i];
            output[i] = value<lower || value> upper ? PixelT(0) : (_binary ? max_value : value);
        }
    }
};

class threshold_kernel final : public sight::compute::image::threshold_provider
{
public:

    //------------------------------------------------------------------------------

    void threshold(
        const sight::data::image& _in,
        sight::data::image& _out,
        std::int64_t _lower_threshold,
        std::int64_t _upper_threshold,
        bool _binary
    ) override
    {
        _out.resize(_in.size(), _in.type(), _in.pixel_format());
        if(_in.num_elements() == 0)
        {
            return;
        }

        sight::core::tools::dispatcher<sight::core::tools::integer_types, threshold_cpu_functor>::invoke(
            _in.type(),
            _in,
            _out,
            _lower_threshold,
            _upper_threshold,
            _binary
        );
    }
};

} // namespace sight::compute::detail::serial
