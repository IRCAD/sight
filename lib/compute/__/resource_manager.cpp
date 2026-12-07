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

#include "resource_manager.hpp"

#include <core/exceptionmacros.hpp>

#include <algorithm>
#include <map>
#include <mutex>
#include <vector>

namespace sight::compute
{

/// Registry and accounting shared with reservation tokens that may outlive the manager.
struct resource_manager::state
{
    /// Weak storage association with its execution domain and successful-use LRU sequence.
    struct entry
    {
        core::memory::buffer_object::cwptr storage;
        std::weak_ptr<core::memory::buffer_representation> representation;
        std::string domain;
        std::uint64_t used {};
    };

    std::mutex mutex;
    std::size_t budget {std::size_t {1024} *1024 * 1024};
    std::map<std::string, std::size_t> bytes;
    std::vector<entry> entries;
    std::uint64_t clock {};
    resource_statistics statistics;
};

resource_manager::resource_manager() :
    m_state(std::make_shared<state>())
{
}

//------------------------------------------------------------------------------

resource_manager& resource_manager::get()
{
    static resource_manager instance;
    return instance;
}

//------------------------------------------------------------------------------

void resource_manager::set_budget(std::size_t _bytes)
{
    std::scoped_lock lock(m_state->mutex);
    SIGHT_THROW_IF("Compute cache budget must be positive.", _bytes == 0);
    SIGHT_THROW_IF("Drain compute allocations before changing the cache budget.", m_state->statistics.bytes != 0);
    m_state->budget = _bytes;
}

//------------------------------------------------------------------------------

std::size_t resource_manager::budget() const
{
    std::scoped_lock lock(m_state->mutex);
    return m_state->budget;
}

//------------------------------------------------------------------------------

std::shared_ptr<void> resource_manager::reserve(const std::string& _domain, std::size_t _bytes)
{
    /// Releases accounted bytes when the last allocation owner drops its token.
    struct reservation
    {
        std::shared_ptr<state> owner;
        std::string domain;
        std::size_t bytes;

        reservation(std::shared_ptr<state> _owner, std::string _domain, std::size_t _bytes) :
            owner(std::move(_owner)),
            domain(std::move(_domain)),
            bytes(_bytes)
        {
        }

        ~reservation()
        {
            std::scoped_lock lock(owner->mutex);
            owner->bytes[domain]    -= bytes;
            owner->statistics.bytes -= bytes;
        }
    };

    std::vector<state::entry> candidates;
    {
        std::scoped_lock lock(m_state->mutex);
        SIGHT_THROW_IF("Compute allocation exceeds the cache budget.", _bytes > m_state->budget);
        std::erase_if(m_state->entries, [](const auto& _entry){return _entry.representation.expired();});
        candidates = m_state->entries;
    }
    std::ranges::sort(candidates, {}, &state::entry::used);
    auto candidate = candidates.begin();
    for( ;; )
    {
        {
            std::scoped_lock lock(m_state->mutex);
            if(m_state->bytes[_domain] <= m_state->budget - _bytes)
            {
                auto result = std::make_shared<reservation>(m_state, _domain, _bytes);
                m_state->bytes[_domain]   += _bytes;
                m_state->statistics.bytes += _bytes;
                ++m_state->statistics.allocations;
                return result;
            }
        }

        SIGHT_THROW_IF("Compute cache has insufficient inactive capacity.", candidate == candidates.end());
        const auto entry = *candidate++;
        if(entry.domain != _domain)
        {
            continue;
        }

        auto storage        = entry.storage.lock();
        auto representation = entry.representation.lock();
        if(storage && representation && representation.use_count() == 2
           && storage->evict_representation(representation))
        {
            representation.reset();
            std::scoped_lock lock(m_state->mutex);
            ++m_state->statistics.evictions;
        }
    }
}

//------------------------------------------------------------------------------

void resource_manager::track(
    const core::memory::buffer_object::csptr& _storage,
    const std::shared_ptr<core::memory::buffer_representation>& _representation,
    const std::string& _domain
)
{
    std::scoped_lock lock(m_state->mutex);
    for(auto& entry : m_state->entries)
    {
        if(!entry.representation.owner_before(_representation)
           && !_representation.owner_before(entry.representation))
        {
            entry.storage = _storage;
            entry.used    = ++m_state->clock;
            return;
        }
    }

    m_state->entries.push_back(
        {
            .storage        = _storage,
            .representation = _representation,
            .domain         = _domain,
            .used           = ++m_state->clock
        });
}

//------------------------------------------------------------------------------

void resource_manager::record_upload()
{
    std::scoped_lock lock(m_state->mutex);
    ++m_state->statistics.uploads;
}

//------------------------------------------------------------------------------

void resource_manager::record_download()
{
    std::scoped_lock lock(m_state->mutex);
    ++m_state->statistics.downloads;
}

//------------------------------------------------------------------------------

resource_statistics resource_manager::statistics() const
{
    std::scoped_lock lock(m_state->mutex);
    return m_state->statistics;
}

//------------------------------------------------------------------------------

void resource_manager::reset_statistics()
{
    std::scoped_lock lock(m_state->mutex);
    const auto bytes = m_state->statistics.bytes;
    m_state->statistics       = {};
    m_state->statistics.bytes = bytes;
}

//------------------------------------------------------------------------------

void resource_manager::drain()
{
    std::vector<state::entry> entries;
    {
        std::scoped_lock lock(m_state->mutex);
        entries = m_state->entries;
    }
    for(const auto& entry : entries)
    {
        auto representation = entry.representation.lock();
        if(!representation)
        {
            continue;
        }

        auto storage = entry.storage.lock();
        SIGHT_THROW_IF(
            "Cannot drain an active compute resource.",
            !storage || representation.use_count() != 2 || !storage->evict_representation(representation)
        );
    }

    std::scoped_lock lock(m_state->mutex);
    std::erase_if(m_state->entries, [](const auto& _entry){return _entry.representation.expired();});
    SIGHT_THROW_IF("Compute allocations remain active during shutdown.", m_state->statistics.bytes != 0);
}

} // namespace sight::compute
