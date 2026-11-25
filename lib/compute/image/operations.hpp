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

#include <compute/__/backend/operation_provider.hpp>
#include <core/macros.hpp>
#include <sight/compute/image/config.hpp>

#include <core/exceptionmacros.hpp>
#include <core/type.hpp>

#include <data/image.hpp>

#include <stdexcept>
#include <string>

namespace sight::compute::image
{

class SIGHT_COMPUTE_IMAGE_CLASS_API image_operation_provider : public operation_provider
{
public:

    SIGHT_DECLARE_CLASS(image_operation_provider, operation_provider);

    //------------------------------------------------------------------------------

    [[nodiscard]] SIGHT_COMPUTE_IMAGE_API virtual bool supports_type([[maybe_unused]] core::type _type) const = 0;

    /// Throws if this provider does not support the requested scalar type.
    SIGHT_COMPUTE_IMAGE_API void validate_type(backend_t _backend, core::type _type) const
    {
        SIGHT_THROW_EXCEPTION_IF(
            std::invalid_argument(
                "sight::compute backend '" + std::string(to_string(_backend))
                + "' does not support the requested image pixel type."
            ),
            !supports_type(_type)
        );
    }
};

} // namespace sight::compute::image
