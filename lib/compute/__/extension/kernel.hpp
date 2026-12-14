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

#include <compute/__/backend/operation_provider.hpp>

#include <concepts>
#include <functional>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>

namespace sight::compute::extension
{

/// XML declarations select implementations; factories are registered when their libraries are loaded.
namespace kernel
{

using factory_t = std::function<std::shared_ptr<operation_provider>()>;

/// Atomically replaces declarations from enabled Sight extensions. Also called lazily on first dispatch.
SIGHT_COMPUTE_API void parse_plugin_infos();

SIGHT_COMPUTE_API void add_factory(std::string _implementation, factory_t _factory);

/// Starts the implementation's module if needed, then constructs a fresh kernel for an active backend.
[[nodiscard]] SIGHT_COMPUTE_API std::shared_ptr<operation_provider> make(
    std::string_view _provider_classname,
    backend_t _backend
);

/// Resolves an unguarded provider for internal discovery and tests. Execute operations through dispatch().
template<class Provider>
requires std::derived_from<Provider, operation_provider>
std::shared_ptr<Provider> get_kernel(backend_t _backend = default_backend_for_operation<Provider>())
{
    const auto& provider_classname = Provider::classname();
    auto impl                      = std::dynamic_pointer_cast<Provider>(kernel::make(provider_classname, _backend));
    if(impl == nullptr)
    {
        throw std::logic_error(
                  "Incompatible compute kernel interface for provider '" + provider_classname
                  + "' and backend '" + std::string(to_string(_backend)) + "'"
        );
    }

    return impl;
}

} // namespace kernel

/// Resolves a provider and invokes the callback synchronously.
/// Kokkos callbacks run on the runtime's owner thread and keep the runtime alive until local cleanup finishes.
/// CPU reference callbacks run on the calling thread.
/// Acquire buffer access inside the callback and include staging, kernel execution, and result publication in it.
/// Throws before entering the callback if resolution fails or the bound runtime is unavailable.
template<class Provider, class Function>
void dispatch(backend_t _backend, Function&& _function)
{
    const auto provider = kernel::get_kernel<Provider>(_backend);
    provider->operation_provider::invoke([&]{std::invoke(std::forward<Function>(_function), *provider);});
}

} // namespace sight::compute::extension
