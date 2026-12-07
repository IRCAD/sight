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
#include <compute/image/threshold.hpp>

#include <core/tools/dispatcher.hpp>

// WARNING: this header pulls in Kokkos, so it must only ever be included from a GPU backend module's own
// translation unit (module::compute::cuda, module::compute::sycl, module::compute::hip) — never from
// lib/compute itself, which has to stay buildable without any Kokkos install at all.

#include <Kokkos_Core.hpp>

#include <cstddef>
#include <cstdint>
#include <limits>

namespace sight::compute::detail::parallel
{

/**
 * @brief Kernel shared by every GPU backend: written once, instantiated once per backend against that
 * backend's own Kokkos execution space (Kokkos::Cuda, Kokkos::SYCL, or Kokkos::HIP).
 *
 * @a _in and @a _out must already be in memory @a ExecSpace can access directly — device memory for
 * Kokkos::Cuda and Kokkos::HIP. The buffer adapter manages transfers and cached representations.
 */
template<class ExecSpace, class PixelT>
void run_threshold_range(
    ExecSpace _exec,
    const PixelT* _in,
    PixelT* _out,
    std::size_t _num_elements,
    PixelT _lower_threshold,
    PixelT _upper_threshold,
    bool _binary
)
{
    using mem_space  = ExecSpace::memory_space;
    using in_view_t  = Kokkos::View<const PixelT*, mem_space, Kokkos::MemoryTraits<Kokkos::Unmanaged> >;
    using out_view_t = Kokkos::View<PixelT*, mem_space, Kokkos::MemoryTraits<Kokkos::Unmanaged> >;

    in_view_t in_view(_in, _num_elements);
    out_view_t out_view(_out, _num_elements);

    constexpr PixelT max_value   = std::numeric_limits<PixelT>::max();
    const PixelT lower_threshold = _lower_threshold;
    const PixelT upper_threshold = _upper_threshold;
    const bool binary            = _binary;

    Kokkos::parallel_for(
        "sight_compute_threshold_range",
        Kokkos::RangePolicy<ExecSpace>(_exec, 0, _num_elements),
        KOKKOS_LAMBDA(const std::size_t _i)
        {
            const PixelT value = in_view(_i);
            out_view(_i)       = value<lower_threshold || value> upper_threshold
                                 ? PixelT(0)
                                 : (binary ? max_value : value);
        });
}

//------------------------------------------------------------------------------

template<class ExecSpace>
struct threshold_range_functor
{
    //------------------------------------------------------------------------------

    template<class PixelT>
    void operator()(
        const sight::data::image& _in,
        sight::data::image& _out,
        std::int64_t _lower_threshold,
        std::int64_t _upper_threshold,
        bool _binary
    ) const
    {
        const auto& image  = _in;
        const auto count   = image.num_elements();
        auto input_access  = image.read_access();
        auto output_access = _out.write_access();
        host_device_buffer<ExecSpace, PixelT, buffer_access::input> d_in(
            image.get_buffer_object(),
            input_access,
            count,
            "sight_compute_threshold_range_in"
        );
        host_device_buffer<ExecSpace, PixelT, buffer_access::output> d_out(
            _out.get_buffer_object(),
            output_access,
            count,
            "sight_compute_threshold_range_out"
        );

        with_host_device_buffers(
            ExecSpace {},
            [&](const ExecSpace& _exec, PixelT* _device_in, PixelT* _device_out)
            {
                run_threshold_range(
                    _exec,
                    _device_in,
                    _device_out,
                    count,
                    static_cast<PixelT>(_lower_threshold),
                    static_cast<PixelT>(_upper_threshold),
                    _binary
                );
            },
            d_in,
            d_out
        );
    }
};

//------------------------------------------------------------------------------

template<class ExecSpace>
class threshold_kernel final : public sight::compute::image::threshold_provider
{
public:

    //------------------------------------------------------------------------------

    void threshold(
        const sight::data::image& _in,
        sight::data::image& _out,
        std::int64_t _lower_threshold,
        std::int64_t _upper_threshold,
        bool _binary
    ) override
    {
        _out.resize(_in.size(), _in.type(), _in.pixel_format());
        if(_in.num_elements() == 0)
        {
            return;
        }

        sight::core::tools::dispatcher<
            sight::core::tools::integer_types,
            threshold_range_functor<ExecSpace>
        >::invoke(
            _in.type(),
            _in,
            _out,
            _lower_threshold,
            _upper_threshold,
            _binary
        );
    }
};

} // namespace sight::compute::detail::parallel
