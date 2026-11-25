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

#include "choice_dialog.hpp"

#include <core/exceptionmacros.hpp>
#include <ui/__/dialog/selector.hpp>

#include <string_view>
#include <utility>
#include <vector>

namespace sight::module::compute::selector
{

choice_dialog::choice_dialog() noexcept :
    m_sig_selected(new_signal<signals::choice_t>(signals::SELECTED)),
    m_sig_canceled(new_signal<signals::void_t>(signals::CANCELED))
{
    new_slot(slots::SHOW, &choice_dialog::show, this);
}

//-----------------------------------------------------------------------------

void choice_dialog::starting()
{
}

//-----------------------------------------------------------------------------

void choice_dialog::stopping()
{
}

//-----------------------------------------------------------------------------

void choice_dialog::updating()
{
}

//-----------------------------------------------------------------------------

void choice_dialog::show()
{
    const auto range = m_range.lock();
    SIGHT_THROW_IF("Compute backend choice dialog requires data.range.", range == nullptr);

    std::vector<std::string> names;
    const std::string_view value(range->value());
    for(std::size_t begin = 0 ; begin < value.size() ; )
    {
        const auto end  = value.find(';', begin);
        const auto name = value.substr(begin, end == std::string_view::npos ? end : end - begin);
        if(!name.empty())
        {
            names.emplace_back(name);
        }

        if(end == std::string_view::npos)
        {
            break;
        }

        begin = end + 1;
    }

    SIGHT_THROW_IF("No compute backends are available to display.", names.empty());

    sight::ui::dialog::selector dialog;
    dialog.set_title("Compute backend");
    dialog.set_message("Select an available compute backend.");

    sight::ui::dialog::selector_base::choices_preset_t choices;
    choices.reserve(names.size());
    for(const auto& name : names)
    {
        choices.emplace_back(name, false);
    }

    dialog.set_choices_preset(std::move(choices));
    const auto selected = dialog.show();
    if(selected.empty())
    {
        m_sig_canceled->emit();
        return;
    }

    m_sig_selected->emit(selected.front());
}

} // namespace sight::module::compute::selector
