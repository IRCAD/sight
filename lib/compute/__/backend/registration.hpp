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

#include <compute/__/backend/types.hpp>

#include <string>
#include <string_view>
#include <vector>

namespace sight::compute
{

/// Parses an execution backend name, including the programmatic "threads" backend.
SIGHT_COMPUTE_API backend_t backend(std::string_view _short_name);

/// Returns the discovered runtime module that implements this backend.
SIGHT_COMPUTE_API std::string backend_module(backend_t _backend);

/// Returns selector choices from enabled backend module descriptors, without loading their libraries.
SIGHT_COMPUTE_API std::vector<std::string> available_backends();

/// Queries the vendor SDK without loading the backend's Kokkos libraries. Host backends return true.
SIGHT_COMPUTE_API bool device_available(backend_t _backend);

} // namespace sight::compute
