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

#include <compute/__/resource_manager.hpp>

#include <Kokkos_Core.hpp>

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <functional>
#include <limits>
#include <utility>

namespace sight::compute::detail
{

/// Kernel access intent; output and inout use unpublished staging for storage-backed buffers.
enum class buffer_access : std::uint8_t
{
    /// Reads current contents, reusing a compatible device copy.
    input,
    /// Replaces all contents without uploading the previous value.
    output,
    /// Initializes staging from current contents before modifying it.
    inout
};

/// Typed device allocation shared across access roles, with a budget reservation released after the view.
template<class ExecSpace, class PixelT>
struct device_representation final : core::memory::buffer_representation
{
    using view_type = Kokkos::View<PixelT*, typename ExecSpace::memory_space>;
    std::shared_ptr<void> reservation;
    view_type view {};

    /// Reserves and allocates _size elements in the execution space's selected default device.
    device_representation(std::size_t _size, const char* _label) :
        reservation(resource_manager::get().reserve(ExecSpace::name(), _size * sizeof(PixelT))),
        view(_label, _size)
    {
    }

    //------------------------------------------------------------------------------

    /// Synchronously downloads the entire view; throws on a size mismatch or failed transfer.
    void download(void* _destination, std::size_t _bytes) const override
    {
        SIGHT_THROW_IF("Compute download size mismatch.", _bytes != view.extent(0) * sizeof(PixelT));
        if constexpr(std::is_same_v<typename ExecSpace::memory_space, Kokkos::HostSpace>)
        {
            // Published host views have already completed their kernels and can be read from any thread.
            if(_bytes != 0)
            {
                std::memcpy(_destination, view.data(), _bytes);
            }
        }
        else
        {
            Kokkos::View<PixelT*, Kokkos::HostSpace, Kokkos::MemoryTraits<Kokkos::Unmanaged> > host(
                static_cast<PixelT*>(_destination),
                view.extent(0)
            );
            Kokkos::deep_copy(host, view);
        }

        resource_manager::get().record_download();
    }
};

/**
 * @brief Borrows cached input contents or owns unpublished output staging for one kernel call.
 *
 * Buffers participate in budget accounting and lazy host materialization.
 * Keep runtime-use protection and the borrowed buffer guard alive through buffer
 * destruction; publication is explicit and never performed by the destructor.
 */
template<class ExecSpace, class PixelT, buffer_access Access>
class host_device_buffer
{
public:

    using memory_space   = ExecSpace::memory_space;
    using view_type      = Kokkos::View<PixelT*, memory_space>;
    using representation = device_representation<ExecSpace, PixelT>;

    /// Acquires contents according to Access; _access must guard _storage and its byte size must match _size.
    /// Inputs reuse compatible copies; outputs allocate staging; inout initializes staging by device or host copy.
    /// Throws on invalid size, insufficient budget, or transfer/allocation failure.
    host_device_buffer(
        core::memory::buffer_object::csptr _storage,
        core::memory::buffer_object::buffer_access_guard& _access,
        std::size_t _size,
        const char* _label
    ) :
        m_storage(std::move(_storage)),
        m_access(&_access)
    {
        SIGHT_THROW_IF(
            "Compute buffer size does not match its storage.",
            _size > std::numeric_limits<std::size_t>::max() / sizeof(PixelT)
            || _size * sizeof(PixelT) != _access.size()
        );
        std::shared_ptr<representation> current;
        if constexpr(Access != buffer_access::output)
        {
            current = std::dynamic_pointer_cast<representation>(_access.representation());
        }

        if constexpr(Access == buffer_access::input)
        {
            m_representation = current;
        }

        if(!m_representation)
        {
            m_representation = std::make_shared<representation>(_size, _label);
            m_device_data    = m_representation->view;
            if constexpr(Access != buffer_access::output)
            {
                if(current)
                {
                    Kokkos::deep_copy(m_device_data, current->view);
                }
                else
                {
                    copy_from_host(static_cast<const PixelT*>(_access.data()), _size);
                    resource_manager::get().record_upload();
                }
            }
        }
        else
        {
            m_device_data = m_representation->view;
        }
    }

    //------------------------------------------------------------------------------

    /// Caches input copies or publishes output contents and records successful use.
    /// Call only after kernel completion. Output and inout require a writable buffer guard.
    void publish()
    {
        if constexpr(Access != buffer_access::input)
        {
            m_access->publish(m_representation);
        }
        else
        {
            m_access->cache(m_representation);
        }

        resource_manager::get().track(m_storage, m_representation, ExecSpace::name());
    }

    //------------------------------------------------------------------------------

    /// Returns the borrowed device pointer for kernel launch; callers must respect Access.
    [[nodiscard]] PixelT* data() noexcept
    {
        return m_device_data.data();
    }

private:

    //------------------------------------------------------------------------------

    /// Synchronously initializes the device view from the borrowed host input.
    void copy_from_host(const PixelT* _host_data, std::size_t _size)
    {
        Kokkos::View<const PixelT*, Kokkos::HostSpace, Kokkos::MemoryTraits<Kokkos::Unmanaged> > host_view(
            _host_data,
            _size
        );
        Kokkos::deep_copy(m_device_data, host_view);
    }

    std::shared_ptr<representation> m_representation;
    view_type m_device_data {};
    core::memory::buffer_object::csptr m_storage;
    core::memory::buffer_object::buffer_access_guard* m_access {nullptr};
};

/// Launches with borrowed device pointers, then fences before publishing cached contents.
/// If launch or transfer fails, fences submitted work and rethrows without publishing storage-backed outputs.
template<class ExecSpace, class Function, class ... Buffers>
void with_host_device_buffers(const ExecSpace& _exec, Function&& _function, Buffers& ... _buffers)
{
    try
    {
        std::invoke(std::forward<Function>(_function), _exec, _buffers.data() ...);
        _exec.fence();
    }
    catch(...)
    {
        // A launcher can fail after submitting work that still borrows these buffers.
        _exec.fence();
        throw;
    }
    (_buffers.publish(), ...);
}

} // namespace sight::compute::detail
