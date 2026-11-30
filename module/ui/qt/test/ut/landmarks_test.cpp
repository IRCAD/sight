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

#include <ui/test/gui_fixture.hpp>

#include <core/thread/worker.hpp>
#include <data/image_series.hpp>
#include <data/mt/locked_ptr.hpp>
#include <utest/wait.hpp>

#include <doctest/doctest.h>

#include <QTreeWidget>

TEST_SUITE("sight::module::ui::qt::metrics::landmarks")
{
    TEST_CASE_FIXTURE(sight::ui::test::gui_fixture, "excludes_multiple_groups_from_normal_annotations")
    {
        auto image           = std::make_shared<sight::data::image_series>();
        const auto fiducials = image->get_fiducials();
        for(const auto* name : {"Path", "Registration", "Clinical"})
        {
            fiducials->add_group(name, {1.F, 0.F, 0.F, 1.F}, 10.F);
            REQUIRE(fiducials->add_point(name, {0., 0., 0.}));
        }

        test_service(
            "sight::module::ui::qt::metrics::landmarks",
            [&](const auto& _service)
        {
            sight::core::thread::get_default_worker()->post_task<void>(
                [&]
            {
                _service->set_inout(image, "image_series");
                _service->set_config(
                    "<advanced>true</advanced><excluded_group>Path</excluded_group>"
                    "<excluded_group>Registration</excluded_group>"
                );
                _service->configure();
                _service->start().get();
            }).get();
            const auto tree = find_widget<QTreeWidget>([](const QTreeWidget&){return true;});
            REQUIRE_FALSE(tree.isNull());
            const bool only_clinical = sight::core::thread::get_default_worker()->post_task<bool>(
                [tree]
            {
                return tree->topLevelItemCount() == 1 && tree->topLevelItem(0)->text(0) == "Clinical";
            }).get();
            REQUIRE(only_clinical);

            {
                sight::data::mt::locked_ptr locked(image);
                REQUIRE(fiducials->add_point("Registration", {1., 2., 3.}));
                fiducials->add_group("Clinical_2", {0.F, 1.F, 0.F, 1.F}, 10.F);
            }
            image->async_emit(sight::data::has_fiducials::signals::POINT_ADDED, std::string("Registration"));
            image->async_emit(sight::data::has_fiducials::signals::GROUP_ADDED, std::string("Clinical_2"));
            const auto only_normal_groups = [tree]
                                            {
                                                return sight::core::thread::get_default_worker()->post_task<bool>(
                                                    [tree]
                {
                    return tree->topLevelItemCount() == 2 && tree->topLevelItem(0)->text(0) == "Clinical"
                           && tree->topLevelItem(1)->text(0) == "Clinical_2";
                }).get();
                                            };
            SIGHT_TEST_FAIL_WAIT(only_normal_groups());
            CHECK(fiducials->get_number_of_points_in_group("Registration").value_or(0) == 2);
        });
    }
}
