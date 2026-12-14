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

namespace sight::module::compute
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

static void activate_cpu_backend()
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
    sight::compute::set_selected_backend(sight::compute::backend_t::cpu);
}

//------------------------------------------------------------------------------

static void activate_backend(sight::compute::backend_t _backend)
{
    if(_backend == sight::compute::backend_t::cpu)
    {
        activate_cpu_backend();
        return;
    }

    const auto module_id = sight::compute::backend_module(_backend);
    const auto module    = sight::core::runtime::find_module(module_id);
    SIGHT_THROW_IF(
        "Compute backend module '" << module_id << "' is not enabled.",
        module == nullptr || !module->enabled()
    );
    SIGHT_THROW_IF(
        "No usable " << sight::compute::to_string(_backend) << " device detected.",
        !sight::compute::device_available(_backend)
    );

    if(!sight::compute::available(_backend))
    {
        sight::core::runtime::start_module(module_id);
    }

    SIGHT_THROW_IF(
        "Compute backend '" << sight::compute::to_string(_backend) << "' failed to register.",
        !sight::compute::available(_backend)
    );
    sight::compute::set_selected_backend(_backend);
}

//------------------------------------------------------------------------------

static std::vector<std::string> probe_backends()
{
    auto backends = sight::compute::available_backends();
    std::erase_if(
        backends,
        [](const std::string& _name)
        {
            try
            {
                const auto backend = sight::compute::backend(_name);
                return backend != sight::compute::backend_t::cpu && !sight::compute::device_available(backend);
            }
            catch(const std::exception& exception)
            {
                SIGHT_WARN("Could not probe compute backend '" << _name << "': " << exception.what());
                return true;
            }
        });

    return backends;
}

//-----------------------------------------------------------------------------

selector::selector() noexcept :
    has_notifications(has_signals::signals())
{
}

//-----------------------------------------------------------------------------

void selector::starting()
{
    if(sight::compute::selected_backend().has_value() || sight::compute::kokkos_runtime_owner().has_value())
    {
        SIGHT_WARN("A compute backend has already been selected. Restart the application to change it.");
        return;
    }

    const auto selection = m_selection.lock();
    const auto range     = m_range.lock();
    SIGHT_THROW_IF(
        "Compute backend selector requires selection and range data.",
        selection == nullptr || range == nullptr
    );

    auto backends = probe_backends();
    if(std::ranges::find(backends, "cpu") == backends.end())
    {
        SIGHT_THROW("The CPU reference backend is not built into this application.");
    }

    range->set_value(make_backend_range(backends));
    range->async_emit(this, sight::data::signals::MODIFIED);

    const auto saved_backend = selection->value();
    try
    {
        SIGHT_THROW_IF(
            "Compute backend '" << saved_backend << "' is not available on this system.",
            saved_backend.empty() || std::ranges::find(backends, saved_backend) == backends.end()
        );
        activate_backend(sight::compute::backend(saved_backend));
    }
    catch(const std::exception& exception)
    {
        const auto message = saved_backend.empty()
                             ? "No compute backend was selected; using the CPU backend."
                             : "Compute backend '" + saved_backend + "' is unavailable; using the CPU backend: "
                             + exception.what();
        SIGHT_WARN(message);
        this->warn(message);
        activate_cpu_backend();
        selection->set_value("cpu");
        selection->async_emit(this, sight::data::signals::MODIFIED);
    }
}

//------------------------------------------------------------------------------

void selector::updating()
{
}

//-----------------------------------------------------------------------------

void selector::stopping()
{
}

} // namespace sight::module::compute
