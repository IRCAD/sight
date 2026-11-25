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

#include "module/compute/backend/cpu/plugin.hpp"

#include <compute/__/backend/runtime.hpp>
#include <compute/__/backend/types.hpp>

namespace sight::module::compute::cpu
{

//-----------------------------------------------------------------------------

SIGHT_REGISTER_PLUGIN("sight::module::compute::cpu::plugin");

//-----------------------------------------------------------------------------

plugin::~plugin() noexcept = default;

//-----------------------------------------------------------------------------

void plugin::start()
{
    sight::compute::register_backend_runtime(sight::compute::backend_t::cpu);
}

//-----------------------------------------------------------------------------

void plugin::stop() noexcept
{
    sight::compute::unregister_backend_runtime(sight::compute::backend_t::cpu);
}

//-----------------------------------------------------------------------------

} // namespace sight::module::compute::cpu
