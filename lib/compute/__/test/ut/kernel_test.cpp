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
#include <compute/__/macros.hpp>

#include <core/runtime/path.hpp>
#include <core/runtime/runtime.hpp>

#include <doctest/doctest.h>

namespace sight::compute::ut
{

// NOLINTNEXTLINE(misc-use-internal-linkage): These class names are referenced by the XML test plugin.
class xml_provider : public operation_provider
{
public:

    SIGHT_DECLARE_CLASS(xml_provider, operation_provider);

    virtual int compute(int _value) = 0;
};

// NOLINTNEXTLINE(misc-use-internal-linkage): This class name is referenced by the XML test plugin.
class incompatible_xml_provider : public operation_provider
{
public:

    SIGHT_DECLARE_CLASS(incompatible_xml_provider, operation_provider);
};

// NOLINTNEXTLINE(misc-use-internal-linkage): This class name is referenced by the XML test plugin.
class test_provider : public operation_provider
{
public:

    SIGHT_DECLARE_CLASS(test_provider, operation_provider);

    virtual int compute(int _value) = 0;
};

} // namespace sight::compute::ut

namespace sight::compute::ut
{

namespace
{

class xml_kernel final : public xml_provider
{
public:

    //------------------------------------------------------------------------------

    int compute(int _value) override
    {
        return _value + 1;
    }
};

namespace kernels
{

class test_kernel final : public test_provider
{
public:

    //------------------------------------------------------------------------------

    int compute(int _value) override
    {
        return _value + 1;
    }
};

} // namespace kernels

SIGHT_COMPUTE_REGISTER_KERNEL_FACTORY(
    sight::compute::ut::xml_kernel,
    []{return std::make_shared<sight::compute::ut::xml_kernel>();});
SIGHT_COMPUTE_REGISTER_KERNEL_FACTORY(
    sight::compute::ut::kernels::test_kernel,
    []{return std::make_shared<sight::compute::ut::kernels::test_kernel>();});
SIGHT_COMPUTE_REGISTER_KERNEL_FACTORY(
    sight::compute::ut::null_kernel,
    []{return std::shared_ptr<operation_provider>();});

class kernel_fixture
{
public:

    kernel_fixture()
    {
        auto& reg = detail::get_backend_registry();
        {
            std::scoped_lock lock(reg.mutex);
            m_previous_kernels = reg.kernels;
            m_previous_parsed  = reg.kernels_parsed;
            m_previous_runtime = reg.active_backends.contains(backend_t::cpu);
        }

        core::runtime::init();
        const auto compute_module = core::runtime::load_module("sight::module::compute");
        core::runtime::add_modules(core::runtime::get_resource_file_path("compute_ut"));
        m_module    = core::runtime::load_module("sight::compute::ut::kernels");
        m_duplicate = core::runtime::find_extension("compute.ut.duplicate");
        if(!compute_module || !m_module || !m_duplicate)
        {
            throw std::logic_error("Compute XML test module was not discovered");
        }

        m_duplicate->set_enable(false);
        extension::kernel::parse_plugin_infos();
        register_backend_runtime(backend_t::cpu);
    }

    ~kernel_fixture()
    {
        m_duplicate->set_enable(false);
        core::runtime::unload_module("sight::compute::ut::kernels");
        core::runtime::unload_module("sight::module::compute");
        core::runtime::unload_module("sight::module::compute::cpu");
        if(!m_previous_runtime)
        {
            unregister_backend_runtime(backend_t::cpu);
        }

        auto& reg = detail::get_backend_registry();
        std::scoped_lock lock(reg.mutex);
        reg.kernels        = std::move(m_previous_kernels);
        reg.kernels_parsed = m_previous_parsed;
    }

    //------------------------------------------------------------------------------

    [[nodiscard]] const std::shared_ptr<core::runtime::module>& module() const
    {
        return m_module;
    }

    //------------------------------------------------------------------------------

