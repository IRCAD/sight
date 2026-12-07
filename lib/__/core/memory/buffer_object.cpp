/************************************************************************
 *
 * Copyright (C) 2009-2026 IRCAD France
 * Copyright (C) 2012-2021 IHU Strasbourg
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

#include "core/memory/buffer_object.hpp"

#include <algorithm>
#include <cstring>
#include <utility>
#include <vector>

namespace sight::core::memory
{

using buffer_access = std::pair<const buffer_object*, bool>;
// Tracks this thread's scoped buffers and write permissions to detect re-entry without relocking.
// Other threads synchronize through each buffer's mutex, not this registry.
static thread_local std::vector<buffer_access> active_buffer_accesses;

//------------------------------------------------------------------------------

static void check_not_already_accessing(const buffer_object* _buffer)
{
    SIGHT_THROW_IF(
        "Nested buffer access on the same storage is not supported.",
        std::ranges::find(active_buffer_accesses, _buffer, &buffer_access::first) != active_buffer_accesses.end()
    );
}

//------------------------------------------------------------------------------

static void register_buffer_access(const buffer_object* _buffer, bool _writable)
{
    active_buffer_accesses.emplace_back(_buffer, _writable);
}

//------------------------------------------------------------------------------

static void unregister_buffer_access(const buffer_object* _buffer) noexcept
{
    const auto it = std::ranges::find(active_buffer_accesses, _buffer, &buffer_access::first);
    if(it != active_buffer_accesses.end())
    {
        active_buffer_accesses.erase(it);
    }
}

buffer_object::buffer_access_guard::buffer_access_guard(const buffer_object& _owner) :
    m_owner((check_not_already_accessing(&_owner), _owner.get_const_sptr())),
    m_read_access(_owner.m_buffer_access_mutex),
    m_dump_lock(m_owner->lock())
{
    register_buffer_access(&_owner, false);
}

buffer_object::buffer_access_guard::buffer_access_guard(buffer_object& _owner) :
    m_owner((check_not_already_accessing(&_owner), _owner.get_const_sptr())),
    m_mutable_owner(_owner.get_sptr()),
    m_write_access(_owner.m_buffer_access_mutex),
    m_dump_lock(m_owner->lock()),
    m_is_write(true)
{
    register_buffer_access(&_owner, true);
}

buffer_object::buffer_access_guard::~buffer_access_guard()
{
    unregister_buffer_access(m_owner.get());
}

//------------------------------------------------------------------------------

const void* buffer_object::buffer_access_guard::data() const
{
    m_owner->materialize();
    return m_owner->m_buffer;
}

//------------------------------------------------------------------------------

void* buffer_object::buffer_access_guard::writable_data() const
{
    SIGHT_THROW_IF("Writable pixel data requires a write access guard.", !m_is_write);
    m_owner->materialize();
    m_owner->host_modified();
    return m_mutable_owner->m_buffer;
}

//------------------------------------------------------------------------------

buffer_object::size_t buffer_object::buffer_access_guard::size() const noexcept
{
    return m_owner->m_size;
}

//------------------------------------------------------------------------------

std::shared_ptr<buffer_representation> buffer_object::buffer_access_guard::representation() const
{
    std::scoped_lock lock(m_owner->m_representation_mutex);
    return m_owner->m_representation;
}

//------------------------------------------------------------------------------

void buffer_object::buffer_access_guard::cache(std::shared_ptr<buffer_representation> _representation) const
{
    std::scoped_lock lock(m_owner->m_representation_mutex);
    m_owner->m_representation = std::move(_representation);
}

//------------------------------------------------------------------------------

void buffer_object::buffer_access_guard::publish(std::shared_ptr<buffer_representation> _representation)
{
    SIGHT_THROW_IF(
        "Device publication requires writable access and a representation.",
        !m_is_write || !_representation
    );
    std::scoped_lock lock(m_owner->m_representation_mutex);
    m_mutable_owner->m_representation = std::move(_representation);
    m_mutable_owner->m_device_pin     = m_owner->m_count.lock();
    ++m_mutable_owner->m_content_version;
}

//------------------------------------------------------------------------------

void buffer_object::materialize() const
{
    std::scoped_lock lock(m_representation_mutex);
    if(m_host_version.load() != m_content_version.load())
    {
        SIGHT_THROW_IF("Current device representation is missing.", !m_representation);
        m_representation->download(m_buffer, m_size);
        m_host_version.store(m_content_version.load(), std::memory_order_release);
        m_device_pin.reset();
    }
}

//------------------------------------------------------------------------------

void buffer_object::host_modified() const
{
    std::scoped_lock lock(m_representation_mutex);
    m_representation.reset();
    m_device_pin.reset();
    m_host_version.store(++m_content_version, std::memory_order_release);
}

//------------------------------------------------------------------------------

void* buffer_object::host_data(bool _writable) const
{
    if(const auto active = std::ranges::find(active_buffer_accesses, this, &buffer_access::first);
       active != active_buffer_accesses.end())
    {
        // The current thread's guard already holds the buffer lock and dump pin; relocking would deadlock.
        SIGHT_THROW_IF(
            "Mutable host access requires a write access guard.",
            _writable && !active->second
        );
        materialize();
        if(_writable)
        {
            host_modified();
        }

        return m_buffer;
    }

    // Legacy pointer access without a scoped guard needs its own temporary lock and dump pin.
    check_not_already_accessing(this);
    std::unique_lock access(m_buffer_access_mutex);
    const auto pin = lock();
    materialize();
    if(_writable)
    {
        host_modified();
    }

    return m_buffer;
}

//------------------------------------------------------------------------------

bool buffer_object::evict_representation(const std::shared_ptr<buffer_representation>& _representation) const
{
    std::unique_lock access(m_buffer_access_mutex, std::try_to_lock);
    if(!access.owns_lock())
    {
        return false;
    }

    {
        std::scoped_lock lock(m_representation_mutex);
        if(m_representation != _representation)
        {
            return true;
        }
    }
    const auto pin = lock();
    materialize();
    std::scoped_lock lock(m_representation_mutex);
    m_representation.reset();
    return true;
}

//------------------------------------------------------------------------------

buffer_object::buffer_access_guard buffer_object::read_access() const
{
    return buffer_access_guard(*this);
}

//------------------------------------------------------------------------------

buffer_object::buffer_access_guard buffer_object::write_access()
{
    return buffer_access_guard(*this);
}

buffer_object::buffer_object(bool _auto_delete) :
    m_buffer_manager(core::memory::buffer_manager::get()),
    m_alloc_policy(std::make_shared<core::memory::buffer_no_alloc_policy>()),
    m_auto_delete(_auto_delete)
{
    m_buffer_manager->register_buffer(&m_buffer).get();
}

//------------------------------------------------------------------------------

buffer_object::~buffer_object()
{
    m_representation.reset();
    m_device_pin.reset();
    // If the buffer is not owned like in sight::data::array, we must destroy it by ourselves
    ///@todo remove this when sight::data::dicom_series will be removed
    if(m_auto_delete && m_size != 0)
    {
        m_buffer_manager->destroy_buffer(&m_buffer).get();
    }

    // In the past we asserted that m_count was expired, but it can not be ensured because the unlock is asynchronous
    // So we simply unregister the buffer and we will check the counter value on the buffer manager thread instead
    m_buffer_manager->unregister_buffer(&m_buffer).get();
}

//------------------------------------------------------------------------------

void buffer_object::allocate(size_t _size, const core::memory::buffer_allocation_policy::sptr& _policy)
{
    check_not_already_accessing(this);
    std::unique_lock access_lock(m_buffer_access_mutex);
    m_buffer_manager->allocate_buffer(&m_buffer, _size, _policy).get();
    m_alloc_policy = _policy;
    m_size         = _size;
    m_representation.reset();
    m_device_pin.reset();
    ++m_allocation_generation;
    const auto version = ++m_content_version;
    m_host_version.store(version, std::memory_order_release);
}

//------------------------------------------------------------------------------

void buffer_object::reallocate(size_t _size)
{
    check_not_already_accessing(this);
    std::unique_lock access_lock(m_buffer_access_mutex);
    materialize();
    m_buffer_manager->reallocate_buffer(&m_buffer, _size).get();
    m_size = _size;
    m_representation.reset();
    m_device_pin.reset();
    ++m_allocation_generation;
    const auto version = ++m_content_version;
    m_host_version.store(version, std::memory_order_release);
}

//------------------------------------------------------------------------------

void buffer_object::destroy()
{
    check_not_already_accessing(this);
    std::unique_lock access_lock(m_buffer_access_mutex);
    m_representation.reset();
    m_device_pin.reset();
    m_buffer_manager->destroy_buffer(&m_buffer).get();
    m_alloc_policy = std::make_shared<core::memory::buffer_no_alloc_policy>();
    m_size         = 0;
    ++m_allocation_generation;
    const auto version = ++m_content_version;
    m_host_version.store(version, std::memory_order_release);
}

//------------------------------------------------------------------------------

void buffer_object::set_buffer(
    core::memory::buffer_manager::buffer_t _buffer,
    size_t _size,
    const core::memory::buffer_allocation_policy::sptr& _policy,
    bool _auto_delete
)
{
    check_not_already_accessing(this);
    std::unique_lock access_lock(m_buffer_access_mutex);
    m_buffer_manager->set_buffer(&m_buffer, _buffer, _size, _policy).get();
    m_alloc_policy = _policy;
    m_size         = _size;
    m_auto_delete  = _auto_delete;
    m_representation.reset();
    m_device_pin.reset();
    ++m_allocation_generation;
    const auto version = ++m_content_version;
    m_host_version.store(version, std::memory_order_release);
}

//------------------------------------------------------------------------------

buffer_object::lock_t buffer_object::lock()
{
    return {this->get_sptr()};
}

//------------------------------------------------------------------------------

buffer_object::const_lock_t buffer_object::lock() const
{
    return {this->get_const_sptr()};
}

//------------------------------------------------------------------------------

void buffer_object::swap(const buffer_object::sptr& _source)
{
    SIGHT_THROW_IF("Cannot swap a buffer object with itself.", _source.get() == this);
    check_not_already_accessing(this);
    check_not_already_accessing(_source.get());
    std::scoped_lock access_lock(m_buffer_access_mutex, _source->m_buffer_access_mutex);
    materialize();
    _source->materialize();
    m_buffer_manager->swap_buffer(&m_buffer, &(_source->m_buffer)).get();

    std::swap(m_size, _source->m_size);
    m_buffer_manager.swap(_source->m_buffer_manager);
    m_alloc_policy.swap(_source->m_alloc_policy);
    m_representation.reset();
    _source->m_representation.reset();
    ++m_allocation_generation;
    ++_source->m_allocation_generation;
    const auto version        = ++m_content_version;
    const auto source_version = ++_source->m_content_version;
    m_host_version.store(version, std::memory_order_release);
    _source->m_host_version.store(source_version, std::memory_order_release);
}

//------------------------------------------------------------------------------

buffer_manager::stream_info buffer_object::get_stream_info() const
{
    return m_buffer_manager->get_stream_info(&m_buffer).get();
}

//------------------------------------------------------------------------------

void buffer_object::set_istream_factory(
    const sight::sptr<core::memory::stream::in::factory>& _factory,
    size_t _size,
    const std::filesystem::path& _source_file,
    core::memory::file_format_type _format,
    const core::memory::buffer_allocation_policy::sptr& _policy
)
{
    check_not_already_accessing(this);
    std::unique_lock access_lock(m_buffer_access_mutex);
    m_buffer_manager->set_istream_factory(&m_buffer, _factory, _size, _source_file, _format, _policy).get();
    m_size         = _size;
    m_alloc_policy = _policy;
    m_representation.reset();
    m_device_pin.reset();
    ++m_allocation_generation;
    const auto version = ++m_content_version;
    m_host_version.store(version, std::memory_order_release);
}

//------------------------------------------------------------------------------

bool buffer_object::operator==(const buffer_object& _other) const
{
    if(this == &_other)
    {
        return true;
    }

    if(m_size != _other.m_size)
    {
        return false;
    }

    const auto left  = read_access();
    const auto right = _other.read_access();
    return m_size == 0 || std::memcmp(left.data(), right.data(), m_size) == 0;
}

//------------------------------------------------------------------------------

bool buffer_object::operator!=(const buffer_object& _other) const
{
    return !(*this == _other);
}

} //namespace sight::core::memory
