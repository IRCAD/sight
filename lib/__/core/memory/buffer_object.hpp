/************************************************************************
 *
 * Copyright (C) 2009-2026 IRCAD France
 * Copyright (C) 2012-2019 IHU Strasbourg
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

#include <sight/core/config.hpp>

#include "core/memory/buffer_allocation_policy.hpp"
#include "core/memory/buffer_manager.hpp"
#include "core/memory/stream/in/factory.hpp"

#include <atomic>
#include <cstdint>
#include <filesystem>
#include <mutex>
#include <shared_mutex>
#include <type_traits>

namespace sight::core::memory
{

/// Backend-neutral owner of completed device contents; storage uses it to materialize host bytes.
class SIGHT_CORE_CLASS_API buffer_representation
{
public:

    virtual ~buffer_representation() = default;

    /// Synchronously copies exactly _bytes into caller-provided host memory; transfer failures propagate.
    /// The destination may be partially written on failure; storage remains stale until a download succeeds.
    virtual void download(void* _destination, std::size_t _bytes) const = 0;
};

/**
 * @brief   Define Base class for Sight buffers
 *
 * Keep a pointer to a buffer and it's allocation policy (new malloc) without
 * any cleverness about allocating/destroying the buffer. Users of this class
 * needs to take care about allocation and destruction by themselves.
 *
 * buffer_object class has a BufferManager and Locks mechanism, Allowing to
 * trigger special treatments on various events on buffer_objects (allocation,
 * reallocation, destruction, swapping, locking, unlocking) and allowing to
 * give some guarantees.
 *
 * Users of buffer have to keep a lock on a buffer_object when dealing with the
 * buffers content. Keeping a lock on a buffer_object guarantees that the buffer
 * will not be changed or modified by the BufferManager mechanism. A lock *DO
 * NOT ENSURE* that an other user of this buffer object are not
 * changing/modifying the buffer.
 */
class SIGHT_CORE_CLASS_API buffer_object : public sight::core::base_object
{
public:

    using counter_type      = std::shared_ptr<void>;
    using weak_counter_type = std::weak_ptr<void>;

    using size_t = std::size_t;

    SIGHT_DECLARE_CLASS(buffer_object, core::base_object);
    SIGHT_ALLOW_SHARED_FROM_THIS();

    /// return the sub class classname : an alias of this->get_classname
    std::string class_name() const
    {
        return this->get_classname();
    }

    //------------------------------------------------------------------------------

    /// Returns current mutable host bytes, conservatively invalidating the cached device representation.
    /// Keep dump protection for the pointer lifetime; do not retain the pointer across compute writes.
    virtual core::memory::buffer_manager::buffer_t buffer() const
    {
        return host_data(true);
    }

    /// Materializes current host bytes and invalidates device contents when _writable is true.
    /// Does not retain buffer exclusion after returning; callers own pointer lifetime and synchronization.
    /// Throws on failed materialization or mutable access within a read-only buffer scope.
    SIGHT_CORE_API void* host_data(bool _writable) const;

    /**
     * @brief base class for buffer_object Lock
     *
     * This class purpose is to provide a way to count buffer uses, to prevent
     * BufferManager changes on buffer if nb uses > 0
     *
     * The count is shared with the associated buffer_object. Be aware that this
     * mechanism is actually not thread-safe.
     *
     */
    template<typename T>
    class lock_base
    {
    public:

        using buffer_t = std::conditional_t<std::is_const_v<T>, const void*, void*>;

        //NOLINTBEGIN(google-explicit-constructor,hicpp-explicit-conversions)
        lock_base() = default;

        // NOLINTNEXTLINE(modernize-use-equals-default,hicpp-use-equals-default)
        ~lock_base()
        {
            // Resetting the counter in the destructor **BEFORE** resetting buffer_object shared pointer is required !
            // Otherwise, the lock count assert in the destruction of the buffer, in
            // BufferManager::::unregisterBufferImpl() will be triggered.
            m_count.reset();
        }

