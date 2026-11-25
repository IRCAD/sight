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
#include <data/ptr.hpp>
#include <data/string.hpp>
#include <service/controller.hpp>

#include <string>

namespace sight::module::compute::selector
{

class choice_dialog final : public service::controller
{
public:

    SIGHT_DECLARE_SERVICE(choice_dialog, service::controller);

    struct signals final
    {
        using choice_t = core::com::signal<void (std::string)>;
        using void_t   = core::com::signal<void ()>;

        static inline const signal_key_t SELECTED = "selected";
        static inline const signal_key_t CANCELED = "canceled";
    };

    struct slots final
    {
        static inline const slot_key_t SHOW = "show";
    };

    choice_dialog() noexcept;
    ~choice_dialog() noexcept final = default;

    void show();

protected:

    void starting() final;
    void stopping() final;
    void updating() final;

private:

    signals::choice_t::sptr m_sig_selected;
    signals::void_t::sptr m_sig_canceled;

    data::ptr<data::string, data::access::in> m_range {this, "data.range"};
};

} // namespace sight::module::compute::selector
