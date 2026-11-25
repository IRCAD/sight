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

#include "plugin.hpp"

#include "module/compute/backend/cpu_parallel/init.hpp"

namespace sight::module::compute::cpu_parallel
{

SIGHT_REGISTER_PLUGIN("sight::module::compute::cpu_parallel::plugin");

plugin::plugin() :
    m_provider(
        sight::compute::kokkos_provider_t::host,
        kokkos_initialize,
        kokkos_finalize
    )
{
}

//------------------------------------------------------------------------------

void plugin::start()
{
    m_provider.start();
}

//------------------------------------------------------------------------------

void plugin::stop() noexcept
{
    m_provider.stop();
}

} // namespace sight::module::compute::cpu_parallel
