/************************************************************************
 *
 * Copyright (C) 2022-2026 IRCAD France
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

#include <data/image_series.hpp>
#include <data/map.hpp>
#include <data/model_series.hpp>
#include <data/series_set.hpp>
#include <data/transfer_function.hpp>

#include <service/controller.hpp>

#include <string>

namespace sight::module::ui::qt::series
{

/**
 * @brief This service is used to select a series from a series set and then extract it to the appropriate typed data.
 *
 * This service is a work in progress and will be updated in Sight 22.0 to pop-up a dialog to let the user select the
 * series.
 *
 * The output objects must be marked as "deferred" in the XML configuration.
 *
 * @section Signals Signals
 * - \b image_selected(): Emitted when the selected image changes.
 * - \b model_selected(): Emitted when a model is selected.
 *
 * @section Slots Slots
 * - \b set_image_visibility(string,bool): selects an image by identifier, or clears it when hidden.
 *
 * @section XML XML Configuration
 *
 * @code{.xml}
        <service uid="..." type="sight::module::ui::qt::series::select_dialog" >
           <in key="series_set" uid="..."/>
           <out key="model_series" uid="..."/>
           <out key="image" uid="..."/>
        </service>
       @endcode
 * @subsection Input Input
 * - \b series_set [sight::data::series_set]: database series from which the series extracted.
 * - \b transfer_functions [sight::data::map] (optional): TF objects indexed by image ID, shared by the views.
 *
 * @subsection Output Output
 * - \b modelSeries [sight::data::model_series]: output model series extracted from the database series.
 * - \b display_models [sight::data::model_series] (optional): reconstructions from all model series for rendering.
 * - \b image [sight::data::image]: output image extracted from the database series.
 * - \b transfer_function [sight::data::transfer_function] (optional): TF object of the selected image.
 *
 * @subsection Configuration Configuration
 * - \b config.display_all_models (optional, default false): populate display_models with all reconstructions.
 */
class select_dialog : public service::controller
{
public:

    SIGHT_DECLARE_SERVICE(select_dialog, service::controller);

    struct signals
    {
        using selected_t = core::com::signal<void ()>;
        static inline const signal_key_t IMAGE_SELECTED = "image_selected";
        static inline const signal_key_t MODEL_SELECTED = "model_selected";
    };

    struct slots
    {
        static inline const slot_key_t SELECT_IMAGE         = "select_image";
        static inline const slot_key_t SET_IMAGE_VISIBILITY = "set_image_visibility";
        static inline const slot_key_t SELECT_MODEL         = "select_model";
        static inline const slot_key_t REMOVE_IMAGE         = "remove_image";
        static inline const slot_key_t REMOVE_MODEL         = "remove_model";
    };

    /// Constructor
    select_dialog();

    /// Destructor
    ~select_dialog() override = default;

protected:

    /// Does nothing
    void starting() override;

    /// Configure the service
    void configuring() override;

    /// Does nothing
    void stopping() override;

    /// Extract the object(s)
    void updating() override;

private:

    void update_display_models(const data::series_set& _series_set);
    void publish_image(const data::image_series::sptr& _image);
    void select_image(std::string _id);
    void set_image_visibility(std::string _id, bool _visible);
    void select_model(std::string _id, bool _visible);
    void remove_image(std::string _id);
    void remove_model(std::string _id);

    sight::data::ptr<sight::data::series_set, sight::data::access::inout> m_series_set {this, "series_set"};
    sight::data::ptr<sight::data::model_series, sight::data::access::out> m_model_series {this, "model_series"};
    sight::data::ptr<sight::data::model_series, sight::data::access::out> m_display_models {this,
                                                                                            "display_models",
                                                                                            true
    };
    sight::data::ptr<sight::data::image, sight::data::access::out> m_image {this, "image"};
    data::ptr<data::map, data::access::inout> m_transfer_functions {this, "transfer_functions", true};
    data::ptr<data::transfer_function, data::access::out> m_transfer_function {this, "transfer_function", true};
    bool m_display_all_models {false};
};

} // namespace sight::module::ui::qt::series
