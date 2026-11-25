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

#include "compute/__/backend/registration.hpp"

#include <core/runtime/runtime.hpp>

#include <boost/dll/shared_library.hpp>

#include <map>
#include <mutex>
#include <stdexcept>
#include <string>

namespace sight::compute
{

//------------------------------------------------------------------------------

backend_t backend(std::string_view _short_name)
{
    for(const auto candidate : {backend_t::cpu, backend_t::cuda, backend_t::hip, backend_t::sycl, backend_t::threads})
    {
        if(to_string(candidate) == _short_name)
        {
            return candidate;
        }
    }

    throw std::invalid_argument("Unknown compute backend '" + std::string(_short_name) + "'");
}

//------------------------------------------------------------------------------

std::string backend_module(backend_t _backend)
{
    const auto name      = _backend == backend_t::threads ? "cpu_parallel" : to_string(_backend);
    const auto module_id = "sight::module::compute::" + std::string(name);
    if(core::runtime::find_module(module_id) == nullptr)
    {
        throw std::invalid_argument("Compute backend module '" + module_id + "' was not discovered");
    }

    return module_id;
}

//------------------------------------------------------------------------------

std::vector<std::string> available_backends()
{
    std::vector<std::string> result;
    for(const auto candidate : {backend_t::cpu, backend_t::cuda, backend_t::hip, backend_t::sycl})
    {
        const auto name   = to_string(candidate);
        const auto module = core::runtime::find_module("sight::module::compute::" + std::string(name));
        if(module && module->enabled())
        {
            result.emplace_back(name);
        }
    }

    return result;
}

//------------------------------------------------------------------------------

bool device_available(backend_t _backend)
{
    if(_backend == backend_t::cpu || _backend == backend_t::threads)
    {
        return true;
    }

    const auto module = core::runtime::find_module(backend_module(_backend));
    const auto name   = "sight_compute_" + std::string(to_string(_backend));

    // Keep SDK libraries loaded, but never load a compute module just to probe its hardware.
    static std::mutex s_mutex;
    static std::map<backend_t, boost::dll::shared_library> s_probes;
    std::scoped_lock lock(s_mutex);
    auto& probe = s_probes[_backend];
    if(!probe.is_loaded())
    {
        probe.load(
            (module->get_library_location() / (name + "_probe")).string(),
            boost::dll::load_mode::append_decorations
        );
    }

    return probe.get<bool()>(name + "_device_available")();
}

//------------------------------------------------------------------------------

} // namespace sight::compute
