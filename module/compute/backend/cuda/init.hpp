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

#include "sight/module/compute/backend/cuda/config.hpp"

// Deliberately Kokkos-free: this is the only header plugin.cpp (a plain .cpp/CXX file) is allowed to
// see. Everything that actually touches Kokkos lives in init.cu, compiled as CUDA, so CUDA-only
// compile options never land on plugin.cpp or on Sight's auto-generated registerServices.cpp.

namespace sight::module::compute::cuda
{

/// Initializes Kokkos for the CUDA backend.
SIGHT_MODULE_COMPUTE_CUDA_API void kokkos_initialize();

/// Finalizes Kokkos for the CUDA backend.
SIGHT_MODULE_COMPUTE_CUDA_API void kokkos_finalize();

} // namespace sight::module::compute::cuda
