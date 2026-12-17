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

#include <cstdint>

namespace sight::compute::image
{

class SIGHT_COMPUTE_IMAGE_CLASS_API threshold_provider : public image_operation_provider
{
public:

    SIGHT_DECLARE_CLASS(threshold_provider, image_operation_provider);

    /// Threshold kernels support the same 8-, 16-, and 32-bit integer types as Sight's image filters.
    [[nodiscard]] SIGHT_COMPUTE_IMAGE_API bool supports_type(core::type _type) const override;

    /// Allocates the result with the source layout and computes it.
    /// Source and destination must have distinct storage.
    virtual void threshold(
        const data::image& _in,
        data::image& _out,
        std::int64_t _lower_threshold,
        std::int64_t _upper_threshold,
        bool _binary
    ) = 0;
};

/**
 * @brief Keep pixels inside the inclusive threshold range; pixels outside become zero.
 *
 * In binary mode, pixels inside the range become the maximum value of their pixel type. Otherwise their original
 * values are preserved. Supported pixel types are signed and unsigned 8-, 16-, and 32-bit integers; both bounds
 * must fit the image pixel type.
 *
 * The caller must keep the source and destination locked for the duration of the call.
 *
 * @param _in Source image.
 * @param _out Destination image; its pixel descriptor is derived from the source.
 * @param _lower_threshold Inclusive lower bound; must not exceed @a _upper_threshold.
 * @param _upper_threshold Inclusive upper bound.
 * @param _binary If true, pixels inside the range become the maximum value of the pixel type.
 * @param _backend Defaults to the best active backend with a threshold provider, honoring an explicit process-wide
 * selection. Pass a specific backend to force it.
 *
 * @throws core::exception if the threshold range is invalid.
 * @throws std::invalid_argument if the implementation does not support the pixel type.
 * @throws std::logic_error if the backend runtime is inactive, no matching kernel exists, or an opted-in backend
 * selector has not resolved its selection yet.
 */
SIGHT_COMPUTE_IMAGE_API void threshold(
    const data::image& _in,
    data::image& _out,
    std::int64_t _lower_threshold,
    std::int64_t _upper_threshold,
    bool _binary,
    backend_t _backend = default_backend_for_operation<threshold_provider>()
);

/// The caller must keep the image locked for the duration of the in-place operation.
SIGHT_COMPUTE_IMAGE_API void threshold(
    data::image& _image,
    std::int64_t _lower_threshold,
    std::int64_t _upper_threshold,
    bool _binary,
    backend_t _backend = default_backend_for_operation<threshold_provider>()
);

} // namespace sight::compute::image
