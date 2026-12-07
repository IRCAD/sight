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

#include <compute/__/backend/detail/registry.hpp>
#include <compute/__/backend/runtime.hpp>
#include <compute/__/extension/kernel.hpp>
#include <compute/image/detail.hpp>
#include <compute/image/flip.hpp>
#include <compute/image/test/kernels/image.hpp>
#include <compute/image/threshold.hpp>

#include <data/mt/locked_ptr.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <cstdint>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>

namespace sight::compute::ut
{

namespace
{

struct registry_fixture
{
    registry_fixture()
    {
        auto& reg = detail::get_backend_registry();
        std::scoped_lock lock(reg.mutex);
        reg.kernels_parsed = true;
        reg.kokkos_runtime_owner.reset();
        reg.active_kokkos_runtime_users     = 0;
        reg.kokkos_runtime_accepting_users  = false;
        reg.kokkos_runtime_shutdown_started = false;
    }
};

class scoped_test_kernel
{
public:

    scoped_test_kernel(backend_t _backend, std::string_view _operation, std::shared_ptr<operation_provider> _provider) :
        m_backend(_backend),
        m_operation(_operation),
        m_implementation(std::string(_operation) + "." + std::string(to_string(_backend)))
    {
        auto& reg = detail::get_backend_registry();
        {
            std::scoped_lock lock(reg.mutex);
            reg.kernels.push_back(
                {.operation = std::string(_operation), .implementation = m_implementation, .backend = _backend,
                 .runtime   = std::nullopt, .module = nullptr
                });
        }

        extension::kernel::add_factory(m_implementation, [provider = std::move(_provider)]{return provider;});
        register_backend_runtime(_backend);
    }

    ~scoped_test_kernel()
    {
        unregister_backend_runtime(m_backend);
        auto& reg = detail::get_backend_registry();
        decltype(reg.kernel_factories)::node_type removed;
        {
            std::scoped_lock lock(reg.mutex);
            std::erase_if(
                reg.kernels,
                [&](const auto& _entry)
                    {
                        return _entry.backend == m_backend && _entry.operation == m_operation;
                    });
            removed = reg.kernel_factories.extract(m_implementation);
        }
    }

private:

    backend_t m_backend;
    std::string m_operation;
    std::string m_implementation;
};

class threshold_stub final : public image::threshold_provider
{
public:

    unsigned calls {0};
    bool supported {true};
    bool fail {false};
    const data::image* input {nullptr};
    std::int64_t lower {0};
    std::int64_t upper {0};
    bool binary {false};

    //------------------------------------------------------------------------------

    [[nodiscard]] bool supports_type(core::type _type) const override
    {
        return supported && threshold_provider::supports_type(_type);
    }

    //------------------------------------------------------------------------------

    void threshold(
        const data::image& _input,
        data::image& _output,
        std::int64_t _lower,
        std::int64_t _upper,
        bool _binary
    ) override
    {
        _output.resize(_input.size(), _input.type(), _input.pixel_format());
        if(_input.num_elements() == 0)
        {
            return;
        }

        ++calls;
        input  = &_input;
        lower  = _lower;
        upper  = _upper;
        binary = _binary;
        if(fail)
        {
            throw std::runtime_error("provider failure");
        }
    }
};

class flip_stub final : public image::flip_provider
{
public:

    unsigned calls {0};
    bool supported {true};
    const data::image* input {nullptr};
    std::array<bool, 3> axes {};

    //------------------------------------------------------------------------------

    [[nodiscard]] bool supports_type(core::type _type) const override
    {
        return supported && flip_provider::supports_type(_type);
    }

    //------------------------------------------------------------------------------

    void flip(
        const data::image& _input,
        data::image& _output,
        const std::array<bool, 3>& _axes
    ) override
    {
        _output.resize(_input.size(), _input.type(), _input.pixel_format());
        if(_input.num_elements() == 0)
        {
            return;
        }

        ++calls;
        input = &_input;
        axes  = _axes;
    }
};

} // namespace

} // namespace sight::compute::ut

