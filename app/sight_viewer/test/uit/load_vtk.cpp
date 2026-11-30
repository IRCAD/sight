/************************************************************************
 *
 * Copyright (C) 2021-2026 IRCAD France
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

#include "helper.hpp"

#include <data/image_series.hpp>
#include <data/model_series.hpp>

#include <ui/test/gui_test.hpp>

namespace sight::sight_viewer::uit
{

SIGHT_GUI_TEST_CASE("load_vtk")
{
    open_mesh(ui);
    ui.expect_image(MAIN_SCENE, reference("load_vtk"));

    // The organs are listed in a panel of their own.
    ui.set("parameter_toolbar_view/organs manager", true);
    ui.click("list_organ_editor_srv/hide_all_organs");
    ui.expect_image(MAIN_SCENE, reference("load_vtk_hidden"));

    // Shown again, it is the same as before.
    ui.click("list_organ_editor_srv/hide_all_organs");
    ui.expect_image(MAIN_SCENE, reference("load_vtk"));
}

SIGHT_GUI_TEST_CASE("compare_image_and_mesh")
{
    open_image(ui);
    open_mesh(ui);

    ui.scroll_to("image_manager_widget_srv/image_comparison");
    ui.set("image_manager_widget_srv/image_comparison", true);
    ui.scroll_to("image_manager_widget_srv/model_comparison");
    ui.set("image_manager_widget_srv/model_comparison", true);

    ui.expect("comparison_volume_left_view >> scene_srv/view").visible();
    ui.expect("comparison_volume_right_view >> scene_srv/view").visible();
    ui.expect("comparison_overlay_toolbar/Registration").disabled();
    ui.expect("overlay_mode_act/radio_button").disabled();
    ui.expect("registration_fiducials_tools_container").hidden();
    ui.expect_data<data::image_series>("comparison_left_image").that(
        "contains an image",
        [](const data::image_series& _image){return _image.size_in_bytes() > 0;});
    ui.expect_data<data::model_series>("comparison_right_model").that(
        "contains a visible mesh",
        [](const data::model_series& _model)
        {
            const auto& reconstructions = _model.get_reconstruction_db();
            return reconstructions.size() == 1 && reconstructions.front()
                   && reconstructions.front()->get_is_visible() && reconstructions.front()->get_mesh();
        });

    ui.set("parameter_toolbar_view/Data", true);
    ui.scroll_to("image_manager_widget_srv/model_comparison");
    ui.set("image_manager_widget_srv/model_comparison", false);
    ui.expect(MAIN_SCENE).visible();
}

} // namespace sight::sight_viewer::uit
