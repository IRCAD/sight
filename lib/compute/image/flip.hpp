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

#include <sight/compute/image/config.hpp>

#include <compute/image/operations.hpp>

#include <data/image.hpp>

#include <array>

namespace sight::compute::image
{

class SIGHT_COMPUTE_IMAGE_CLASS_API flip_provider : public image_operation_provider
{
public:

    SIGHT_DECLARE_CLASS(flip_provider, image_operation_provider);

    [[nodiscard]] SIGHT_COMPUTE_IMAGE_API bool supports_type(core::type _type) const override;

    /// Allocates the result with the source layout and computes it.
    /// Source and destination must have distinct storage.
    virtual void flip(
        const data::image& _in,
        data::image& _out,
        const std::array<bool, 3>& _flip_axes
    ) = 0;
};

/**
 * @brief Flip a locked image along selected spatial axes.
 *
 * Pixels are x-fastest, with each voxel's components stored contiguously. Dimensions must be canonical:
 * absent dimensions follow present dimensions. The operation may be performed in place.
 *
 * The caller must keep the source and destination locked for the duration of the call.
 *
 * @param _in Source image.
 * @param _out Destination image; its pixel descriptor is derived from the source.
 * @param _flip_axes Spatial axes to reverse.
 * @param _backend Defaults to the best active backend with a flip provider, honoring an explicit process-wide
 * selection. Pass a specific backend to force it.
 *
 * @throws core::exception if the non-empty buffer layout is invalid or overflows.
 * @throws std::invalid_argument if the implementation does not support the pixel type.
 * @throws std::logic_error if the backend runtime is inactive, no matching kernel exists, or an opted-in backend
 * selector has not resolved its selection yet.
 */
SIGHT_COMPUTE_IMAGE_API void flip(
    const data::image& _in,
    data::image& _out,
    const std::array<bool, 3>& _flip_axes,
    backend_t _backend = default_backend_for_operation<flip_provider>()
);

/// The caller must keep the image locked for the duration of the in-place operation.
SIGHT_COMPUTE_IMAGE_API void flip(
    data::image& _image,
    const std::array<bool, 3>& _flip_axes,
    backend_t _backend = default_backend_for_operation<flip_provider>()
);

} // namespace sight::compute::image