namespace core  = sight::core;
namespace data  = sight::data;
namespace image = sight::compute::image;
namespace ut    = sight::compute::ut;

using sight::compute::backend_t;

TEST_SUITE("sight::compute::image::staged_output")
{
    TEST_CASE("publishes_operation_defined_layout")
    {
        struct layout_provider
        {
            //------------------------------------------------------------------------------

            void compute(const data::image& /*_input*/, data::image& _result, std::uint16_t _first)
            {
                _result.resize({2, 1, 1}, core::type::UINT16, data::image::pixel_format_t::rgb);
                auto access  = _result.write_access();
                auto* pixels = static_cast<std::uint16_t*>(access.writable_data());
                const std::array<std::uint16_t, 6> values {_first, 200, 300, 400, 500, 600};
                std::copy(values.begin(), values.end(), pixels);
            }
        };
        layout_provider provider;
        auto input  = make_compute_test_image(std::vector<std::uint8_t> {1, 2, 3, 4}, {4, 1, 1});
        auto output = make_compute_test_image(std::vector<std::uint8_t> {9}, {1, 1, 1});
        image::detail::execute(
            *input,
            *output,
            provider,
            &layout_provider::compute,
            std::uint16_t {100
            });

        CHECK_EQ(output->size(), (data::image::size_t {2, 1, 1}));
        CHECK_EQ(output->type(), core::type::UINT16);
        CHECK_EQ(output->pixel_format(), data::image::pixel_format_t::rgb);
        CHECK_EQ(
            compute_test_pixels<std::uint16_t>(*output),
            (std::vector<std::uint16_t> {100, 200, 300, 400, 500, 600})
        );
        CHECK_EQ(compute_test_pixels<std::uint8_t>(*input), (std::vector<std::uint8_t> {1, 2, 3, 4}));
    }

    TEST_CASE("failed_or_invalid_result_preserves_output")
    {
        struct failing_provider
        {
            //------------------------------------------------------------------------------

            void fail(const data::image& /*_input*/, data::image& _result)
            {
                _result.resize({3, 1, 1}, core::type::UINT16, data::image::pixel_format_t::rgb);
                throw std::runtime_error("computation failed after allocation");
            }

            //------------------------------------------------------------------------------

            void invalid(const data::image& /*_input*/, data::image& _result, data::image::csptr _source)
            {
                _result.copy_information(_source);
            }
        };
        failing_provider provider;
        auto input  = make_compute_test_image(std::vector<std::uint8_t> {1, 2}, {2, 1, 1});
        auto output = make_compute_test_image(std::vector<std::uint8_t> {9}, {1, 1, 1});
        CHECK_THROWS_AS(
            image::detail::execute(
                *input,
                *output,
                provider,
                &failing_provider::fail
            ),
            std::runtime_error
        );
        CHECK_THROWS(
            image::detail::execute(
                *input,
                *output,
                provider,
                &failing_provider::invalid,
                input
            )
        );
        CHECK_EQ(output->size(), (data::image::size_t {1, 1, 1}));
        CHECK_EQ(output->type(), core::type::UINT8);
        CHECK_EQ(compute_test_pixels<std::uint8_t>(*output), (std::vector<std::uint8_t> {9}));
    }

    TEST_CASE("provider_controls_empty_results_and_shared_storage_cannot_change_layout")
    {
        struct result_provider
        {
            //------------------------------------------------------------------------------

            void compute(const data::image& /*_input*/, data::image& _result, data::image::size_t _size)
            {
                _result.resize(_size, core::type::UINT8, data::image::pixel_format_t::gray_scale);
                if(_result.num_elements() != 0)
                {
                    auto access = _result.write_access();
                    std::fill_n(
                        static_cast<std::uint8_t*>(access.writable_data()),
                        _result.num_elements(),
                        std::uint8_t {42
                        });
                }
            }
        };
        result_provider provider;
        auto input  = std::make_shared<data::image>();
        auto output = make_compute_test_image(std::vector<std::uint8_t> {9}, {1, 1, 1});
        image::detail::execute(
            *input,
            *output,
            provider,
            &result_provider::compute,
            data::image::size_t {1, 1, 1
            });
        CHECK_EQ(compute_test_pixels<std::uint8_t>(*output), (std::vector<std::uint8_t> {42}));

        auto alias = std::make_shared<data::image>();
        alias->shallow_copy(output);
        CHECK_THROWS(
            image::detail::execute(
                *output,
                *alias,
                provider,
                &result_provider::compute,
                data::image::size_t {2, 1, 1
                })
        );
        CHECK_EQ(compute_test_pixels<std::uint8_t>(*output), (std::vector<std::uint8_t> {42}));

        image::detail::execute(
            *input,
            *output,
            provider,
            &result_provider::compute,
            data::image::size_t {
        });
        CHECK_EQ(output->num_elements(), 0);
        CHECK_EQ(output->allocated_size_in_bytes(), 0);
        CHECK_EQ(output->type(), core::type::UINT8);
    }
}

