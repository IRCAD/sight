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

#include <compute/__/host_device_buffer.hxx>
#include <compute/image/flip.hpp>

#include <core/tools/dispatcher.hpp>

// Kokkos is intentionally included here so the kernel can be instantiated by each optional backend module.
#include <Kokkos_Core.hpp>

#include <boost/mpl/remove.hpp>

#include <array>
#include <cstddef>

namespace sight::compute::detail::parallel
{

//------------------------------------------------------------------------------

template<class ExecSpace, class PixelT>
void run_flip(
    ExecSpace _exec,
    const PixelT* _in,
    PixelT* _out,
    std::size_t _num_elements,
    std::size_t _size_x,
    std::size_t _size_y,
    std::size_t _size_z,
    std::size_t _num_components,
    bool _flip_x,
    bool _flip_y,
    bool _flip_z
)
{
    using memory_space = ExecSpace::memory_space;
    using in_view_t    = Kokkos::View<const PixelT*, memory_space, Kokkos::MemoryTraits<Kokkos::Unmanaged> >;
    using out_view_t   = Kokkos::View<PixelT*, memory_space, Kokkos::MemoryTraits<Kokkos::Unmanaged> >;

    in_view_t in_view(_in, _num_elements);
    out_view_t out_view(_out, _num_elements);

    const std::size_t size_y = _size_y == 0 ? 1 : _size_y;
    const std::size_t size_z = _size_z == 0 ? 1 : _size_z;

    Kokkos::parallel_for(
        "sight_compute_flip",
        Kokkos::RangePolicy<ExecSpace>(_exec, 0, _num_elements),
        KOKKOS_LAMBDA(const std::size_t _i)
        {
            // Recover voxel coordinates from the scalar index while preserving its interleaved component.
            const std::size_t component    = _i % _num_components;
            const std::size_t voxel        = _i / _num_components;
            const std::size_t x            = voxel % _size_x;
            const std::size_t y            = (voxel / _size_x) % size_y;
            const std::size_t z            = voxel / (_size_x * size_y);
            const std::size_t source_x     = _flip_x ? _size_x - x - 1 : x;
            const std::size_t source_y     = _flip_y ? size_y - y - 1 : y;
            const std::size_t source_z     = _flip_z ? size_z - z - 1 : z;
            const std::size_t source_index = ((source_z * size_y + source_y) * _size_x + source_x)
                                             * _num_components + component;
            out_view(_i) = in_view(source_index);
        });
}

//------------------------------------------------------------------------------

template<class ExecSpace>
struct flip_functor
{
    //------------------------------------------------------------------------------

    template<class PixelT>
    void operator()(
        const sight::data::image& _in,
        sight::data::image& _out,
        const std::array<bool, 3>& _flip_axes
    ) const
    {
        const auto& image  = _in;
        const auto count   = image.num_elements();
        const auto& size   = image.size();
        auto input_access  = image.read_access();
        auto output_access = _out.write_access();
        host_device_buffer<ExecSpace, PixelT, buffer_access::input> d_in(
            image.get_buffer_object(),
            input_access,
            count,
            "sight_compute_flip_in"
        );
        host_device_buffer<ExecSpace, PixelT, buffer_access::output> d_out(
            _out.get_buffer_object(),
            output_access,
            count,
            "sight_compute_flip_out"
        );

        with_host_device_buffers(
            ExecSpace {},
            [&](const ExecSpace& _exec, PixelT* _device_in, PixelT* _device_out)
            {
                run_flip(
                    _exec,
                    _device_in,
                    _device_out,
                    count,
                    size[0],
                    size[1],
                    size[2],
                    image.num_components(),
                    _flip_axes[0],
                    _flip_axes[1],
                    _flip_axes[2]
                );
            },
            d_in,
            d_out
        );
    }
};

//------------------------------------------------------------------------------

template<class ExecSpace, bool SupportsFloat64 = false>
class flip_kernel final : public sight::compute::image::flip_provider
{
public:

    //------------------------------------------------------------------------------

    [[nodiscard]] bool supports_type(sight::core::type _type) const override
    {
        return sight::compute::image::flip_provider::supports_type(_type)
               && (SupportsFloat64 || _type != sight::core::type::FLOAT64);
    }

    //------------------------------------------------------------------------------

    void flip(
        const sight::data::image& _in,
        sight::data::image& _out,
        const std::array<bool, 3>& _flip_axes
    ) override
    {
        _out.resize(_in.size(), _in.type(), _in.pixel_format());
        if(_in.num_elements() == 0)
        {
            return;
        }

        using dispatched_types = std::conditional_t<
            SupportsFloat64,
            sight::core::tools::supported_dispatcher_types,
            boost::mpl::remove<sight::core::tools::supported_dispatcher_types, double>::type
        >;
        sight::core::tools::dispatcher<dispatched_types, flip_functor<ExecSpace> >::invoke(
            _in.type(),
            _in,
            _out,
            _flip_axes
        );
    }
};

} // namespace sight::compute::detail::parallel
