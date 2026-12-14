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

#include <core/notification/has_notifications.hpp>
#include <data/ptr.hpp>
#include <data/string.hpp>
#include <service/controller.hpp>

namespace sight::module::compute
{

/**
 * @brief Activates the persisted compute backend at application startup.
 *
 * The selector probes available devices to populate data.range, then activates data.selection. If that backend is
 * missing or unavailable, it notifies the user and activates the CPU backend. Bind data.selection to a preference
 * string and expose it with sight::module::ui::qt::settings to let users choose a backend for the next launch.
 *
 * @section XML XML configuration
 * @code{.xml}
   <object uid="compute_backend" type="sight::data::string" preference="true" value="cpu" />
   <object uid="compute_backend_range" type="sight::data::string" />
   <service uid="compute_backend_selector" type="sight::module::compute::selector">
       <data selection="${compute_backend}" range="${compute_backend_range}" />
   </service>
 * @endcode
 */
class selector final : public service::controller,
                       public core::notification::has_notifications
{
public:

    SIGHT_DECLARE_SERVICE(selector, service::controller);

    selector() noexcept;
    ~selector() noexcept final = default;

protected:

    void starting() final;
    void stopping() final;
    void updating() final;

private:

    data::ptr<data::string, data::access::inout> m_selection {this, "data.selection"};
    data::ptr<data::string, data::access::inout> m_range {this, "data.range"};
};

} // namespace sight::module::compute
