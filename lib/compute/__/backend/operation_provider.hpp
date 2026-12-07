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

#include <compute/__/backend/runtime.hpp>
#include <compute/__/backend/types.hpp>

#include <core/macros.hpp>

#include <concepts>
#include <optional>
#include <string_view>

namespace sight::compute
{

namespace extension
{

template<class Provider, class Function>
void dispatch(backend_t _backend, Function&& _function);

} // namespace extension

/// Backend-neutral base class for independently registered compute kernels.
class SIGHT_COMPUTE_CLASS_API operation_provider
{
public:

    SIGHT_DECLARE_CLASS(operation_provider);

    virtual ~operation_provider() = default;

    /// Called by the kernel factory before publication to bind the runtime declared by its extension.
    SIGHT_COMPUTE_API void bind_kokkos_runtime(std::optional<kokkos_provider_t> _runtime) noexcept;

private:

    /// Acquires dispatch protection for bound runtimes; CPU providers return an empty guard.
    [[nodiscard]] SIGHT_COMPUTE_API kokkos_runtime_use acquire_operation_use() const;

    template<class Provider, class Function>
    friend void extension::dispatch(backend_t _backend, Function&& _function);

    std::optional<kokkos_provider_t> m_kokkos_runtime;
};

/// Selects the best active backend that has an implementation of the requested provider class.
SIGHT_COMPUTE_API backend_t default_backend_for_operation(std::string_view _provider_classname);

//------------------------------------------------------------------------------

template<class Provider>
requires std::derived_from<Provider, operation_provider>
backend_t default_backend_for_operation()
{
    return default_backend_for_operation(Provider::classname());
}

} // namespace sight::compute
