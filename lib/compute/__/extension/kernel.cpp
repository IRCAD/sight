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

#include "compute/__/extension/kernel.hpp"

#include <compute/__/backend/detail/registry.hpp>
#include <compute/__/backend/registration.hpp>

#include <core/runtime/runtime.hpp>

#include <algorithm>
#include <mutex>
#include <optional>
#include <string_view>
#include <utility>

namespace sight::compute::detail
{

//------------------------------------------------------------------------------

const kernel_info* find_kernel(const backend_registry& _registry, backend_t _backend, std::string_view _operation)
{
    const auto it = std::ranges::find_if(
        _registry.kernels,
        [&](const auto& _info)
        {
            return _info.backend == _backend && _info.operation == _operation
                   && (!_info.runtime || _info.runtime == _registry.kokkos_runtime_owner)
                   && (!_info.module || _info.module->enabled());
        });
    return it != _registry.kernels.end() ? &*it : nullptr;
}

//------------------------------------------------------------------------------

void ensure_kernels_parsed()
{
    auto& reg = get_backend_registry();
    {
        std::scoped_lock lock(reg.mutex);
        if(reg.kernels_parsed)
        {
            return;
        }
    }

    extension::kernel::parse_plugin_infos();
}

} // namespace sight::compute::detail

namespace sight::compute::extension
{

//------------------------------------------------------------------------------

void kernel::parse_plugin_infos()
{
    static std::mutex s_parse_mutex;
    std::scoped_lock parse_lock(s_parse_mutex);
    std::vector<detail::kernel_info> kernels;
    const auto parse_runtime = [](std::string_view _runtime) -> std::optional<kokkos_provider_t>
                               {
                                   if(_runtime == "host")
                                   {
                                       return kokkos_provider_t::host;
                                   }

                                   if(_runtime == "cuda")
                                   {
                                       return kokkos_provider_t::cuda;
                                   }

                                   if(_runtime == "hip")
                                   {
                                       return kokkos_provider_t::hip;
                                   }

                                   if(_runtime == "sycl")
                                   {
                                       return kokkos_provider_t::sycl;
                                   }

                                   throw std::invalid_argument(
                                             "Unknown compute kernel runtime '"
                                             + std::string(_runtime) + "'"
                                   );
                               };
    const auto append_kernel = [&](detail::kernel_info _info, std::string_view _backend_name)
                               {
                                   if(_info.operation.empty() || _info.implementation.empty()
                                      || _info.module == nullptr)
                                   {
                                       throw std::invalid_argument(
                                                 "A compute kernel declaration requires a type, implementation and owning module"
                                       );
                                   }

                                   for(const auto& previous : kernels)
                                   {
                                       if(previous.backend == _info.backend && previous.operation == _info.operation
                                          && (!previous.runtime || !_info.runtime || previous.runtime == _info.runtime))
                                       {
                                           throw std::logic_error(
                                                     "Duplicate compute kernel for operation '" + _info.operation
                                                     + "' and backend '" + std::string(_backend_name) + "'"
                                           );
                                       }
                                   }

                                   kernels.push_back(std::move(_info));
                               };

    for(const auto& extension : core::runtime::get_all_extensions_for_point("sight::compute::extension::operation"))
    {
        const auto& config = extension->get_config();
        detail::kernel_info info;
        info.operation = config.get<std::string>("type");
        info.module    = extension->get_module();
        if(config.get_optional<std::string>("backend"))
        {
            const auto backend_name = config.get<std::string>("backend");
            info.backend        = backend(backend_name);
            info.implementation = core::runtime::filter_id(
                config.get<std::string>("class", info.module ? info.module->identifier() + "::" : "")
            );
            if(const auto runtime = config.get_optional<std::string>("runtime"))
            {
                info.runtime = parse_runtime(*runtime);
            }

            append_kernel(std::move(info), backend_name);
        }
        else
        {
            if(info.operation.empty() || info.module == nullptr)
            {
                throw std::invalid_argument("A compute kernel declaration requires a type and owning module");
            }

            continue;
        }
    }

    auto& reg = detail::get_backend_registry();
    std::scoped_lock lock(reg.mutex);
    reg.kernels        = std::move(kernels);
    reg.kernels_parsed = true;
}

//------------------------------------------------------------------------------

void kernel::add_factory(std::string _implementation, factory_t _factory)
{
    _implementation = core::runtime::filter_id(_implementation);
    if(_implementation.empty() || !_factory)
    {
        throw std::invalid_argument("A compute kernel factory requires an implementation name and constructor");
    }

    auto& reg = detail::get_backend_registry();
    std::scoped_lock lock(reg.mutex);
    if(!reg.kernel_factories.emplace(std::move(_implementation), std::move(_factory)).second)
    {
        throw std::logic_error("A factory is already registered for this compute kernel implementation");
    }
}

//------------------------------------------------------------------------------

std::shared_ptr<operation_provider> kernel::make(std::string_view _provider_classname, backend_t _backend)
{
    detail::ensure_kernels_parsed();
    auto& reg = detail::get_backend_registry();
    detail::kernel_info info;
    {
        std::scoped_lock lock(reg.mutex);
        if(!reg.active_backends.contains(_backend))
        {
            throw std::logic_error("Compute backend '" + std::string(to_string(_backend)) + "' runtime is not active");
        }

        const auto* declaration = detail::find_kernel(reg, _backend, _provider_classname);
        if(declaration == nullptr)
        {
            throw std::logic_error(
                      "No compute kernel for operation '" + std::string(_provider_classname) + "' and backend '"
                      + std::string(to_string(_backend)) + "' with the active runtime"
            );
        }

        info = *declaration;
    }

    // Starting a module can register factories, so never hold the registry lock across this call.
    if(info.module)
    {
        static std::recursive_mutex s_module_start_mutex;
        std::scoped_lock module_lock(s_module_start_mutex);
        if(!info.module->is_started())
        {
            info.module->start();
        }
    }

    factory_t factory;
    {
        std::scoped_lock lock(reg.mutex);
        const auto it = reg.kernel_factories.find(info.implementation);
        if(it == reg.kernel_factories.end())
        {
            throw std::logic_error("Missing factory for compute kernel '" + info.implementation + "'");
        }

        factory = it->second;
    }

    auto result = factory();
    if(result == nullptr)
    {
        throw std::logic_error("Factory returned a null compute kernel: '" + info.implementation + "'");
    }

    result->bind_kokkos_runtime(info.runtime);
    return result;
}

} // namespace sight::compute::extension