TEST_SUITE("sight::compute::image::threshold")
{
    TEST_CASE_FIXTURE(sight::compute::ut::registry_fixture, "validates_and_dispatches_images")
    {
        constexpr auto backend = backend_t::hip;
        auto stub              = std::make_shared<ut::threshold_stub>();
        const ut::scoped_test_kernel registration(backend, image::threshold_provider::classname(), stub);
        auto input  = make_compute_test_image(std::vector<std::uint16_t> {1, 2, 10, 28, 29}, {5, 1, 1});
        auto output = make_compute_test_image(std::vector<std::uint16_t> {42}, {1, 1, 1});
        const data::mt::locked_ptr<const data::image> source {std::shared_ptr<const data::image>(input)};
        const data::mt::locked_ptr<data::image> target(output);

        CHECK_THROWS(image::threshold(*source, *target, 5, 2, true, backend));
        CHECK_THROWS(image::threshold(*source, *target, -1, 2, true, backend));
        CHECK_THROWS(image::threshold(*source, *target, 0, 65536, true, backend));
        CHECK_EQ(stub->calls, 0);
        CHECK_EQ(compute_test_pixels<std::uint16_t>(*output), (std::vector<std::uint16_t> {42}));

        stub->fail = true;
        CHECK_THROWS(image::threshold(*source, *target, 2, 28, false, backend));
        CHECK_EQ(output->size(), (data::image::size_t {1, 1, 1}));
        CHECK_EQ(compute_test_pixels<std::uint16_t>(*output), (std::vector<std::uint16_t> {42}));
        stub->fail = false;
        image::threshold(*source, *target, 2, 28, false, backend);
        CHECK_EQ(stub->calls, 2);
        CHECK_EQ(stub->input, input.get());
        CHECK_EQ(stub->lower, 2);
        CHECK_EQ(stub->upper, 28);
        CHECK_FALSE(stub->binary);
        CHECK_EQ(output->size(), input->size());
        CHECK_EQ(output->type(), input->type());

        stub->supported = false;
        CHECK_THROWS_AS(image::threshold(*source, *target, 0, 1, false, backend), std::invalid_argument);
        CHECK_EQ(stub->calls, 2);
    }

    TEST_CASE_FIXTURE(sight::compute::ut::registry_fixture, "rejects_stopped_backend")
    {
        constexpr auto backend = backend_t::hip;
        auto stub              = std::make_shared<ut::threshold_stub>();
        const ut::scoped_test_kernel registration(backend, image::threshold_provider::classname(), stub);
        auto input = make_compute_test_image(std::vector<std::uint8_t> {1}, {1, 1, 1});
        const data::mt::locked_ptr<data::image> lock(input);
        unregister_backend_runtime(backend);
        CHECK_THROWS_AS(image::threshold(*lock, 0, 1, false, backend), std::logic_error);
        CHECK_EQ(stub->calls, 0);
    }
}

