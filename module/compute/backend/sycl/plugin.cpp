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

#include "module/compute/backend/sycl/plugin.hpp"

#include "core/spy_log.hpp"
#include "module/compute/backend/sycl/init.hpp"

#include <compute/__/backend/registration.hpp>
#include <compute/__/backend/types.hpp>

namespace sight::module::compute::sycl
{

SIGHT_REGISTER_PLUGIN("sight::module::compute::sycl::plugin");

plugin::~plugin() noexcept = default;

plugin::plugin() :
    m_provider(
        sight::compute::kokkos_provider_t::sycl,
        kokkos_initialize,
        kokkos_finalize,
        sight::compute::backend_t::sycl
    )
{
}

//------------------------------------------------------------------------------

void plugin::start()
{
    if(sight::compute::device_available(sight::compute::backend_t::sycl))
    {
        SIGHT_INFO("sight::compute::sycl: SYCL GPU detected, initializing Kokkos.");
        m_provider.start();
    }
    else
    {
        SIGHT_INFO("sight::compute::sycl: No usable SYCL GPU detected. Skipping Kokkos initialization.");
    }
}

//------------------------------------------------------------------------------

void plugin::stop() noexcept
{
    m_provider.stop();
}

} // namespace sight::module::compute::sycl
