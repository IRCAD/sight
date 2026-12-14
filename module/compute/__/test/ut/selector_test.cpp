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

#include <compute/__/backend/runtime.hpp>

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
#include <string>
#include <utility>

namespace
{

//------------------------------------------------------------------------------

void load_compute_modules()
{
    sight::core::runtime::init();
    sight::core::runtime::load_module("sight::module::compute");
    sight::core::runtime::load_module("sight::module::compute::cpu");
}

//------------------------------------------------------------------------------

sight::service::base::sptr make_selector(
    const sight::data::string::sptr& _selection,
    const sight::data::string::sptr& _range
)
{
    load_compute_modules();
    auto service = sight::service::add("sight::module::compute::selector");
    if(service)
    {
        service->set_inout(_selection, "data.selection");
        service->set_inout(_range, "data.range");
    }

    return service;
}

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

TEST_SUITE("sight::module::compute::selector")
{
    TEST_CASE("activates_the_saved_backend")
    {
        auto selection = std::make_shared<sight::data::string>();
        selection->set_value("cpu");
        auto range   = std::make_shared<sight::data::string>();
        auto worker  = sight::core::thread::worker::make();
        auto service = make_selector(selection, range);
        REQUIRE(service);
        const selector_cleanup cleanup(service, worker);

        CHECK_NOTHROW(service->start().get());
        CHECK_EQ(selection->value(), "cpu");
        CHECK_NE(range->value().find("cpu"), std::string::npos);
        CHECK_EQ(sight::compute::selected_backend(), sight::compute::backend_t::cpu);
        CHECK_EQ(sight::compute::default_backend(), sight::compute::backend_t::cpu);
    }

    TEST_CASE("warns_and_falls_back_to_cpu_for_a_missing_saved_backend")
    {
        auto selection = std::make_shared<sight::data::string>();
        selection->set_value("missing-saved-backend");
        auto range   = std::make_shared<sight::data::string>();
        auto worker  = sight::core::thread::worker::make();
        auto service = make_selector(selection, range);
        REQUIRE(service);
        const selector_cleanup cleanup(service, worker);

        std::atomic_bool warning_received {false};
        auto notification_slot = sight::core::com::new_slot(
            [&warning_received](sight::core::notification::base::sptr _notification)
        {
            warning_received.store(
                std::dynamic_pointer_cast<sight::core::notification::warning>(_notification) != nullptr
            );
        });
        notification_slot->set_worker(worker);
        service->signal(sight::core::notification::has_notifications::signals::NOTIFICATION_CREATED)
        ->connect(notification_slot);

        CHECK_NOTHROW(service->start().get());
        SIGHT_TEST_WAIT(warning_received.load());
        CHECK_EQ(selection->value(), "cpu");
        CHECK_EQ(sight::compute::selected_backend(), sight::compute::backend_t::cpu);
        CHECK_NE(range->value().find("cpu"), std::string::npos);
    }
}
