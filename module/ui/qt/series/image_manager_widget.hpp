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

#include <core/com/helper/sig_slot_connection.hpp>
#include <core/com/signal.hpp>

#include <data/boolean.hpp>
#include <data/image_series.hpp>
#include <data/integer.hpp>
#include <data/model_series.hpp>
#include <data/series_set.hpp>
#include <data/string.hpp>

#include <service/base.hpp>

#include <ui/__/container/widget.hpp>
#include <ui/__/editor.hpp>

#include <QButtonGroup>
#include <QFrame>
#include <QObject>
#include <QPointer>
#include <QPushButton>
#include <QScrollArea>
#include <QVBoxLayout>
#include <QWidget>

#include <cstddef>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

namespace sight::module::ui::qt::series
{

/**
 * @brief Displays and manages the image and model series available in a series set.
 *
 * @section Signals Signals
 * - \b image_removed(string): emitted when an image card is closed.
 * - \b model_removed(string): emitted when a reconstruction card is closed.
 * - \b image_selected(string): emitted when an image becomes active.
 * - \b image_visibility_changed(string, bool): emitted when image visibility changes.
 * - \b model_selected(string, bool): emitted when reconstruction visibility changes.
 * - \b comparison_side_by_side_validated(): emitted when two images have been selected for comparison.
 * - \b comparison_left_selected(string, bool): visibility of an image in the left comparison view.
 * - \b comparison_right_selected(string, bool): visibility of an image in the right comparison view.
 * - \b comparison_side_by_side_model_series_validated(): emitted when a pair containing a mesh is ready for 3D
 *   comparison.
 * - \b comparison_overlay_requested(): emitted when the selected image pair becomes ready for registration.
 * - \b registration_images_changed(): emitted when the pair for the next registration changes.
 * - \b registration_editing_available(bool): whether registration points can be edited.
 * - \b registration_reset_available(bool): whether an existing registration can be reset.
 * - \b comparison_overlay_visible(bool): whether the registered result should be displayed, in either comparison mode.
 * - \b comparison_left_pane_visible(bool): whether the left 2D comparison pane should be displayed.
 * - \b comparison_right_pane_visible(bool): whether the right 2D comparison pane should be displayed.
 * - \b registration_invalidated(): emitted when the pair no longer meets the registration requirements.
 * - \b moving_fiducials_available(): emitted when the reference has at least three registration points.
 * - \b moving_fiducials_unavailable(): emitted when moving point placement must be disabled.
 *
 * @section XML XML Configuration
 * @code{.xml}
    <service type="sight::module::ui::qt::series::image_manager_widget">
        <in key="series_set" uid="..." />
        <in key="model_series" uid="..." />
        <config thumbnail_width="130" thumbnail_height="96" thumbnail_color="#00000000" />
    </service>
   @endcode
 *
 * @subsection Input Input
 * - \b series_set [sight::data::series_set]: image and model series to display.
 * - \b model_series [sight::data::model_series] (optional): model series to display.
 * - \b registration_reference_count [sight::data::integer] (optional, in-out): number of reference registration points.
 * - \b registration_moving_count [sight::data::integer] (optional, in-out): number of moving registration points.
 *
 * @subsection Output Output
 * - \b registration_reference_image [sight::data::image_series] (optional): reference image for fiducial registration.
 * - \b registration_moving_image [sight::data::image_series] (optional): moving image for fiducial registration.
 * - \b comparison_left_model [sight::data::model_series] (optional): selected left mesh.
 * - \b comparison_right_model [sight::data::model_series] (optional): selected right mesh.
 *
 * @subsection Configuration Configuration
 * - \b thumbnail_width (optional, default=128): thumbnail width in pixels.
 * - \b thumbnail_height (optional, default=96): thumbnail height in pixels.
 * - \b thumbnail_color (optional, default="#00000000"): thumbnail background color.
 * - \b registration_group (optional, default="Registration"): fiducial group used for image registration.
 * - \b registration_fiducial_size (optional, default=10): size of the registration fiducials.
 * - \b comparison_requested (optional): emitted when a comparison is requested.
 */
class image_manager_widget final :
    public QObject,
    public sight::ui::editor
{
Q_OBJECT

public:

    struct series_state
    {
        std::string alias;
        bool closed {false};
    };

    struct signals
    {
        /// Emitted when an image card is removed.
        using image_removed_t = core::com::signal<void (std::string)>;
        static inline const signal_key_t IMAGE_REMOVED = "image_removed";

        /// Emitted when a model card is removed.
        using model_removed_t = core::com::signal<void (std::string)>;
        static inline const signal_key_t MODEL_REMOVED = "model_removed";

        /// Emitted when an image becomes active.
        using image_selected_t = core::com::signal<void (std::string)>;
        static inline const signal_key_t IMAGE_SELECTED = "image_selected";

        /// Emitted when two images have been selected for comparison.
        using comparison_side_by_side_validated_t = core::com::signal<void ()>;
        static inline const signal_key_t COMPARISON_SIDE_BY_SIDE_VALIDATED = "comparison_side_by_side_validated";

        /// Emitted when two meshes have been selected for comparison.
        using comparison_side_by_side_model_series_validated_t = core::com::signal<void ()>;
        static inline const signal_key_t COMPARISON_SIDE_BY_SIDE_MODEL_SERIES_VALIDATED =
            "comparison_side_by_side_model_series_validated";

        using comparison_overlay_requested_t = core::com::signal<void ()>;
        static inline const signal_key_t COMPARISON_OVERLAY_REQUESTED = "comparison_overlay_requested";

        using comparison_mode_t = core::com::signal<void (bool)>;
        static inline const signal_key_t COMPARISON_OVERLAY_VISIBLE     = "comparison_overlay_visible";
        static inline const signal_key_t COMPARISON_LEFT_PANE_VISIBLE   = "comparison_left_pane_visible";
        static inline const signal_key_t COMPARISON_RIGHT_PANE_VISIBLE  = "comparison_right_pane_visible";
        static inline const signal_key_t REGISTRATION_EDITING_AVAILABLE = "registration_editing_available";
        static inline const signal_key_t REGISTRATION_RESET_AVAILABLE   = "registration_reset_available";

        using registration_invalidated_t = core::com::signal<void ()>;
        static inline const signal_key_t REGISTRATION_INVALIDATED = "registration_invalidated";

        using moving_fiducials_available_t = core::com::signal<void ()>;
        static inline const signal_key_t MOVING_FIDUCIALS_AVAILABLE   = "moving_fiducials_available";
        static inline const signal_key_t MOVING_FIDUCIALS_UNAVAILABLE = "moving_fiducials_unavailable";

        /// Emitted when the selected overlay image pair changes.
        using registration_images_changed_t = core::com::signal<void ()>;
        static inline const signal_key_t REGISTRATION_IMAGES_CHANGED = "registration_images_changed";

        using comparison_deactivated_t = core::com::signal<void ()>;
        static inline const signal_key_t COMPARISON_DEACTIVATED = "comparison_deactivated";

        using comparison_requested_t = core::com::signal<void ()>;
        static inline const signal_key_t COMPARISON_REQUESTED = "comparison_requested";

        using comparison_image_visibility_t = core::com::signal<void (std::string, bool)>;
        static inline const signal_key_t COMPARISON_LEFT_SELECTED  = "comparison_left_selected";
        static inline const signal_key_t COMPARISON_RIGHT_SELECTED = "comparison_right_selected";

        /// Emitted when model becomes active.
        using model_selected_t = core::com::signal<void (std::string, bool)>;
        static inline const signal_key_t MODEL_SELECTED = "model_selected";

        /// Emitted when image visibility changes.
        using image_visibility_changed_t = core::com::signal<void (std::string, bool)>;
        static inline const signal_key_t IMAGE_VISIBILITY_CHANGED = "image_visibility_changed";
    };

    struct slots
    {
        static inline const slot_key_t UPDATE_REGISTRATION_READINESS = "update_registration_readiness";
        static inline const slot_key_t REGISTRATION_REQUESTED        = "registration_requested";
        static inline const slot_key_t REGISTRATION_POINTS_CHANGED   = "registration_points_changed";
        static inline const slot_key_t SHOW_REGISTRATION_BACKGROUND  = "show_registration_background";
        static inline const slot_key_t UPDATE_COMPARISON_ORDER       = "update_comparison_order";
        static inline const slot_key_t UPDATE_COMPARISON_MODE        = "update_comparison_mode";
    };

    SIGHT_DECLARE_SERVICE(image_manager_widget, sight::ui::editor);

    image_manager_widget();

    ~image_manager_widget() final = default;

protected:

    void starting() final;

    void configuring() final;

    connections_t auto_connections() const final;

    void stopping() final;

    void updating() final;

private:

    struct image_card
    {
        QPointer<QFrame> widget;
        QPointer<QPushButton> image_visibility;
        sight::service::base::sptr thumbnail_service;
        sight::ui::container::widget::sptr thumbnail_container;
        std::string thumbnail_service_id;
    };

    struct comparison_item
    {
        std::string id;
        bool is_model;
    };

    void add_card(
        const std::string& _id,
        const std::string& _label,
        const std::string& _date,
        const sight::data::image_series::sptr& _image_series  = nullptr,
        const sight::data::model_series::csptr& _model_series = nullptr
    );
    void remove_card(const std::string& _id);
    void clear_cards();
    void deactivate_comparison();
    void show_side_by_side_comparison();
    void update_comparison_order();
    void show_registration_background();
    void update_comparison_mode();
    void reset_registration();
    void update_registration_readiness();
    void set_registration_images(
        const data::image_series::sptr& _reference,
        const data::image_series::sptr& _moving
    );
    void reset_registration_fiducials(bool _reference);
    void set_registration_edit_image(bool _reference, bool _enabled);

    sight::data::ptr<sight::data::series_set, sight::data::access::in> m_series_set {this, "series_set"};
    sight::data::ptr<sight::data::model_series, sight::data::access::in> m_model_series {this, "model_series", true};
    sight::data::ptr<sight::data::string, sight::data::access::inout> m_registration_edit_image_id {
        this, "registration_edit_image_id", std::nullopt
    };
    sight::data::ptr<sight::data::integer, sight::data::access::inout> m_registration_reference_count {
        this, "registration_reference_count", std::nullopt
    };
    sight::data::ptr<sight::data::integer, sight::data::access::inout> m_registration_moving_count {
        this, "registration_moving_count", std::nullopt
    };
    sight::data::ptr<sight::data::boolean, sight::data::access::inout> m_image_order {this, "image_order"};
    sight::data::ptr<sight::data::image_series, sight::data::access::out> m_registration_background_image {
        this, "registration_reference_image", true
    };
    sight::data::ptr<sight::data::image_series, sight::data::access::out> m_registration_foreground_image {
        this, "registration_moving_image", true
    };
    sight::data::ptr<sight::data::boolean, sight::data::access::inout> m_registration_overlay_visible {
        this, "registration_overlay_visible", std::nullopt
    };
    sight::data::ptr<sight::data::model_series, sight::data::access::out> m_comparison_left_model {
        this, "comparison_left_model", true
    };
    sight::data::ptr<sight::data::model_series, sight::data::access::out> m_comparison_right_model {
        this, "comparison_right_model", true
    };

    QPointer<QScrollArea> m_scroll_area;
    QPointer<QWidget> m_cards_container;
    QPointer<QVBoxLayout> m_image_layout;
    QPointer<QButtonGroup> m_image_selection_group;

    std::string m_selected_image_id;
    std::vector<comparison_item> m_comparison_items;
    bool m_comparison_active {false};
    bool m_registration_ready {false};
    bool m_overlay_mode {false};
    bool m_registration_complete {false};
    bool m_registration_requested {false};
    core::com::helper::sig_slot_connection m_registration_connections;

    std::unordered_map<std::string, series_state> m_series_states;
    std::unordered_map<std::string, image_card> m_image_cards;

    std::size_t m_thumbnail_width {128};
    std::size_t m_thumbnail_height {96};
    std::string m_thumbnail_color {"#00000000"};
    float m_registration_fiducial_size {10.F};
    std::string m_registration_group {"registration"};
};

} // namespace sight::module::ui::qt::series
