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

#include <Kokkos_Core.hpp>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <utility>

namespace sight::compute::detail
{

enum class buffer_access : std::uint8_t
{
    input,
    output,
    inout
};

/// Owns a temporary Kokkos buffer for backend adapters and transfers host data according to its role.
template<class ExecSpace, class PixelT, buffer_access Access>
class host_device_buffer
{
public:

    using memory_space = ExecSpace::memory_space;
    using view_type    = Kokkos::View<PixelT*, memory_space>;

    host_device_buffer(const PixelT* _host_data, std::size_t _size, const char* _label)
    requires(Access == buffer_access::input) :
        m_host_input_data(_host_data),
        m_host_output_data(nullptr),
        m_device_data(_label, _size)
    {
        copy_from_host(_size);
    }

    //------------------------------------------------------------------------------

    host_device_buffer(PixelT* _host_data, std::size_t _size, const char* _label) :
        m_host_input_data(_host_data),
        m_host_output_data(_host_data),
        m_device_data(_label, _size)
    {
        if constexpr(Access == buffer_access::input || Access == buffer_access::inout)
        {
            copy_from_host(_size);
        }
    }

    //------------------------------------------------------------------------------

    [[nodiscard]] PixelT* data() noexcept
    {
        return m_device_data.data();
    }

    //------------------------------------------------------------------------------

    void copy_to_host(const ExecSpace& _exec) const
    {
        if constexpr(Access == buffer_access::output || Access == buffer_access::inout)
        {
            Kokkos::View<PixelT*, Kokkos::HostSpace, Kokkos::MemoryTraits<Kokkos::Unmanaged> > host_view(
                m_host_output_data,
                m_device_data.extent(0)
            );
            Kokkos::deep_copy(_exec, host_view, m_device_data);
        }
    }

private:

    //------------------------------------------------------------------------------

    void copy_from_host(std::size_t _size)
    {
        Kokkos::View<const PixelT*, Kokkos::HostSpace, Kokkos::MemoryTraits<Kokkos::Unmanaged> > host_view(
            m_host_input_data,
            _size
        );
        Kokkos::deep_copy(m_device_data, host_view);
    }

    const PixelT* m_host_input_data;
    PixelT* m_host_output_data;
    view_type m_device_data;
};

/// Invokes a kernel with each buffer's device pointer and copies outputs back before returning.
template<class ExecSpace, class Function, class ... Buffers>
void with_host_device_buffers(const ExecSpace& _exec, Function&& _function, Buffers& ... _buffers)
{
    std::invoke(std::forward<Function>(_function), _exec, _buffers.data() ...);
    (_buffers.copy_to_host(_exec), ...);
    _exec.fence();
}

} // namespace sight::compute::detail
