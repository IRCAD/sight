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

#include "sight/module/compute/selector/config.hpp"

#include <core/runtime/plugin.hpp>

namespace sight::module::compute::selector
{

struct plugin final : public core::runtime::plugin
{
    ~plugin() noexcept final = default;

    SIGHT_MODULE_COMPUTE_SELECTOR_API void start() final;
    SIGHT_MODULE_COMPUTE_SELECTOR_API void stop() noexcept final;
};

} // namespace sight::module::compute::selector
