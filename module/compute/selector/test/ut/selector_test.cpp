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

#include <compute/__/backend/registration.hpp>
#include <compute/__/backend/runtime.hpp>
#include <compute/__/backend/types.hpp>

#include <core/com/slot.hpp>
#include <core/notification/has_notifications.hpp>
#include <core/notification/warning.hpp>
#include <core/runtime/runtime.hpp>
#include <core/thread/worker.hpp>

#include <data/string.hpp>

#include <service/op.hpp>

#include <utest/wait.hpp>

#include <doctest/doctest.h>

#include <atomic>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>

//------------------------------------------------------------------------------

static void load_compute_modules()
{
    sight::core::runtime::init();
    sight::core::runtime::load_module("sight::module::compute::selector");
    sight::core::runtime::load_module("sight::module::compute::cpu");
}

//------------------------------------------------------------------------------

static sight::service::base::sptr make_selector(
    const sight::data::string::sptr& _selection,
    const sight::data::string::sptr& _range
)
{
    load_compute_modules();
    auto service = sight::service::add("sight::module::compute::selector::selector");
    if(service)
    {
        service->set_inout(_selection, "data.selection");
        service->set_inout(_range, "data.range");
    }

    return service;
}

namespace
{

class selector_cleanup final
{
public:

    selector_cleanup(sight::service::base::sptr _service, sight::core::thread::worker::sptr _worker) :
        m_service(std::move(_service)),
        m_worker(std::move(_worker))
    {
    }

    ~selector_cleanup()
    {
        if(m_service->started())
        {
            CHECK_NOTHROW(m_service->stop().get());
        }

        m_worker->stop();
        sight::service::remove(m_service);
    }

private:

    sight::service::base::sptr m_service;
    sight::core::thread::worker::sptr m_worker;
};

} // namespace

