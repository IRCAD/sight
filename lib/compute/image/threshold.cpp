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

#include "compute/image/threshold.hpp"

#include <compute/__/extension/kernel.hpp>
#include <compute/image/detail.hpp>

#include <core/exceptionmacros.hpp>
#include <core/tools/dispatcher.hpp>

#include <limits>
#include <utility>

namespace sight::compute::image
{

//------------------------------------------------------------------------------

bool threshold_provider::supports_type(core::type _type) const
{
    return _type == core::type::INT8
           || _type == core::type::UINT8
           || _type == core::type::INT16
           || _type == core::type::UINT16
           || _type == core::type::INT32
           || _type == core::type::UINT32;
}

//------------------------------------------------------------------------------

static void execute_threshold(
    const data::image& _in,
    data::image& _out,
    std::int64_t _lower_threshold,
    std::int64_t _upper_threshold,
    bool _binary,
    backend_t _backend
)
{
    SIGHT_THROW_IF("Lower threshold must not exceed upper threshold.", _lower_threshold > _upper_threshold);

    extension::dispatch<threshold_provider>(
        _backend,
        [&](threshold_provider& _provider)
        {
            const auto count = detail::validate_image(_in);
            const auto type  = _in.type();
            if(count != 0 || type != core::type::NONE)
            {
                _provider.validate_type(_backend, type);
            }

            const auto validate_thresholds = []<class PixelT>(std::int64_t _lower, std::int64_t _upper)
                                             {
                                                 SIGHT_THROW_IF(
                                                     "Threshold range must fit the image pixel type.",
                                                     std::cmp_less(_lower, std::numeric_limits<PixelT>::min())
                                                     || std::cmp_greater(_upper, std::numeric_limits<PixelT>::max())
                                                 );
                                             };
            if(type != core::type::NONE)
            {
                core::tools::dispatcher<core::tools::integer_types, decltype(validate_thresholds)>::invoke(
                    type,
                    _lower_threshold,
                    _upper_threshold
                );
            }

            SIGHT_INFO(
                "sight::compute: dispatching range threshold operation to '" << to_string(_backend)
                << "' backend."
            );

            detail::execute(
                _in,
                _out,
                _provider,
                &threshold_provider::threshold,
                _lower_threshold,
                _upper_threshold,
                _binary
            );
        });
}

//------------------------------------------------------------------------------

void threshold(
    const data::image& _in,
    data::image& _out,
    std::int64_t _lower_threshold,
    std::int64_t _upper_threshold,
    bool _binary,
    backend_t _backend
)
{
    execute_threshold(_in, _out, _lower_threshold, _upper_threshold, _binary, _backend);
}

//------------------------------------------------------------------------------

void threshold(
    data::image& _image,
    std::int64_t _lower_threshold,
    std::int64_t _upper_threshold,
    bool _binary,
    backend_t _backend
)
{
    execute_threshold(_image, _image, _lower_threshold, _upper_threshold, _binary, _backend);
}

} // namespace sight::compute::image
