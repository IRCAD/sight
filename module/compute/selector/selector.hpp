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

#include <core/com/signal.hpp>
#include <core/notification/has_notifications.hpp>
#include <data/ptr.hpp>
#include <data/string.hpp>
#include <service/controller.hpp>

#include <string>

namespace sight::module::compute::selector
{

/**
 * @brief Activates a saved backend choice or requests one until an available backend is activated.
 *
 * Bind data.selection to a preference-marked string and data.range to a string used by the choice dialog and settings
 * combobox. Connect selection_requested to the dialog's show slot, its selected signal to try_selection, and
 * notification_created to a notification consumer. Start compute-dependent workflows only after ready. The preference
 * service must restore data.selection before this service starts. While running, the selector requires an explicit
 * backend choice and blocks automatic dispatch until activation succeeds. Stopping it restores automatic dispatch.
 *
 * @section Signals Signals
 * - \b selection_requested(): emitted when the user needs to choose a backend.
 * - \b ready(): emitted after the selected backend has been activated.
 * - \b notification_created(...): inherited signal for backend selection notifications.
 *
 * @section Slots Slots
 * - \b request_selection(): requests the backend choice dialog.
 * - \b try_selection(std::string): attempts to activate the selected backend.
 *
 * @section XML XML configuration
 * @code{.xml}
   <object uid="compute_backend" type="sight::data::string" preference="true" />
   <object uid="compute_backend_range" type="sight::data::string" />
   <service uid="compute_backend_selector" type="sight::module::compute::selector::selector">
       <data selection="${compute_backend}" range="${compute_backend_range}" />
   </service>
   <service uid="compute_backend_dialog" type="sight::module::compute::selector::choice_dialog">
       <data range="${compute_backend_range}" />
   </service>
   <service uid="compute_backend_notifier" type="sight::module::ui::qt::notifier" />
   <connect>
       <signal>compute_backend_selector/selection_requested</signal>
       <slot>compute_backend_dialog/show</slot>
   </connect>
   <connect>
       <signal>compute_backend_dialog/selected</signal>
       <slot>compute_backend_selector/try_selection</slot>
   </connect>
   <connect>
       <signal>compute_backend_dialog/canceled</signal>
       <slot>compute_backend_selector/request_selection</slot>
   </connect>
   <connect>
       <signal>compute_backend_selector/notification_created</signal>
       <slot>compute_backend_notifier/add_notification</slot>
   </connect>
   @endcode
 * Connect compute_backend_selector/ready to the application-specific slot that starts compute-dependent workflows.
 */
class selector final : public service::controller,
                       public core::notification::has_notifications
{
public:

    SIGHT_DECLARE_SERVICE(selector, service::controller);

    struct signals final
    {
        using void_t = core::com::signal<void ()>;

        static inline const signal_key_t SELECTION_REQUESTED = "selection_requested";
        static inline const signal_key_t READY               = "ready";
    };

    struct slots final
    {
        static inline const slot_key_t REQUEST_SELECTION = "request_selection";
        static inline const slot_key_t TRY_SELECTION     = "try_selection";
    };

    selector() noexcept;
    ~selector() noexcept final = default;

    void request_selection();
    void try_selection(std::string _name);

protected:

    void starting() final;
    void stopping() final;
    void updating() final;

private:

    signals::void_t::sptr m_sig_selection_requested;
    signals::void_t::sptr m_sig_ready;

    data::ptr<data::string, data::access::inout> m_selection {this, "data.selection"};
    data::ptr<data::string, data::access::inout> m_range {this, "data.range"};
};

} // namespace sight::module::compute::selector
