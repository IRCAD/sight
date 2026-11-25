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

#include "compute/image/flip.hpp"

#include <compute/__/extension/kernel.hpp>
#include <compute/image/detail.hpp>

namespace sight::compute::image
{

//------------------------------------------------------------------------------

bool flip_provider::supports_type(core::type _type) const
{
    return _type == core::type::INT8
           || _type == core::type::UINT8
           || _type == core::type::INT16
           || _type == core::type::UINT16
           || _type == core::type::INT32
           || _type == core::type::UINT32
           || _type == core::type::INT64
           || _type == core::type::UINT64
           || _type == core::type::FLOAT32
           || _type == core::type::FLOAT64;
}

//------------------------------------------------------------------------------

static void execute_flip(
    const data::image& _in,
    data::image& _out,
    const std::array<bool, 3>& _flip_axes,
    backend_t _backend
)
{
    const auto impl  = extension::get_kernel<flip_provider>(_backend);
    const auto count = detail::validate_image(_in);
    if(count != 0 || _in.type() != core::type::NONE)
    {
        impl->validate_type(_backend, _in.type());
    }

    SIGHT_INFO("sight::compute: dispatching flip operation to '" << to_string(_backend) << "' backend.");

    detail::execute(
        _in,
        _out,
        count,
        [&](const data::image& _source, data::image& _target)
        {
            impl->flip(_source, _target, _flip_axes);
        });
}

//------------------------------------------------------------------------------

void flip(
    const data::image& _in,
    data::image& _out,
    const std::array<bool, 3>& _flip_axes,
    backend_t _backend
)
{
    execute_flip(_in, _out, _flip_axes, _backend);
}

//------------------------------------------------------------------------------

void flip(data::image& _image, const std::array<bool, 3>& _flip_axes, backend_t _backend)
{
    execute_flip(_image, _image, _flip_axes, _backend);
}

} // namespace sight::compute::image