    void enable_duplicate()
    {
        m_duplicate->set_enable(true);
    }

private:

    std::shared_ptr<core::runtime::module> m_module;
    std::shared_ptr<core::runtime::extension> m_duplicate;
    std::vector<detail::kernel_info> m_previous_kernels;
    bool m_previous_parsed {false};
    bool m_previous_runtime {false};
};

TEST_SUITE("sight::compute::extension::kernel")
{
    TEST_CASE_FIXTURE(kernel_fixture, "dispatches_an_external_operation_from_xml")
    {
        const auto first  = extension::kernel::get_kernel<xml_provider>();
        const auto second = extension::kernel::get_kernel<xml_provider>(backend_t::cpu);
        CHECK_NE(first, second);
        CHECK_EQ(first->compute(41), 42);
        CHECK_EQ(default_backend_for_operation<xml_provider>(), backend_t::cpu);
    }

    TEST_CASE_FIXTURE(kernel_fixture, "dispatches_a_backend_implementation_from_xml")
    {
        extension::dispatch<test_provider>(
            backend_t::cpu,
            [](test_provider& _provider)
                {
                    CHECK_EQ(_provider.compute(41), 42);
                });
    }

    TEST_CASE_FIXTURE(kernel_fixture, "starts_the_implementation_module_lazily")
    {
        core::runtime::unload_module("sight::compute::ut::kernels");
        REQUIRE_FALSE(module()->is_started());
        extension::dispatch<xml_provider>(
            backend_t::cpu,
            [](xml_provider& _provider)
                {
                    CHECK_EQ(_provider.compute(41), 42);
                });
        CHECK(module()->is_started());
    }

    TEST_CASE_FIXTURE(kernel_fixture, "rejects_duplicate_declarations_without_replacing_the_registry")
    {
        enable_duplicate();
        CHECK_THROWS_AS(extension::kernel::parse_plugin_infos(), std::logic_error);
        extension::dispatch<xml_provider>(
            backend_t::cpu,
            [](xml_provider& _provider)
                {
                    CHECK_EQ(_provider.compute(41), 42);
                });
    }

    TEST_CASE_FIXTURE(kernel_fixture, "reports_missing_factories_and_incompatible_interfaces")
    {
        CHECK_THROWS_AS(
            static_cast<void>(extension::kernel::make("sight::compute::ut::missing_provider", backend_t::cpu)),
            std::logic_error
        );
        CHECK_THROWS_AS(
            static_cast<void>(extension::kernel::make("sight::compute::ut::null_provider", backend_t::cpu)),
            std::logic_error
        );
        CHECK_THROWS_AS(extension::kernel::get_kernel<incompatible_xml_provider>(), std::logic_error);
        CHECK_THROWS_AS(
            static_cast<void>(extension::kernel::make("unknown.operation", backend_t::cpu)),
            std::logic_error
        );
    }

    TEST_CASE_FIXTURE(kernel_fixture, "rejects_invalid_or_duplicate_factories")
    {
        CHECK_THROWS_AS(
            extension::kernel::add_factory("", []{return std::make_shared<xml_kernel>();}),
            std::invalid_argument
        );
        CHECK_THROWS_AS(extension::kernel::add_factory("empty.factory", {}), std::invalid_argument);
        CHECK_THROWS_AS(
            extension::kernel::add_factory(
                "sight::compute::ut::xml_kernel",
                []{return std::make_shared<xml_kernel>();}),
            std::logic_error
        );
    }

    TEST_CASE_FIXTURE(kernel_fixture, "requires_an_active_backend")
    {
        unregister_backend_runtime(backend_t::cpu);
        CHECK_THROWS_AS(extension::kernel::get_kernel<xml_provider>(backend_t::cpu), std::logic_error);
        CHECK_THROWS_AS(default_backend_for_operation<xml_provider>(), std::logic_error);
    }
}

} // namespace

} // namespace sight::compute::ut