TEST_SUITE("sight::module::compute::selector::selector")
{
    TEST_CASE("rejects_missing_hardware_without_loading_kokkos")
    {
        auto selection = std::make_shared<sight::data::string>();
        auto range     = std::make_shared<sight::data::string>();
        auto worker    = sight::core::thread::worker::make();
        auto service   = make_selector(selection, range);
        REQUIRE(service);
        const selector_cleanup cleanup(service, worker);

        std::atomic_size_t selection_requests {0};
        std::atomic_size_t ready_events {0};
        auto selection_requested_slot = sight::core::com::new_slot([&selection_requests]{++selection_requests;});
        auto ready_slot               = sight::core::com::new_slot([&ready_events]{++ready_events;});
        selection_requested_slot->set_worker(worker);
        ready_slot->set_worker(worker);
        service->signal("selection_requested")->connect(selection_requested_slot);
        service->signal("ready")->connect(ready_slot);

        CHECK_NOTHROW(service->start().get());
        SIGHT_TEST_WAIT(selection_requests.load() == 1);
        const auto owner = sight::compute::kokkos_runtime_owner();
        for(const auto& name : sight::compute::available_backends())
        {
            const auto backend = sight::compute::backend(name);
            if(backend == sight::compute::backend_t::cpu)
            {
                continue;
            }

            const auto module = sight::core::runtime::find_module(sight::compute::backend_module(backend));
            REQUIRE(module != nullptr);
            const bool started = module->is_started();
            const bool usable  = sight::compute::device_available(backend);
            CHECK_EQ(module->is_started(), started);
            CHECK_EQ(sight::compute::kokkos_runtime_owner(), owner);
            if(!usable && !started)
            {
                const auto requests = selection_requests.load();
                service->slot("try_selection")->run(name);
                service->slot("try_selection")->run(name);
                SIGHT_TEST_WAIT(selection_requests.load() == requests + 2);
                CHECK_FALSE(module->is_started());
                CHECK_EQ(sight::compute::kokkos_runtime_owner(), owner);
                CHECK(selection->value().empty());
                CHECK_EQ(ready_events.load(), 0);
            }
        }
    }

    TEST_CASE("requests_again_until_a_backend_is_activated")
    {
        auto selection = std::make_shared<sight::data::string>();
        auto range     = std::make_shared<sight::data::string>();
        auto worker    = sight::core::thread::worker::make();
        auto service   = make_selector(selection, range);
        REQUIRE(service);
        const selector_cleanup cleanup(service, worker);

        std::atomic_size_t selection_requests {0};
        std::atomic_size_t ready_events {0};
        std::atomic_bool warning_received {false};

        auto selection_requested_slot = sight::core::com::new_slot([&selection_requests]{++selection_requests;});
        auto ready_slot               = sight::core::com::new_slot([&ready_events]{++ready_events;});
        auto notification_slot        = sight::core::com::new_slot(
            [&warning_received](sight::core::notification::base::sptr _notification)
        {
            warning_received.store(
                std::dynamic_pointer_cast<sight::core::notification::warning>(_notification) != nullptr
            );
        });

        selection_requested_slot->set_worker(worker);
        ready_slot->set_worker(worker);
        notification_slot->set_worker(worker);
        service->signal("selection_requested")->connect(selection_requested_slot);
        service->signal("ready")->connect(ready_slot);
        service->signal(sight::core::notification::has_notifications::signals::NOTIFICATION_CREATED)
        ->connect(notification_slot);

        CHECK_NOTHROW(service->start().get());
        SIGHT_TEST_WAIT(selection_requests.load() == 1);
        CHECK_THROWS_AS(sight::compute::default_backend(), std::logic_error);
        CHECK_NE(range->value().find("cpu"), std::string::npos);

        service->slot("try_selection")->run(std::string("not-built"));
        SIGHT_TEST_WAIT(selection_requests.load() == 2);
        SIGHT_TEST_WAIT(warning_received.load());
        CHECK_THROWS_AS(sight::compute::default_backend(), std::logic_error);
        CHECK(selection->value().empty());
        CHECK_EQ(ready_events.load(), 0);

        service->slot("try_selection")->run(std::string("cpu"));
        SIGHT_TEST_WAIT(ready_events.load() == 1);
        CHECK_EQ(selection->value(), "cpu");
        CHECK_EQ(sight::compute::selected_backend(), sight::compute::backend_t::cpu);
        CHECK_EQ(sight::compute::default_backend(), sight::compute::backend_t::cpu);

        CHECK_NOTHROW(service->stop().get());
        CHECK_NOTHROW(sight::compute::default_backend());
    }

    TEST_CASE("reprompts_for_an_unavailable_saved_backend")
    {
        auto selection = std::make_shared<sight::data::string>();
        selection->set_value("missing-saved-backend");
        auto range   = std::make_shared<sight::data::string>();
        auto worker  = sight::core::thread::worker::make();
        auto service = make_selector(selection, range);
        REQUIRE(service);
        const selector_cleanup cleanup(service, worker);

        std::atomic_size_t selection_requests {0};
        std::atomic_size_t ready_events {0};
        std::atomic_bool warning_received {false};

        auto selection_requested_slot = sight::core::com::new_slot([&selection_requests]{++selection_requests;});
        auto ready_slot               = sight::core::com::new_slot([&ready_events]{++ready_events;});
        auto notification_slot        = sight::core::com::new_slot(
            [&warning_received](sight::core::notification::base::sptr _notification)
        {
            warning_received.store(
                std::dynamic_pointer_cast<sight::core::notification::warning>(_notification) != nullptr
            );
        });

        selection_requested_slot->set_worker(worker);
        ready_slot->set_worker(worker);
        notification_slot->set_worker(worker);
        service->signal("selection_requested")->connect(selection_requested_slot);
        service->signal("ready")->connect(ready_slot);
        service->signal(sight::core::notification::has_notifications::signals::NOTIFICATION_CREATED)
        ->connect(notification_slot);

        CHECK_NOTHROW(service->start().get());
        SIGHT_TEST_WAIT(selection_requests.load() == 1);
        SIGHT_TEST_WAIT(warning_received.load());
        CHECK_EQ(selection->value(), "missing-saved-backend");
        CHECK_EQ(ready_events.load(), 0);
        CHECK_NE(range->value().find("cpu"), std::string::npos);
    }

    TEST_CASE("activates_a_saved_cpu_backend")
    {
        auto selection = std::make_shared<sight::data::string>();
        selection->set_value("cpu");
        auto range   = std::make_shared<sight::data::string>();
        auto worker  = sight::core::thread::worker::make();
        auto service = make_selector(selection, range);
        REQUIRE(service);
        const selector_cleanup cleanup(service, worker);

        std::atomic_size_t ready_events {0};
        auto ready_slot = sight::core::com::new_slot([&ready_events]{++ready_events;});
        ready_slot->set_worker(worker);
        service->signal("ready")->connect(ready_slot);

        CHECK_NOTHROW(service->start().get());
        SIGHT_TEST_WAIT(ready_events.load() == 1);
        CHECK_EQ(selection->value(), "cpu");
        CHECK_EQ(sight::compute::selected_backend(), sight::compute::backend_t::cpu);
    }
}