        /**
         * @brief Build a lock on object 'bo'
         *
         * Increments buffer_object's lock counts.
         *
         * @param _bo buffer_object to lock
         */
        lock_base(const sight::sptr<T>& _bo) :
            m_buffer_object(_bo)
        {
            SIGHT_ASSERT("Can't lock NULL object", _bo);

            core::mt::scoped_lock lock(_bo->m_lock_dump_mutex);

            m_count = _bo->m_count.lock();
            if(!m_count)
            {
                m_count      = _bo->m_buffer_manager->lock_buffer(&(_bo->m_buffer)).get();
                _bo->m_count = m_count;
            }
        }

        //NOLINTEND(google-explicit-constructor,hicpp-explicit-conversions)

        /**
         * @brief Returns current host bytes; mutable locks conservatively invalidate the device representation.
         *
         * Materialization may throw. The lock protects allocation lifetime, not concurrent buffer access.
         */
        [[nodiscard]] lock_base<T>::buffer_t buffer() const
        {
            return m_buffer_object->host_data(!std::is_const_v<T>);
        }

        /**
         * @brief Release any count on any Buffer the lock may have.
         */
        void reset()
        {
            m_count.reset();
            m_buffer_object.reset();
        }

    private:

        buffer_object::counter_type m_count;
        // Using a shared_ptr allows to keep the buffer alive until the lock is destroyed,
        // otherwise we would raise the lock count assert in the destruction of the buffer,
        // in BufferManager::::unregisterBufferImpl()
        sight::sptr<T> m_buffer_object {};
    };

    /**
     * @name Locks
     * @brief Locks types
     * @{
     */
    using lock_t       = lock_base<buffer_object>;
    using const_lock_t = lock_base<const buffer_object>;
    /**  @} */

    /**
     * @brief Scoped access to buffer contents, distinct from an object or dump lock.
     *
     * A read access permits concurrent readers. A write access excludes all other buffer accesses and publishes a
     * new host content version when writable bytes are requested. Storage changes are excluded for either access.
     * Acquisition alone does not transfer or invalidate contents. Keep the guard alive for all borrowed pointers.
     * Guards must remain on their acquiring thread; nested access to the same storage on that thread throws.
     */
    class buffer_access_guard
    {
    public:

        buffer_access_guard(const buffer_access_guard&)            = delete;
        buffer_access_guard& operator=(const buffer_access_guard&) = delete;
        buffer_access_guard(buffer_access_guard&&)                 = delete;
        buffer_access_guard& operator=(buffer_access_guard&&)      = delete;
        /// Releases access and dump protection without transferring or publishing contents.
        SIGHT_CORE_API ~buffer_access_guard();

        /// Returns current read-only host bytes, downloading lazily if needed. Transfer failures propagate.
        [[nodiscard]] SIGHT_CORE_API const void* data() const;

        /// Returns current writable host bytes and invalidates the device representation.
        /// Throws for a read guard or failed materialization.
        [[nodiscard]] SIGHT_CORE_API void* writable_data() const;

        /// Returns the protected allocation's byte size without materializing contents.
        [[nodiscard]] SIGHT_CORE_API size_t size() const noexcept;

        /// Retains the cached device representation, if any, without requesting host bytes.
        [[nodiscard]] SIGHT_CORE_API std::shared_ptr<buffer_representation> representation() const;

        /// Associates a completed copy of current contents without advancing the version or downloading.
        /// The caller must ensure the representation matches this storage's current contents.
        SIGHT_CORE_API void cache(std::shared_ptr<buffer_representation> _representation) const;

        /// Publishes completed device contents, advances the version, and pins the stale host allocation against
        /// dumping.
        /// Requires a write guard and a non-null representation matching the allocation.
        SIGHT_CORE_API void publish(std::shared_ptr<buffer_representation> _representation);

    private:

        explicit buffer_access_guard(const buffer_object& _owner);
        explicit buffer_access_guard(buffer_object& _owner);