TEST_SUITE("sight::compute::image::flip")
{
    TEST_CASE_FIXTURE(sight::compute::ut::registry_fixture, "dispatches_and_validates_images")
    {
        constexpr auto backend = backend_t::hip;
        auto stub              = std::make_shared<ut::flip_stub>();
        const ut::scoped_test_kernel registration(backend, image::flip_provider::classname(), stub);
        auto input = make_compute_test_image(
            std::vector<std::uint8_t>(12, 1),
            {2, 3, 0},
            data::image::pixel_format_t::rg
        );
        auto output = std::make_shared<data::image>();
        const data::mt::locked_ptr<const data::image> source {std::shared_ptr<const data::image>(input)};
        const data::mt::locked_ptr<data::image> target(output);
        const std::array<bool, 3> axes {true, false, false};

        image::flip(*source, *target, axes, backend);
        CHECK_EQ(stub->calls, 1);
        CHECK_EQ(stub->input, input.get());
        CHECK_EQ(stub->axes, axes);
        CHECK_EQ(output->size(), input->size());
        CHECK_EQ(output->num_components(), 2);

        stub->supported = false;
        CHECK_THROWS_AS(image::flip(*source, *target, axes, backend), std::invalid_argument);
        CHECK_EQ(stub->calls, 1);
    }

    TEST_CASE_FIXTURE(sight::compute::ut::registry_fixture, "empty_image_does_not_dispatch")
    {
        constexpr auto backend = backend_t::hip;
        auto stub              = std::make_shared<ut::flip_stub>();
        const ut::scoped_test_kernel registration(backend, image::flip_provider::classname(), stub);
        auto empty = std::make_shared<data::image>();
        const data::mt::locked_ptr<data::image> lock(empty);
        CHECK_NOTHROW(image::flip(*lock, {}, backend));
        CHECK_EQ(stub->calls, 0);
    }

    TEST_CASE_FIXTURE(sight::compute::ut::registry_fixture, "accepts_cleared_none")
    {
        constexpr auto backend = backend_t::hip;
        auto stub              = std::make_shared<ut::flip_stub>();
        const ut::scoped_test_kernel registration(backend, image::flip_provider::classname(), stub);
        auto empty = std::make_shared<data::image>();
        empty->resize({}, core::type::NONE, data::image::pixel_format_t::undefined);
        auto output = make_compute_test_image(std::vector<std::uint8_t> {7}, {1, 1, 1});
        const data::mt::locked_ptr<const data::image> source {std::shared_ptr<const data::image>(empty)};
        const data::mt::locked_ptr<data::image> target(output);
        CHECK_NOTHROW(image::flip(*source, *target, {}, backend));
        CHECK_EQ(output->type(), core::type::NONE);
        CHECK_EQ(output->allocated_size_in_bytes(), 0);
        CHECK_EQ(stub->calls, 0);
    }

    TEST_CASE_FIXTURE(sight::compute::ut::registry_fixture, "empty_multicomponent_image_has_no_storage")
    {
        constexpr auto backend = backend_t::hip;
        auto stub              = std::make_shared<ut::flip_stub>();
        const ut::scoped_test_kernel registration(backend, image::flip_provider::classname(), stub);
        auto input = std::make_shared<data::image>();
        input->resize({}, core::type::UINT8, data::image::pixel_format_t::rgba);
        auto output = make_compute_test_image(std::vector<std::uint8_t> {7}, {1, 1, 1});
        const data::mt::locked_ptr<const data::image> source {std::shared_ptr<const data::image>(input)};
        const data::mt::locked_ptr<data::image> target(output);
        CHECK_NOTHROW(image::flip(*source, *target, {}, backend));
        CHECK_EQ(output->pixel_format(), data::image::pixel_format_t::rgba);
        CHECK_EQ(output->allocated_size_in_bytes(), 0);
        CHECK_EQ(stub->calls, 0);
    }

    TEST_CASE_FIXTURE(sight::compute::ut::registry_fixture, "clearing_output_preserves_non_pixel_metadata")
    {
        constexpr auto backend = backend_t::hip;
        auto stub              = std::make_shared<ut::flip_stub>();
        const ut::scoped_test_kernel registration(backend, image::flip_provider::classname(), stub);
        auto input  = std::make_shared<data::image>();
        auto output = make_compute_test_image(std::vector<std::uint8_t> {7, 8}, {2, 1, 1});
        output->set_spacing({2., 3., 4.});
        const auto fields = output->get_fields();
        const data::mt::locked_ptr<const data::image> source {std::shared_ptr<const data::image>(input)};
        const data::mt::locked_ptr<data::image> target(output);

        image::flip(*source, *target, {}, backend);
        CHECK_EQ(output->size(), input->size());
        CHECK_EQ(output->pixel_format(), input->pixel_format());
        CHECK_EQ(output->allocated_size_in_bytes(), 0);
        CHECK_EQ(output->spacing(), (data::image::spacing_t {2., 3., 4.}));
        CHECK_EQ(output->get_fields(), fields);
        CHECK_EQ(stub->calls, 0);
    }

    TEST_CASE_FIXTURE(sight::compute::ut::registry_fixture, "rejects_invalid_descriptors")
    {
        constexpr auto backend = backend_t::hip;
        auto stub              = std::make_shared<ut::flip_stub>();
        const ut::scoped_test_kernel registration(backend, image::flip_provider::classname(), stub);
        auto invalid = make_compute_test_image(std::vector<std::uint8_t> {1, 2}, {2, 0, 3});
        const data::mt::locked_ptr<data::image> invalid_lock(invalid);
        CHECK_THROWS(image::flip(*invalid_lock, {}, backend));
        CHECK_EQ(stub->calls, 0);

        auto input  = make_compute_test_image(std::vector<std::uint8_t> {1, 2}, {2, 1, 1});
        auto output = make_compute_test_image(std::vector<std::uint8_t> {9}, {1, 1, 1});
        output->copy_information(input);
        const data::mt::locked_ptr<const data::image> source {std::shared_ptr<const data::image>(input)};
        const data::mt::locked_ptr<data::image> target(output);
        CHECK_THROWS(image::flip(*source, *target, {}, backend));
        CHECK_EQ(output->allocated_size_in_bytes(), 1);
        CHECK_EQ(*output->begin<std::uint8_t>(), 9);
    }

    TEST_CASE_FIXTURE(sight::compute::ut::registry_fixture, "failed_external_output_resize_preserves_descriptor")
    {
        constexpr auto backend = backend_t::hip;
        auto stub              = std::make_shared<ut::flip_stub>();
        const ut::scoped_test_kernel registration(backend, image::flip_provider::classname(), stub);
        auto input         = make_compute_test_image(std::vector<std::uint8_t> {1, 2}, {2, 1, 1});
        std::uint8_t pixel = 9;
        auto output        = std::make_shared<data::image>();
        output->set_buffer(&pixel, false, core::type::UINT8, {1, 1, 1}, data::image::pixel_format_t::gray_scale);
        const data::mt::locked_ptr<const data::image> source {std::shared_ptr<const data::image>(input)};
        const data::mt::locked_ptr<data::image> target(output);

        CHECK_THROWS(image::flip(*source, *target, {}, backend));
        CHECK_EQ(output->size(), (data::image::size_t {1, 1, 1}));
        CHECK_EQ(output->allocated_size_in_bytes(), 1);
        CHECK_EQ(pixel, 9);
    }
}
