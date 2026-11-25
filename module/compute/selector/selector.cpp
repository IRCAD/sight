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

#include "selector.hpp"

#include <compute/__/backend/registration.hpp>
#include <compute/__/backend/runtime.hpp>
#include <compute/__/backend/types.hpp>

#include <core/exceptionmacros.hpp>
#include <core/runtime/runtime.hpp>
#include <core/spy_log.hpp>

#include <algorithm>
#include <exception>
#include <string>
#include <vector>

namespace sight::module::compute::selector
{

//------------------------------------------------------------------------------

static std::string make_backend_range(const std::vector<std::string>& _backends)
{
    std::string range;
    for(const auto& name : _backends)
    {
        if(!range.empty())
        {
            range += ';';
        }

        range += name;
    }

    return range;
}

//------------------------------------------------------------------------------

static sight::compute::backend_t activate_cpu_backend()
{
    constexpr auto module_id = "sight::module::compute::cpu_parallel";
    const auto module        = sight::core::runtime::find_module(module_id);
    if(module != nullptr && module->enabled() && !sight::compute::kokkos_runtime_owner().has_value())
    {
        try
        {
            sight::core::runtime::start_module(module_id);
        }
        catch(const std::exception& exception)
        {
            SIGHT_WARN("Could not start the optional Threads provider: " << exception.what());
        }
    }

    SIGHT_THROW_IF(
        "The CPU reference backend did not register a usable implementation.",
        !sight::compute::available(sight::compute::backend_t::cpu)
    );
    return sight::compute::backend_t::cpu;
}

//------------------------------------------------------------------------------

static sight::compute::backend_t activate_backend(sight::compute::backend_t _selected_backend)
{
    if(_selected_backend == sight::compute::backend_t::cpu)
    {
        return activate_cpu_backend();
    }

    if(sight::compute::available(_selected_backend))
    {
        return _selected_backend;
    }

    SIGHT_THROW_IF(
        "A Kokkos runtime has already been claimed. Restart the application to use another GPU backend.",
        sight::compute::kokkos_runtime_owner().has_value()
    );

    const auto module_id = sight::compute::backend_module(_selected_backend);
    const auto module    = sight::core::runtime::find_module(module_id);
    if(module != nullptr && module->enabled())
    {
        SIGHT_THROW_IF(
            "No usable " << sight::compute::to_string(_selected_backend) << " device detected.",
            !sight::compute::device_available(_selected_backend)
        );
        sight::core::runtime::start_module(module_id);
    }

    SIGHT_THROW_IF(
        "Compute backend '" << sight::compute::to_string(_selected_backend)
        << "' is unavailable (module not enabled, startup failed, or no usable hardware detected).",
        !sight::compute::available(_selected_backend)
    );
    return _selected_backend;
}

//-----------------------------------------------------------------------------

selector::selector() noexcept :
    has_notifications(has_signals::signals()),
    m_sig_selection_requested(new_signal<signals::void_t>(signals::SELECTION_REQUESTED)),
    m_sig_ready(new_signal<signals::void_t>(signals::READY))
{
    new_slot(slots::REQUEST_SELECTION, &selector::request_selection, this);
    new_slot(slots::TRY_SELECTION, &selector::try_selection, this);
}

//-----------------------------------------------------------------------------

void selector::starting()
{
    const auto backends = sight::compute::available_backends();
    SIGHT_THROW_IF("No compute backend is built into this application.", backends.empty());

    std::string selected_name;
    {
        const auto selection = m_selection.lock();
        const auto values    = m_range.lock();
        SIGHT_THROW_IF(
            "Compute backend selector requires selection and range data.",
            selection == nullptr || values == nullptr
        );

        sight::compute::set_backend_selection_required(true);
        sight::compute::clear_selected_backend();
        values->set_value(make_backend_range(backends));
        values->async_emit(this, sight::data::signals::MODIFIED);
        selected_name = selection->value();
    }

    if(selected_name.empty())
    {
        this->request_selection();
    }
    else
    {
        this->try_selection(std::move(selected_name));
    }
}

//------------------------------------------------------------------------------

void selector::stopping()
{
    sight::compute::clear_selected_backend();
    sight::compute::set_backend_selection_required(false);
}

//-----------------------------------------------------------------------------

void selector::updating()
{
}

//-----------------------------------------------------------------------------

void selector::request_selection()
{
    m_sig_selection_requested->emit();
}

//-----------------------------------------------------------------------------

void selector::try_selection(std::string _name)
{
    const auto backends = sight::compute::available_backends();
    if(std::ranges::find(backends, _name) == backends.end())
    {
        this->warn("Compute backend '" + _name + "' is not built into this application.");
        this->request_selection();
        return;
    }

    const auto requested_backend = sight::compute::backend(_name);
    try
    {
        const auto active_backend = activate_backend(requested_backend);
        const auto active_name    = std::string(sight::compute::to_string(active_backend));

        sight::compute::set_selected_backend(active_backend);
        const auto selection = m_selection.lock();
        SIGHT_THROW_IF("Compute backend selector has no data.selection object.", selection == nullptr);
        selection->set_value(active_name);
        selection->async_emit(this, sight::data::signals::MODIFIED);
        m_sig_ready->async_emit();

        SIGHT_INFO("sight::compute: selected '" << active_name << "' backend.");
    }
    catch(const std::exception& exception)
    {
        if(requested_backend == sight::compute::backend_t::cpu)
        {
            this->fail("The CPU reference backend could not be started: " + std::string(exception.what()));
            throw;
        }

        const auto message = "Compute backend '" + _name + "' is unavailable: " + exception.what();
        SIGHT_WARN(message);
        this->warn(message);
        this->request_selection();
    }
}

} // namespace sight::module::compute::selector