        sight::sptr<const buffer_object> m_owner;
        sight::sptr<buffer_object> m_mutable_owner;
        std::shared_lock<std::shared_mutex> m_read_access;
        std::unique_lock<std::shared_mutex> m_write_access;
        const_lock_t m_dump_lock;
        bool m_is_write {false};

        friend class buffer_object;
    };

    /**
     * @brief buffer_object constructor
     *
     * Register the buffer to an existing buffer manager.
     */
    SIGHT_CORE_API buffer_object(bool _auto_delete = false); //NOLINT(google-explicit-constructor,hicpp-explicit-conversions)

    /**
     * @brief buffer_object destructor
     *
     * unregister the buffer from the buffer manager.
     */
    SIGHT_CORE_API ~buffer_object() override;

    /**
     * @brief Buffer allocation
     *
     * Allocate a buffer using given policy.
     * The allocation may have been hooked by the buffer manager.
     *
     * @param _size number of bytes to allocate
     * @param _policy Buffer allocation policy, default is Malloc policy
     *
     */
    SIGHT_CORE_API virtual void allocate(
        size_t _size,
        const core::memory::buffer_allocation_policy::sptr& _policy =
        std::make_shared<core::memory::buffer_malloc_policy>()
    );

    /**
     * @brief Buffer reallocation
     *
     * Reallocate the buffer using the associated policy. A policy may not
     * handle reallocation.
     * Materializes current contents first, then invalidates the device copy on successful reallocation.
     * The reallocation may have been hooked by the buffer manager.
     *
     * @param _size New buffer size
     *
     */
    SIGHT_CORE_API virtual void reallocate(size_t _size);

    /**
     * @brief Buffer deallocation
     *
     * Destroy the buffer using the associated policy.
     * The destruction may have been hooked by the buffer manager.
     * Discards device contents without downloading and advances the allocation generation.
     *
     */
    SIGHT_CORE_API virtual void destroy();

    /**
     * @brief Buffer setter
     *
     * Set the buffer from an existing one.
     *
     * @param _buffer External Buffer
     * @param _size Buffer's size
     * @param _policy External buffer allocation policy, default is Malloc policy
     *
     */
    SIGHT_CORE_API virtual void set_buffer(
        core::memory::buffer_manager::buffer_t _buffer,
        size_t _size,
        const core::memory::buffer_allocation_policy::sptr& _policy =
        std::make_shared<core::memory::buffer_malloc_policy>(),
        bool _auto_delete = false
    );

    /**
     * @brief Return a lock on the buffer_object
     *
     * @return Lock on the buffer_object
     */
    SIGHT_CORE_API virtual lock_t lock();

    /**
     * @brief Return a const lock on the buffer_object
     *
     * @return ConstLock on the buffer_object
     */
    SIGHT_CORE_API virtual const_lock_t lock() const;

    /// Acquires shared buffer access without materializing contents; aliases share the same exclusion.
    [[nodiscard]] SIGHT_CORE_API buffer_access_guard read_access() const;

    /// Acquires exclusive buffer access without transferring or invalidating contents.
    [[nodiscard]] SIGHT_CORE_API buffer_access_guard write_access();

    /// Tries to release a representation, first materializing device-only contents.
    /// Returns false if buffer access is busy, true if released or already detached. Writeback failures propagate.
    SIGHT_CORE_API bool evict_representation(const std::shared_ptr<buffer_representation>& _representation) const;

    /// Controls allocation deletion on final storage destruction, allowing guards to outlive an owning array.
    void set_auto_delete(bool _value) noexcept
    {
        m_auto_delete = _value;
    }

    /// Returns the content version shared by all storage aliases; object modification timestamps are independent.
    [[nodiscard]] std::uint64_t content_version() const noexcept
    {
        return m_content_version.load(std::memory_order_acquire);
    }

    /// Returns the host version; a mismatch with content_version() requires materialization before reading bytes.
    [[nodiscard]] std::uint64_t host_version() const noexcept
    {
        return m_host_version.load(std::memory_order_acquire);
    }

    /// Returns the allocation generation, changed by allocation replacement and storage swaps.
    [[nodiscard]] std::uint64_t allocation_generation() const noexcept
    {
        return m_allocation_generation.load(std::memory_order_acquire);
    }

