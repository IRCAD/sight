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

#include <compute/__/backend/types.hpp>

#include <memory>
#include <optional>

namespace sight::core::thread
{

class worker;

} // namespace sight::core::thread

namespace sight::compute
{

namespace detail
{

/// Binds the worker that initialized the Kokkos runtime. The provider keeps it alive until finalization completes.
SIGHT_COMPUTE_API void set_kokkos_worker(const std::shared_ptr<core::thread::worker>& _worker);

} // namespace detail

class SIGHT_COMPUTE_CLASS_API kokkos_runtime_use final
{
public:

    kokkos_runtime_use() noexcept                            = default;
    kokkos_runtime_use(const kokkos_runtime_use&)            = delete;
    kokkos_runtime_use& operator=(const kokkos_runtime_use&) = delete;
    SIGHT_COMPUTE_API kokkos_runtime_use(kokkos_runtime_use&& _other) noexcept;
    kokkos_runtime_use& operator=(kokkos_runtime_use&&) = delete;
    SIGHT_COMPUTE_API ~kokkos_runtime_use() noexcept;

private:

    explicit kokkos_runtime_use(kokkos_provider_t _provider) noexcept;

    std::optional<kokkos_provider_t> m_provider;

    friend SIGHT_COMPUTE_API kokkos_runtime_use acquire_kokkos_runtime_use(kokkos_provider_t _provider);
};

/// Marks a backend runtime active. Called by provider modules after successful initialization.
SIGHT_COMPUTE_API void register_backend_runtime(backend_t _backend);

/// Marks a backend runtime inactive.
SIGHT_COMPUTE_API void unregister_backend_runtime(backend_t _backend);

/**
 * @brief Returns whether a backend runtime is active in this process, including whether its underlying hardware and
 * runtime initialized successfully.
 */
SIGHT_COMPUTE_API bool available(backend_t _backend);

/// Returns the selected backend when set; otherwise prefers GPUs, then host Threads, then the CPU reference backend.
/// Throws when explicit selection is required but has not yet been resolved.
SIGHT_COMPUTE_API backend_t default_backend();

/// Selects the backend used by operations that do not specify one explicitly.
SIGHT_COMPUTE_API void set_selected_backend(backend_t _backend);

/// Requires an explicit selection instead of automatic dispatch.
SIGHT_COMPUTE_API void set_backend_selection_required(bool _required);

/// Clears the explicit selection and restores automatic dispatch.
SIGHT_COMPUTE_API void clear_selected_backend();

/// Returns the explicitly selected backend, if a selector has set one.
SIGHT_COMPUTE_API std::optional<backend_t> selected_backend();

/// Claims the process-wide Kokkos runtime for one provider. The claim is permanent for this process.
SIGHT_COMPUTE_API void acquire_kokkos_runtime(kokkos_provider_t _provider);

/// Opens the gate for Kokkos-backed operations after successful runtime initialization.
SIGHT_COMPUTE_API void activate_kokkos_runtime(kokkos_provider_t _provider);

/// Closes the gate so no new Kokkos-backed operation can start.
SIGHT_COMPUTE_API void close_kokkos_runtime(kokkos_provider_t _provider);

/// Waits until every Kokkos-backed operation that acquired a use guard has returned.
SIGHT_COMPUTE_API void wait_for_kokkos_runtime_users(kokkos_provider_t _provider);

/// Acquires a use guard, throwing if the specified runtime is not accepting operations.
[[nodiscard]] SIGHT_COMPUTE_API kokkos_runtime_use acquire_kokkos_runtime_use(kokkos_provider_t _provider);

/// Returns the permanent runtime owner, including after initialization failure or shutdown.
SIGHT_COMPUTE_API std::optional<kokkos_provider_t> kokkos_runtime_owner();

} // namespace sight::compute
