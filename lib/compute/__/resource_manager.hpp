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

#include <sight/compute/__/config.hpp>

#include <core/memory/buffer_object.hpp>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>

namespace sight::compute
{

/// Storage-backed device activity since the last reset, plus currently reserved bytes.
struct resource_statistics
{
    /// Successful host-to-device copies; device-to-device copies are excluded.
    std::uint64_t uploads {};
    /// Successful device-to-host copies, including eviction and shutdown writeback.
    std::uint64_t downloads {};
    /// Granted allocation reservations, including unpublished staging.
    std::uint64_t allocations {};
    /// Successful cache evictions performed to make allocation capacity available.
    std::uint64_t evictions {};
    /// Currently reserved device bytes across all execution domains.
    std::size_t bytes {};
};

/**
 * @brief Bounds storage-backed device allocations and tracks completed representations for LRU eviction.
 *
 * Storage owns its representation; the registry keeps weak references and records successful use.
 * The default limit is 1 GiB per execution domain, including unpublished staging allocations.
 * Transfers run outside the registry mutex. Execution domains identify the backend's selected default device;
 * explicit multi-device selection is not supported.
 */
class SIGHT_COMPUTE_CLASS_API resource_manager
{
public:

    /// Returns the process-wide manager.
    static SIGHT_COMPUTE_API resource_manager& get();

    /// Sets the limit for each execution domain. Throws for zero or while any reservation remains.
    SIGHT_COMPUTE_API void set_budget(std::size_t _bytes);

    /// Returns the per-domain byte limit.
    [[nodiscard]] SIGHT_COMPUTE_API std::size_t budget() const;

    /// Reserves device bytes, evicting idle LRU entries if needed. Destroying the token releases the reservation.
    /// Throws if the request exceeds the limit, safe capacity is unavailable, or writeback fails.
    SIGHT_COMPUTE_API std::shared_ptr<void> reserve(const std::string& _domain, std::size_t _bytes);

    /// Records a completed representation's storage and successful-use recency.
    /// Rebinding an existing representation preserves its original execution domain.
    SIGHT_COMPUTE_API void track(
        const core::memory::buffer_object::csptr& _storage,
        const std::shared_ptr<core::memory::buffer_representation>& _representation,
        const std::string& _domain
    );

    /// Counts a completed storage-backed upload.
    SIGHT_COMPUTE_API void record_upload();

    /// Counts a completed storage-backed download.
    SIGHT_COMPUTE_API void record_download();

    /// Returns a thread-safe snapshot of counters and current reservations.
    [[nodiscard]] SIGHT_COMPUTE_API resource_statistics statistics() const;

    /// Clears activity counters without changing current byte accounting.
    SIGHT_COMPUTE_API void reset_statistics();

    /// Writes back device-only contents and releases tracked representations before backend finalization.
    /// Call with operations quiescent and buffer scopes released. Throws on active resources or failed writeback;
    /// entries already drained are not restored.
    SIGHT_COMPUTE_API void drain();

private:

    resource_manager();
    struct state;
    std::shared_ptr<state> m_state;
};

} // namespace sight::compute