    /**
     * @brief Returns the buffer's size
     */
    size_t size() const
    {
        return m_size;
    }

    /**
     * @brief Returns true if the buffer is empty
     */
    bool is_empty() const
    {
        return m_size == 0;
    }

    /**
     * @brief Returns the number of locks on the buffer_object
     */
    std::int64_t lock_count() const
    {
        core::mt::scoped_lock lock(m_lock_dump_mutex);
        return m_count.use_count();
    }

    /**
     * @brief Returns true if the buffer has any lock
     */
    bool is_locked() const
    {
        return lock_count() != 0;
    }

    /**
     * @brief Returns pointer on buffer_object's buffer
     */
    core::memory::buffer_manager::const_buffer_ptr_t get_buffer_pointer() const
    {
        return &m_buffer;
    }

    //------------------------------------------------------------------------------

    core::mt::read_write_mutex& get_mutex()
    {
        return m_mutex;
    }

    /// Materializes and exchanges allocations, invalidating device copies and advancing both generations.
    /// Throws on self-swap, same-thread active buffer access, or failed materialization.
    SIGHT_CORE_API void swap(const buffer_object::sptr& _source);

    SIGHT_CORE_API buffer_manager::stream_info get_stream_info() const;

    /**
     * @brief Set a stream factory for the buffer manager
     * The factory will be used to load data on demand by the buffer manager.
     *
     * @param _factory core::memory::stream::in::IFactory stream factory
     * @param _size size of data provided by the stream
     * @param _source_file Filesystem path of the source file, if applicable
     * @param _format file format (RAW,RAWZ,OTHER), if sourceFile is provided
     * @param _policy Buffer allocation policy
     */
    SIGHT_CORE_API void set_istream_factory(
        const sight::sptr<core::memory::stream::in::factory>& _factory,
        size_t _size,
        const std::filesystem::path& _source_file                   = "",
        core::memory::file_format_type _format                      = core::memory::other,
        const core::memory::buffer_allocation_policy::sptr& _policy = std::make_shared<core::memory::
                                                                                       buffer_malloc_policy>()
    );

    /// Compares current host contents, materializing if needed; transfer failures propagate.
    /// @{
    SIGHT_CORE_API bool operator==(const buffer_object& _other) const;
    SIGHT_CORE_API bool operator!=(const buffer_object& _other) const;

    /// @}

private:

    core::memory::buffer_manager::buffer_t m_buffer {nullptr};

    size_t m_size {0};

    /// Excludes storage changes and writers while explicit buffer scopes are active.
    mutable std::shared_mutex m_buffer_access_mutex;
    /// Latest logical content generation, regardless of whether host or device holds the current bytes.
    mutable std::atomic<std::uint64_t> m_content_version {0};
    /// Generation materialized on the host; a mismatch with m_content_version requires a device download.
    mutable std::atomic<std::uint64_t> m_host_version {0};
    std::atomic<std::uint64_t> m_allocation_generation {0};
    /// Serializes representation changes and lazy materialization under buffer access protection.
    mutable std::mutex m_representation_mutex;
    /// Single retained device copy; host writes and allocation changes invalidate it.
    mutable std::shared_ptr<buffer_representation> m_representation;
    /// Prevents dumping stale host bytes while the device holds the only current contents.
    mutable counter_type m_device_pin;

    /// Downloads into host storage; only success updates its version and releases the device pin.
    /// Failure leaves host bytes stale and retains the device representation for retry. Buffer access must be held.
    void materialize() const;

    /// Advances the host content version and discards device state; pixel write access must be held.
    void host_modified() const;

    mutable weak_counter_type m_count;
    mutable core::mt::mutex m_lock_dump_mutex;
    core::mt::read_write_mutex m_mutex;

    core::memory::buffer_manager::sptr m_buffer_manager;

    core::memory::buffer_allocation_policy::sptr m_alloc_policy;

    bool m_auto_delete {false};
};

} // namespace sight::core::memory
