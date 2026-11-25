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

#include <sight/compute/__/config.hpp>

#include <cstdint>
#include <string_view>

namespace sight::compute
{

enum class backend_t : std::uint8_t
{
    cpu = 0, // Single-threaded CPU reference implementation.
    cuda,
    sycl,
    hip,
    threads // Host parallel execution space, currently provided by Kokkos Threads.
};

/// Identifies which provider owns the one process-wide Kokkos runtime.
enum class kokkos_provider_t : std::uint8_t
{
    host,
    cuda,
    sycl,
    hip
};

SIGHT_COMPUTE_API std::string_view to_string(backend_t _backend);

} // namespace sight::compute
