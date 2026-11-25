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

#include <core/runtime/plugin.hpp>
#include <module/compute/backend/kokkos_provider.hxx>

namespace sight::module::compute::cuda
{

/// Registers the CUDA backend with sight::compute when this module is started, provided a CUDA
/// device is actually present — a module being linked in does not by itself mean the backend is usable.
struct plugin : public core::runtime::plugin
{
    plugin();
    ~plugin() noexcept override;

    SIGHT_MODULE_COMPUTE_CUDA_API void start() override;

    SIGHT_MODULE_COMPUTE_CUDA_API void stop() noexcept override;

    private:

        sight::module::compute::detail::kokkos_provider m_provider;
};

} // namespace sight::module::compute::cuda
