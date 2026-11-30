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

#include "image_manager_widget.hpp"

#include <core/runtime/path.hpp>

#include <data/helper/fiducials_series.hpp>
#include <data/image_series.hpp>
#include <data/mt/locked_ptr.hpp>
#include <data/reconstruction.hpp>
#include <service/op.hpp>

#include <ui/__/registry.hpp>
#include <ui/qt/container/widget.hpp>
#include <ui/qt/namer.hpp>

#include <QButtonGroup>
#include <QFrame>
#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QSignalBlocker>
#include <QSizePolicy>
#include <QVBoxLayout>

#include <algorithm>
#include <memory>
#include <unordered_set>
#include <utility>

namespace sight::module::ui::qt::series
{

//------------------------------------------------------------------------------

image_manager_widget::image_manager_widget()
{
    new_signal<signals::image_removed_t>(signals::IMAGE_REMOVED);
    new_signal<signals::model_removed_t>(signals::MODEL_REMOVED);
    new_signal<signals::image_selected_t>(signals::IMAGE_SELECTED);
    new_signal<signals::model_selected_t>(signals::MODEL_SELECTED);
    new_signal<signals::image_visibility_changed_t>(signals::IMAGE_VISIBILITY_CHANGED);
    new_signal<signals::comparison_side_by_side_validated_t>(signals::COMPARISON_SIDE_BY_SIDE_VALIDATED);
    new_signal<signals::comparison_side_by_side_model_series_validated_t>(
        signals::COMPARISON_SIDE_BY_SIDE_MODEL_SERIES_VALIDATED
    );
    new_signal<signals::comparison_requested_t>(signals::COMPARISON_REQUESTED);
    new_signal<signals::comparison_overlay_requested_t>(signals::COMPARISON_OVERLAY_REQUESTED);
    new_signal<signals::comparison_mode_t>(signals::COMPARISON_OVERLAY_VISIBLE);
    new_signal<signals::comparison_mode_t>(signals::COMPARISON_LEFT_PANE_VISIBLE);
    new_signal<signals::comparison_mode_t>(signals::COMPARISON_RIGHT_PANE_VISIBLE);
    new_signal<signals::comparison_mode_t>(signals::REGISTRATION_EDITING_AVAILABLE);
    new_signal<signals::comparison_mode_t>(signals::REGISTRATION_RESET_AVAILABLE);
    new_slot("reset_registration", &image_manager_widget::reset_registration, this);
    new_slot("set_overlay_mode", [this](bool _overlay){m_overlay_mode = _overlay; this->update_comparison_mode();});
    new_signal<signals::registration_invalidated_t>(signals::REGISTRATION_INVALIDATED);
    new_signal<signals::moving_fiducials_available_t>(signals::MOVING_FIDUCIALS_AVAILABLE);
    new_signal<signals::moving_fiducials_available_t>(signals::MOVING_FIDUCIALS_UNAVAILABLE);
    new_signal<signals::registration_images_changed_t>(signals::REGISTRATION_IMAGES_CHANGED);
    new_slot("edit_registration_reference", [this](bool _enabled){this->set_registration_edit_image(true, _enabled);});
    new_slot("edit_registration_moving", [this](bool _enabled){this->set_registration_edit_image(false, _enabled);});
    new_slot("reset_registration_reference", [this](){this->reset_registration_fiducials(true);});
    new_slot("reset_registration_moving", [this](){this->reset_registration_fiducials(false);});
    new_signal<signals::comparison_deactivated_t>(signals::COMPARISON_DEACTIVATED);
    new_signal<signals::comparison_image_visibility_t>(signals::COMPARISON_LEFT_SELECTED);
    new_signal<signals::comparison_image_visibility_t>(signals::COMPARISON_RIGHT_SELECTED);
    new_slot(slots::UPDATE_REGISTRATION_READINESS, &image_manager_widget::update_registration_readiness, this);
    new_slot(
        slots::REGISTRATION_REQUESTED,
        [this]()
        {
            m_registration_requested = true;
            m_registration_ready     = false;
        });
    new_slot(
        slots::REGISTRATION_POINTS_CHANGED,
        [this]()
        {
            m_registration_requested = false;
            this->update_registration_readiness();
        });
    new_slot(slots::SHOW_REGISTRATION_BACKGROUND, &image_manager_widget::show_registration_background, this);
    new_slot(slots::UPDATE_COMPARISON_MODE, &image_manager_widget::update_comparison_mode, this);
    new_slot(slots::UPDATE_COMPARISON_ORDER, &image_manager_widget::update_comparison_order, this);
}

//------------------------------------------------------------------------------

void image_manager_widget::configuring()
{
    this->sight::ui::service::initialize();

    if(const auto config = this->get_config().get_child_optional("config.<xmlattr>"); config)
    {
        m_thumbnail_width            = config->get<std::size_t>("thumbnail_width", m_thumbnail_width);
        m_thumbnail_height           = config->get<std::size_t>("thumbnail_height", m_thumbnail_height);
        m_thumbnail_color            = config->get<std::string>("thumbnail_color", m_thumbnail_color);
        m_registration_group         = config->get<std::string>("registration_group", m_registration_group);
        m_registration_fiducial_size = config->get<float>(
            "registration_fiducial_size",
            m_registration_fiducial_size
        );
    }
}

//------------------------------------------------------------------------------

void image_manager_widget::starting()
{
    this->create();

    auto qt_container = std::dynamic_pointer_cast<sight::ui::qt::container::widget>(this->get_container());
    SIGHT_ASSERT("The image manager parent must be a Qt widget container", qt_container);

    m_series_states.clear();
    m_image_cards.clear();

    m_scroll_area = new QScrollArea();
    m_scroll_area->setWidgetResizable(true);
    m_scroll_area->setFrameShape(QFrame::NoFrame);

    m_cards_container = new QWidget();
    m_image_layout    = new QVBoxLayout(m_cards_container);
    m_image_layout->setContentsMargins(4, 4, 4, 4);
    m_image_layout->setSpacing(6);
    m_image_layout->setAlignment(Qt::AlignTop);
    m_image_selection_group = new QButtonGroup(m_cards_container);
    m_image_selection_group->setExclusive(false);
    m_scroll_area->setWidget(m_cards_container);

    auto* layout = new QVBoxLayout();
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(m_scroll_area);

    qt_container->set_layout(layout);

    this->updating();
}

//------------------------------------------------------------------------------

service::connections_t image_manager_widget::auto_connections() const
{
    connections_t connections;
    connections.push("series_set", data::series_set::signals::ADDED_OBJECTS, service::slots::UPDATE);
    connections.push("series_set", data::series_set::signals::REMOVED_OBJECTS, service::slots::UPDATE);
    connections.push("model_series", data::model_series::signals::RECONSTRUCTIONS_ADDED, service::slots::UPDATE);
    connections.push("model_series", data::model_series::signals::RECONSTRUCTIONS_REMOVED, service::slots::UPDATE);
    connections.push("image_order", data::signals::MODIFIED, slots::UPDATE_COMPARISON_ORDER);

    return connections;
}

//------------------------------------------------------------------------------

inline static std::string format_date(const std::string& _date)
{
    if(_date.size() < 8)
    {
        return _date;
    }

    return _date.substr(4, 2) + "/" + _date.substr(6, 2) + "/" + _date.substr(0, 4);
}

//------------------------------------------------------------------------------

inline static std::string image_extension(const data::image_series& _image)
{
    if(_image.num_instances() > 0)
    {
        const auto extension = _image.get_file().extension().string();
        if(!extension.empty())
        {
            return extension;
        }
    }

    return {};
}

//------------------------------------------------------------------------------

inline static std::string image_dimensions(const data::image_series& _image)
{
    const auto size = _image.size();
    return std::to_string(size[0]) + " x " + std::to_string(size[1]) + " x " + std::to_string(size[2]);
}

//------------------------------------------------------------------------------

inline static std::string mesh_extension(const data::model_series& _model_series)
{
    if(_model_series.num_instances() > 0)
    {
        return _model_series.get_file().extension().string();
    }

    return {};
}

//------------------------------------------------------------------------------

void image_manager_widget::updating()
{
    if(m_image_layout == nullptr)
    {
        return;
    }

    const auto series_set         = m_series_set.lock();
    const auto input_model_series = m_model_series.lock();

    if(series_set && !m_selected_image_id.empty())
    {
        const bool selection_exists = std::ranges::any_of(
            *series_set,
            [this](const data::series::csptr& _series)
            {
                return std::dynamic_pointer_cast<const data::image_series>(_series)
                       && _series->get_id() == m_selected_image_id;
            });

        if(!selection_exists)
        {
            m_selected_image_id.clear();
        }
    }

    std::unordered_set<std::string> active_ids;

    const auto add_image = [this, &active_ids](const data::image_series::sptr& _image, std::string _label,
                                               std::string _date )
                           {
                               if(!_image)
                               {
                                   return;
                               }

                               const std::string id = _image->get_id();
                               if(id.empty())
                               {
                                   return;
                               }

                               active_ids.insert(id);

                               auto& state = m_series_states[id];
                               if(state.closed || m_image_cards.contains(id))
                               {
                                   return;
                               }

                               if(state.alias.empty())
                               {
                                   if(!_label.empty())
                                   {
                                       state.alias = std::move(_label);
                                   }
                                   else if(const auto& series_instance_uid = _image->get_series_instance_uid();
                                           !series_instance_uid.empty())
                                   {
                                       state.alias = series_instance_uid;
                                   }
                                   else
                                   {
                                       state.alias = "Image " + std::to_string(m_image_cards.size() + 1);
                                   }
                               }

                               const bool select_image = m_selected_image_id.empty();
                               if(select_image)
                               {
                                   m_selected_image_id = id;
                               }

                               this->add_card(id, state.alias, _date, _image);

                               if(select_image)
                               {
                                   this->async_emit(signals::IMAGE_SELECTED, id);
                                   this->async_emit(signals::IMAGE_VISIBILITY_CHANGED, id, true);
                               }
                           };

    const auto add_model = [this, &active_ids](const data::model_series::csptr& _model_series)
                           {
                               if(!_model_series)
                               {
                                   return;
                               }

                               for(const auto& reconstruction : _model_series->get_reconstruction_db())
                               {
                                   if(!reconstruction)
                                   {
                                       continue;
                                   }

                                   const std::string id = reconstruction->get_id();
                                   if(id.empty())
                                   {
                                       continue;
                                   }

                                   active_ids.insert(id);

                                   auto& state = m_series_states[id];
                                   if(state.closed || m_image_cards.contains(id))
                                   {
                                       continue;
                                   }

                                   state.alias = reconstruction->get_organ_name().empty()
                                                 ? "Mesh " + std::to_string(m_image_cards.size() + 1)
                                                 : reconstruction->get_organ_name();

                                   this->add_card(
                                       id,
                                       state.alias,
                                       _model_series->get_series_date(),
                                       nullptr,
                                       _model_series
                                   );
                               }
                           };

    if(series_set)
    {
        for(const auto& series : *series_set)
        {
            if(const auto image_series = std::dynamic_pointer_cast<data::image_series>(series))
            {
                add_image(
                    image_series,
                    image_series->get_series_description(),
                    image_series->get_series_date()
                );
            }
            else if(const auto model_series = std::dynamic_pointer_cast<data::model_series>(series))
            {
                add_model(model_series);
            }
        }
    }

    add_model(input_model_series.get_shared());

    for(auto it = m_image_cards.begin() ; it != m_image_cards.end() ; )
    {
        if(active_ids.contains(it->first))
        {
            ++it;
            continue;
        }

        const std::string id    = it->first;
        const bool was_selected = m_selected_image_id == id;
        if(was_selected)
        {
            m_selected_image_id.clear();
            this->async_emit(signals::IMAGE_VISIBILITY_CHANGED, id, false);
        }

        this->remove_card(id);
        m_series_states.erase(id);
        it = m_image_cards.begin();
    }
}

//------------------------------------------------------------------------------

void image_manager_widget::add_card(
    const std::string& _id,
    const std::string& _label,
    const std::string& _date,
    const data::image_series::sptr& _image_series,
    const data::model_series::csptr& _model_series
)
{
    auto* card_widget = new QFrame(m_cards_container);
    card_widget->setProperty("sight_card_id", QString::fromStdString(_id));
    card_widget->setProperty("sight_card_type", QStringLiteral("image_card"));
    card_widget->setMinimumHeight(180);
    card_widget->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    card_widget->setFrameShape(QFrame::StyledPanel);
    card_widget->setFrameShadow(QFrame::Raised);

    auto* card_layout = new QVBoxLayout(card_widget);
    card_layout->setContentsMargins(8, 8, 8, 8);

    auto* close_button    = new QPushButton(card_widget);
    const auto close_icon = core::runtime::get_resource_file_path("sight::module::ui::icons/cross.svg");
    close_button->setIcon(QIcon(QString::fromStdString(close_icon.string())));
    close_button->setIconSize(QSize(16, 16));
    close_button->setFixedSize(24, 24);
    close_button->setToolTip("Close");

    auto* controls_layout = new QHBoxLayout();
    controls_layout->setContentsMargins(0, 0, 0, 0);
    controls_layout->setSpacing(16);
    controls_layout->addWidget(close_button, 0, Qt::AlignVCenter);
    controls_layout->addStretch();
    card_layout->addLayout(controls_layout);

    image_card card;
    card.widget = card_widget;

    QVBoxLayout* details_layout = nullptr;
    QPushButton* visibility     = nullptr;
    auto path                   = core::runtime::get_module_resource_path("sight::module::ui::icons");

    if(_image_series || _model_series)
    {
        auto* content_widget = new QWidget(card_widget);
        auto* content_layout = new QHBoxLayout(content_widget);
        content_layout->setContentsMargins(0, 0, 0, 0);
        content_layout->setSpacing(12);
        card_layout->addWidget(content_widget);

        auto* thumbnail_host = new QWidget(content_widget);
        thumbnail_host->setFixedSize(
            static_cast<int>(m_thumbnail_width),
            static_cast<int>(m_thumbnail_height)
        );
        content_layout->addWidget(thumbnail_host, 0, Qt::AlignTop);

        auto* details_widget = new QWidget(content_widget);
        details_layout = new QVBoxLayout(details_widget);
        details_layout->setContentsMargins(0, 0, 0, 0);
        details_layout->setSpacing(6);
        content_layout->addWidget(details_widget, 1, Qt::AlignTop);

        card.thumbnail_service_id = this->get_id() + "_thumbnail_" + _id;
        const auto thumbnail_container = sight::ui::qt::container::widget::make();
        thumbnail_container->set_qt_container(thumbnail_host);
        card.thumbnail_container = thumbnail_container;
        sight::ui::registry::register_sid_container(card.thumbnail_service_id, card.thumbnail_container);

        auto* comparison_side_by_side = new QPushButton(card_widget);
        comparison_side_by_side->setIcon(QIcon(QString::fromStdString((path / "comparison.svg").string())));
        comparison_side_by_side->setIconSize(QSize(24, 24));
        const bool is_model = static_cast<bool>(_model_series);
        sight::ui::qt::name_part(*comparison_side_by_side, is_model ? "model_comparison" : "image_comparison");
        comparison_side_by_side->setProperty(
            "sight_card_field",
            is_model ? QStringLiteral("model_comparison") : QStringLiteral("image_comparison")
        );
        comparison_side_by_side->setToolTip(
            is_model ? QString("Compare this mesh in the 3D scene.")
                     : QString("Compare this image with others.")
        );
        comparison_side_by_side->setCheckable(true);
        comparison_side_by_side->setChecked(
            std::ranges::any_of(
                m_comparison_items,
                [&_id, is_model](const comparison_item& _item)
            {
                return _item.id == _id && _item.is_model == is_model;
            })
        );
        controls_layout->addWidget(comparison_side_by_side, 0, Qt::AlignVCenter);

        visibility = new QPushButton(card_widget);
        visibility->setIcon(QIcon(QString::fromStdString((path / "show.svg").string())));
        visibility->setIconSize(QSize(24, 24));
        visibility->setCheckable(true);
        controls_layout->addWidget(visibility, 0, Qt::AlignVCenter);

        QObject::connect(
            comparison_side_by_side,
            &QPushButton::toggled,
            this,
            [this, comparison_side_by_side, _id, is_model](bool _checked)
            {
                if(_checked)
                {
                    if(m_comparison_items.size() >= 2)
                    {
                        const QSignalBlocker blocker(comparison_side_by_side);
                        comparison_side_by_side->setChecked(false);
                        SIGHT_WARN("You can only compare up to 2 items at a time.");
                        return;
                    }

                    comparison_item item {.id = _id, .is_model = is_model};
                    m_comparison_items.push_back(std::move(item));
                }
                else
                {
                    this->deactivate_comparison();
                    std::erase_if(
                        m_comparison_items,
                        [&_id, is_model](const comparison_item& _item)
                    {
                        return _item.id == _id && _item.is_model == is_model;
                    });
                }

                if(m_comparison_items.size() == 2)
                {
                    this->show_side_by_side_comparison();
                }
            });
        try
        {
            card.thumbnail_service = sight::service::add(
                "sight::module::ui::qt::image::thumbnail_widget",
                card.thumbnail_service_id
            );
            if(_image_series)
            {
                card.thumbnail_service->set_input(_image_series, "image_series");
            }
            else
            {
                card.thumbnail_service->set_input(_model_series, "model_series");
            }

            service::config_t thumbnail_config;
            thumbnail_config.put("config.<xmlattr>.width", m_thumbnail_width);
            thumbnail_config.put("config.<xmlattr>.height", m_thumbnail_height);
            thumbnail_config.put("config.<xmlattr>.orientation", "vertical");
            thumbnail_config.put("config.<xmlattr>.color", m_thumbnail_color);
            thumbnail_config.put("config.<xmlattr>.max", 1);
            if(_model_series)
            {
                thumbnail_config.put("config.<xmlattr>.reconstructionId", _id);
            }

            card.thumbnail_service->configure(thumbnail_config);
            card.thumbnail_service->start().get();
        }
        catch(...)
        {
            if(card.thumbnail_service)
            {
                card.thumbnail_service->stop().get();
                sight::service::remove(card.thumbnail_service);
            }

            sight::ui::registry::unregister_sid_container(card.thumbnail_service_id);
            card.thumbnail_container->destroy_container();
            delete card_widget;
            throw;
        }
    }

    auto* alias_row = new QHBoxLayout();
    alias_row->setContentsMargins(0, 0, 0, 0);
    alias_row->setSpacing(3);

    if(_image_series)
    {
        visibility->setProperty("sight_card_field", QStringLiteral("image_visibility"));
        card.image_visibility = visibility;
        visibility->setChecked(m_selected_image_id == _id);
        visibility->setToolTip(QString("Display this image in the scenes."));
        m_image_selection_group->addButton(visibility);

        QObject::connect(
            visibility,
            &QPushButton::toggled,
            this,
            [this, _id](bool _visible)
            {
                if(_visible)
                {
                    m_selected_image_id = _id;
                    this->async_emit(signals::IMAGE_SELECTED, _id);
                    this->async_emit(signals::IMAGE_VISIBILITY_CHANGED, _id, true);
                }
                else
                {
                    const bool was_selected = m_selected_image_id == _id;
                    this->async_emit(signals::IMAGE_VISIBILITY_CHANGED, _id, false);
                    if(was_selected)
                    {
                        m_selected_image_id.clear();
                        for(const auto& [other_id, other_card] : m_image_cards)
                        {
                            if(other_id == _id || !other_card.widget)
                            {
                                continue;
                            }

                            auto* checkbox = other_card.image_visibility.data();
                            if(checkbox != nullptr && checkbox->isChecked())
                            {
                                m_selected_image_id = other_id;
                                this->async_emit(signals::IMAGE_SELECTED, other_id);
                                this->async_emit(signals::IMAGE_VISIBILITY_CHANGED, other_id, true);
                                break;
                            }
                        }
                    }
                }
            });
    }

    if(_model_series)
    {
        visibility->setProperty("sight_card_field", QStringLiteral("model_visibility"));
        visibility->setToolTip(QString("Display this mesh in the scene."));

        const auto& reconstructions = _model_series->get_reconstruction_db();
        const auto reconstruction   = std::ranges::find_if(
            reconstructions,
            [&_id](const data::reconstruction::csptr& _reconstruction)
            {
                return _reconstruction && _reconstruction->get_id() == _id;
            });
        visibility->setCheckable(true);
        visibility->setChecked(reconstruction != reconstructions.cend() && (*reconstruction)->get_is_visible());
        QObject::connect(
            visibility,
            &QPushButton::toggled,
            this,
            [this, _id](bool _visible)
            {
                this->async_emit(signals::MODEL_SELECTED, _id, _visible);
            });
    }

    auto* alias = new QLineEdit(QString::fromStdString(_label), card_widget);
    alias->setProperty("sight_card_field", QStringLiteral("true"));
    alias->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    alias->setCursorPosition(0);
    alias->setToolTip(QString("Rename this item"));
    alias->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    const int field_height = alias->sizeHint().height();
    alias->setFixedHeight(field_height);
    alias_row->addWidget(alias, 1);

    QObject::connect(
        alias,
        &QLineEdit::textEdited,
        this,
        [this, _id](const QString& _text)
        {
            if(const auto state = m_series_states.find(_id); state != m_series_states.end())
            {
                state->second.alias = _text.toStdString();
            }
        });

    const auto add_label = [card_widget, details_layout, card_layout, field_height](const std::string& _text)
                           {
                               auto* field = new QFrame(card_widget);
                               field->setProperty("sight_card_field", QStringLiteral("true"));
                               field->setFrameShape(QFrame::NoFrame);
                               field->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
                               field->setFixedHeight(field_height);

                               auto* field_layout = new QHBoxLayout(field);
                               field_layout->setContentsMargins(0, 0, 0, 0);

                               auto* label = new QLabel(QString::fromStdString(_text), field);
                               label->setStyleSheet("QLabel { padding: 0px; }");
                               label->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
                               label->setWordWrap(false);
                               label->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
                               field_layout->addWidget(label);

                               (details_layout != nullptr ? details_layout : card_layout)->addWidget(field);
                           };

    if(details_layout != nullptr)
    {
        details_layout->addLayout(alias_row);
    }
    else
    {
        card_layout->addLayout(alias_row);
    }

    if(_image_series)
    {
        const std::string modality   = _image_series->get_modality_string();
        const std::string extension  = image_extension(*_image_series);
        const std::string dimensions = image_dimensions(*_image_series);
        const std::string date       = format_date(_date);

        const std::string image_info = modality + (extension.empty() ? "" : " " + extension) + " - " + dimensions;
        add_label(image_info);
        add_label(date);
    }
    else
    {
        std::string mesh_info = "Mesh";
        if(_model_series)
        {
            const auto extension = mesh_extension(*_model_series);
            if(!extension.empty())
            {
                mesh_info += " " + extension;
            }

            for(const auto& reconstruction : _model_series->get_reconstruction_db())
            {
                if(reconstruction && reconstruction->get_id() == _id && reconstruction->get_mesh())
                {
                    const auto mesh = reconstruction->get_mesh();
                    mesh_info += " - " + std::to_string(mesh->num_points()) + " points, "
                                 + std::to_string(mesh->num_cells()) + " cells";
                    break;
                }
            }
        }

        add_label(mesh_info);

        const std::string date = format_date(_date);
        if(!date.empty())
        {
            add_label(date);
        }
    }

    QObject::connect(
        close_button,
        &QPushButton::clicked,
        this,
        [this, _id, is_image = _image_series != nullptr, is_model_series = _model_series != nullptr]
        {
            m_series_states.at(_id).closed = true;
            std::string next_image_id;

            if(is_image && m_selected_image_id == _id)
            {
                m_selected_image_id.clear();
                this->async_emit(signals::IMAGE_VISIBILITY_CHANGED, _id, false);

                for(const auto& [other_id, other_card] : m_image_cards)
                {
                    if(other_id != _id && other_card.widget)
                    {
                        if(auto* checkbox = other_card.image_visibility.data(); checkbox != nullptr)
                        {
                            const QSignalBlocker blocker(checkbox);
                            checkbox->setChecked(true);
                            next_image_id       = other_id;
                            m_selected_image_id = other_id;
                            break;
                        }
                    }
                }
            }

            this->remove_card(_id);

            if(is_image)
            {
                this->async_emit(signals::IMAGE_REMOVED, _id);
                if(!next_image_id.empty())
                {
                    this->async_emit(signals::IMAGE_SELECTED, next_image_id);
                    this->async_emit(signals::IMAGE_VISIBILITY_CHANGED, next_image_id, true);
                }
            }
            else if(is_model_series)
            {
                this->async_emit(signals::MODEL_REMOVED, _id);
            }
        });

    m_image_layout->addWidget(card_widget);
    m_image_cards.emplace(_id, std::move(card));
}

//------------------------------------------------------------------------------

void image_manager_widget::remove_card(const std::string& _id)
{
    const bool is_comparison_item = std::ranges::any_of(
        m_comparison_items,
        [&_id](const comparison_item& _item)
        {
            return _item.id == _id;
        });

    if(is_comparison_item)
    {
        this->deactivate_comparison();
        std::erase_if(m_comparison_items, [&_id](const comparison_item& _item){return _item.id == _id;});
    }

    auto node = m_image_cards.extract(_id);
    if(node.empty())
    {
        return;
    }

    auto& card = node.mapped();
    if(card.thumbnail_service)
    {
        card.thumbnail_service->stop().get();
        sight::ui::registry::unregister_sid_container(card.thumbnail_service_id);
        sight::service::remove(card.thumbnail_service);
        card.thumbnail_service.reset();
    }

    if(card.thumbnail_container)
    {
        card.thumbnail_container->destroy_container();
        card.thumbnail_container.reset();
    }

    if(card.widget != nullptr)
    {
        m_image_layout->removeWidget(card.widget);
        card.widget->deleteLater();
    }
}

//------------------------------------------------------------------------------

void image_manager_widget::deactivate_comparison()
{
    this->set_registration_images(nullptr, nullptr);
    if(m_comparison_active)
    {
        for(const auto& item : m_comparison_items)
        {
            if(item.is_model)
            {
                continue;
            }

            this->async_emit(
                &item
                == &m_comparison_items.front() ? signals::COMPARISON_LEFT_SELECTED : signals::COMPARISON_RIGHT_SELECTED,
                item.id,
                false
            );
        }

        m_comparison_active = false;
        this->async_emit(signals::COMPARISON_DEACTIVATED);
    }

    m_comparison_left_model.reset();
    m_comparison_right_model.reset();
}

//------------------------------------------------------------------------------

void image_manager_widget::show_side_by_side_comparison()
{
    if(m_comparison_items.size() != 2)
    {
        SIGHT_WARN("Select two items before displaying a comparison.");
        return;
    }

    const auto series = m_series_set.const_lock();
    if(!series)
    {
        return;
    }

    const auto find_reconstruction = [](const data::model_series& _model,
                                        const std::string& _id) -> data::reconstruction::sptr
                                     {
                                         for(const auto& reconstruction : _model.get_reconstruction_db())
                                         {
                                             if(reconstruction && reconstruction->get_id() == _id)
                                             {
                                                 return reconstruction;
                                             }
                                         }

                                         return nullptr;
                                     };
    const auto input_model_series = m_model_series.lock();
    const auto image_order        = m_image_order.const_lock();
    const bool reverse_order      = image_order && image_order->value();
    std::vector<data::image_series::sptr> comparison_images(2);
    std::vector<data::model_series::sptr> comparison_models(2);
    for(std::size_t i = 0 ; i < m_comparison_items.size() ; ++i)
    {
        const auto& selected_item = m_comparison_items[i];
        const auto display_index  = reverse_order ? 1 - i : i;
        if(selected_item.is_model)
        {
            data::reconstruction::sptr selected_reconstruction;
            for(const auto& series_item : *series)
            {
                const auto model = std::dynamic_pointer_cast<data::model_series>(series_item);
                if(model)
                {
                    selected_reconstruction = find_reconstruction(*model, selected_item.id);
                    if(selected_reconstruction)
                    {
                        break;
                    }
                }
            }

            if(!selected_reconstruction && input_model_series)
            {
                selected_reconstruction = find_reconstruction(*input_model_series, selected_item.id);
            }

            if(!selected_reconstruction)
            {
                SIGHT_WARN("The 3D comparison selection no longer contains the selected mesh.");
                return;
            }

            auto comparison_reconstruction = std::make_shared<data::reconstruction>();
            comparison_reconstruction->set_mesh(selected_reconstruction->get_mesh());
            comparison_reconstruction->set_material(selected_reconstruction->get_material());
            comparison_reconstruction->set_organ_name(selected_reconstruction->get_organ_name());
            comparison_reconstruction->set_structure_type(selected_reconstruction->get_structure_type());
            if(const auto label = selected_reconstruction->get_label())
            {
                comparison_reconstruction->set_label(*label);
            }

            comparison_reconstruction->set_is_visible(true);
            comparison_models[display_index] = std::make_shared<data::model_series>();
            comparison_models[display_index]->set_reconstruction_db({comparison_reconstruction});
        }
        else
        {
            data::image_series::sptr selected_image;
            for(const auto& series_item : *series)
            {
                auto image = std::dynamic_pointer_cast<data::image_series>(series_item);
                if(image && image->get_id() == selected_item.id)
                {
                    selected_image = std::move(image);
                    break;
                }
            }

            if(!selected_image)
            {
                SIGHT_WARN("The 3D comparison selection no longer contains the selected image.");
                return;
            }

            comparison_images[display_index] = std::move(selected_image);
        }
    }

    const bool contains_model = m_comparison_items[0].is_model || m_comparison_items[1].is_model;
    this->set_registration_images(
        contains_model ? nullptr : comparison_images[0],
        contains_model ? nullptr : comparison_images[1]
    );
    if(contains_model)
    {
        m_comparison_left_model  = comparison_models[0];
        m_comparison_right_model = comparison_models[1];

        for(std::size_t i = 0 ; i < m_comparison_items.size() ; ++i)
        {
            const auto display_index = reverse_order ? 1 - i : i;
            const auto signal        = display_index == 0 ? signals::COMPARISON_LEFT_SELECTED
                                                          : signals::COMPARISON_RIGHT_SELECTED;
            const auto& item = m_comparison_items[i];
            if(item.is_model)
            {
                for(const auto& series_item : *series)
                {
                    if(const auto image = std::dynamic_pointer_cast<data::image_series>(series_item); image)
                    {
                        this->async_emit(signal, image->get_id(), false);
                    }
                }
            }
            else
            {
                this->async_emit(signal, item.id, true);
            }
        }

        m_comparison_active = true;
        this->async_emit(signals::COMPARISON_SIDE_BY_SIDE_MODEL_SERIES_VALIDATED);
        return;
    }

    this->async_emit(signals::COMPARISON_SIDE_BY_SIDE_VALIDATED);
    if(!m_comparison_active)
    {
        m_comparison_active = true;
        this->async_emit(signals::COMPARISON_REQUESTED);
    }

    for(std::size_t i = 0 ; i < m_comparison_items.size() ; ++i)
    {
        const auto display_index = reverse_order ? 1 - i : i;
        const auto signal        = display_index == 0 ? signals::COMPARISON_LEFT_SELECTED
                                                      : signals::COMPARISON_RIGHT_SELECTED;
        this->async_emit(signal, m_comparison_items[i].id, true);
    }
}

//------------------------------------------------------------------------------

void image_manager_widget::update_comparison_order()
{
    if(m_comparison_items.size() == 2)
    {
        this->show_side_by_side_comparison();
    }
}

//------------------------------------------------------------------------------

void image_manager_widget::show_registration_background()
{
    m_registration_complete = true;
    this->update_comparison_mode();
    this->update_registration_readiness();
    const auto background = m_registration_background_image.const_lock().get_shared();
    if(!background || m_selected_image_id == background->get_id())
    {
        return;
    }

    const auto& id    = background->get_id();
    const auto button = m_image_cards.at(id).image_visibility;
    if(button->isChecked())
    {
        m_selected_image_id = id;
        this->async_emit(signals::IMAGE_SELECTED, id);
        this->async_emit(signals::IMAGE_VISIBILITY_CHANGED, id, true);
    }
    else
    {
        button->setChecked(true);
    }
}

//------------------------------------------------------------------------------

void image_manager_widget::update_comparison_mode()
{
    const auto reference    = m_registration_background_image.const_lock();
    bool reference_selected = false;
    bool reference_on_left  = true;
    if(reference && m_comparison_items.size() == 2)
    {
        const std::size_t left = m_image_order.const_lock()->value() ? 1 : 0;
        reference_on_left  = m_comparison_items[left].id == reference->get_id();
        reference_selected = reference_on_left || m_comparison_items[1 - left].id == reference->get_id();
    }

    const bool show_result = m_registration_complete && reference_selected;
    const bool overlay     = m_overlay_mode && show_result;
    this->async_emit(signals::COMPARISON_OVERLAY_VISIBLE, show_result);
    this->async_emit(signals::COMPARISON_LEFT_PANE_VISIBLE, !overlay || reference_on_left);
    this->async_emit(signals::COMPARISON_RIGHT_PANE_VISIBLE, !overlay || !reference_on_left);
    const bool has_pair = reference && m_registration_foreground_image.const_lock();
    this->async_emit(signals::REGISTRATION_EDITING_AVAILABLE, has_pair && !m_registration_complete);
    this->async_emit(signals::REGISTRATION_RESET_AVAILABLE, m_registration_complete);
}

//------------------------------------------------------------------------------

void image_manager_widget::reset_registration()
{
    m_registration_complete  = false;
    m_registration_requested = false;
    if(m_comparison_items.size() == 2)
    {
        this->show_side_by_side_comparison();
    }
    else
    {
        this->set_registration_images(nullptr, nullptr);
    }

    this->update_comparison_mode();
    this->update_registration_readiness();
}

//------------------------------------------------------------------------------

void image_manager_widget::set_registration_images(
    const data::image_series::sptr& _reference,
    const data::image_series::sptr& _moving
)
{
    // Keep the registered result associated with its original pair until an explicit reset.
    if(m_registration_complete)
    {
        this->update_comparison_mode();
        return;
    }

    if(m_registration_background_image.const_lock().get_shared() == _reference
       && m_registration_foreground_image.const_lock().get_shared() == _moving)
    {
        return;
    }

    m_registration_connections.disconnect();
    m_registration_requested = false;
    if(const auto edit_image_id = m_registration_edit_image_id.lock(); edit_image_id)
    {
        edit_image_id->value().clear();
        edit_image_id->async_emit(data::signals::MODIFIED);
    }

    m_registration_background_image = _reference;
    m_registration_foreground_image = _moving;
    for(const auto& image : {_reference, _moving})
    {
        if(!image)
        {
            continue;
        }

        {
            data::mt::locked_ptr locked(image);
            const auto fiducials = image->get_fiducials();
            const auto group     = fiducials->get_fiducial_set_and_index(m_registration_group);
            if(!group)
            {
                fiducials->add_group(m_registration_group, {0.4F, 0.8F, 0.3F, 1.F}, m_registration_fiducial_size);
                image->async_emit(data::has_fiducials::signals::GROUP_ADDED, m_registration_group);
            }
            else if(fiducials->get_size(group->second) != m_registration_fiducial_size)
            {
                fiducials->set_size(group->second, m_registration_fiducial_size);
                image->async_emit(data::has_fiducials::signals::GROUP_MODIFIED, m_registration_group);
            }
        }

        for(const auto& signal : {data::signals::MODIFIED, data::has_fiducials::signals::POINT_ADDED,
                                  data::has_fiducials::signals::POINT_REMOVED,
                                  data::has_fiducials::signals::POINT_INSERTED,
                                  data::has_fiducials::signals::POINT_MODIFIED,
                                  data::has_fiducials::signals::GROUP_REMOVED,
                                  data::has_fiducials::signals::GROUP_RENAMED
            })
        {
            const auto& slot = signal == data::signals::MODIFIED ? slots::UPDATE_REGISTRATION_READINESS
                                                                 : slots::REGISTRATION_POINTS_CHANGED;
            m_registration_connections.connect(image, signal, this->get_sptr(), slot);
        }
    }

    if(const auto visible = m_registration_overlay_visible.lock(); visible)
    {
        visible->set_value(_reference && _moving);
        visible->async_emit(data::signals::MODIFIED);
    }

    this->async_emit(signals::REGISTRATION_IMAGES_CHANGED);
    this->update_comparison_mode();
    this->update_registration_readiness();
}

//------------------------------------------------------------------------------

void image_manager_widget::reset_registration_fiducials(bool _reference)
{
    {
        const auto image = _reference ? m_registration_background_image.lock() : m_registration_foreground_image.lock();
        if(!image)
        {
            return;
        }

        const auto fiducials = image->get_fiducials();
        auto count           = fiducials->get_number_of_points_in_group(m_registration_group).value_or(0);
        while(count > 0)
        {
            fiducials->remove_point(m_registration_group, --count);
            image->async_emit(data::has_fiducials::signals::POINT_REMOVED, m_registration_group, count);
        }
    }

    this->update_registration_readiness();
}

//------------------------------------------------------------------------------

void image_manager_widget::set_registration_edit_image(bool _reference, bool _enabled)
{
    if(!_reference && _enabled)
    {
        const auto reference = m_registration_background_image.const_lock();
        if(!reference
           || reference->get_fiducials()->get_number_of_points_in_group(m_registration_group).value_or(0) < 3)
        {
            return;
        }
    }

    const auto image = _reference ? m_registration_background_image.const_lock().get_shared()
                                  : m_registration_foreground_image.const_lock().get_shared();
    const auto edit_image_id = m_registration_edit_image_id.lock();
    if(!edit_image_id)
    {
        return;
    }

    if(_enabled && image)
    {
        edit_image_id->value() = image->get_id();
        edit_image_id->async_emit(data::signals::MODIFIED);
    }
    else if(!_enabled && image && edit_image_id->value() == image->get_id())
    {
        edit_image_id->value().clear();
        edit_image_id->async_emit(data::signals::MODIFIED);
    }
}

//------------------------------------------------------------------------------

void image_manager_widget::update_registration_readiness()
{
    const auto background = m_registration_background_image.const_lock();
    const auto foreground = m_registration_foreground_image.const_lock();
    const auto update_count = [this](const auto& _image, auto& _count)
                              {
                                  if(const auto count = _count.lock(); count)
                                  {
                                      const auto value = static_cast<std::int64_t>(
                                          _image ? _image->get_fiducials()->get_number_of_points_in_group(
                                              m_registration_group
                                          ).value_or(0) : 0
                                      );
                                      if(count->value() != value)
                                      {
                                          count->value() = value;
                                          count->async_emit(data::signals::MODIFIED);
                                      }
                                  }
                              };
    update_count(background, m_registration_reference_count);
    update_count(foreground, m_registration_moving_count);

    const bool has_pair   = background && foreground;
    bool moving_available = false;
    if(has_pair && !m_registration_complete)
    {
        moving_available =
            background->get_fiducials()->get_number_of_points_in_group(m_registration_group).value_or(0) >= 3;
    }

    this->async_emit(moving_available ? signals::MOVING_FIDUCIALS_AVAILABLE : signals::MOVING_FIDUCIALS_UNAVAILABLE);
    bool ready = false;
    if(has_pair)
    {
        const auto reference = data::helper::fiducials_series::points_in_group(
            *background->get_fiducials(),
            m_registration_group
        );
        const auto moving = data::helper::fiducials_series::points_in_group(
            *foreground->get_fiducials(),
            m_registration_group
        );
        ready = reference && moving && reference->size() >= 3 && reference->size() == moving->size()
                && std::ranges::all_of(*reference, [&](const auto& _point){return moving->contains(_point.first);});
    }

    ready = ready && !m_registration_requested;
    if(m_registration_ready != ready)
    {
        m_registration_ready = ready;
        this->async_emit(ready ? signals::COMPARISON_OVERLAY_REQUESTED : signals::REGISTRATION_INVALIDATED);
    }
}

//------------------------------------------------------------------------------

void image_manager_widget::clear_cards()
{
    while(!m_image_cards.empty())
    {
        this->remove_card(m_image_cards.begin()->first);
    }

    m_comparison_items.clear();
    m_comparison_left_model.reset();
    m_comparison_right_model.reset();
    m_registration_background_image.reset();
    m_registration_foreground_image.reset();
}

//------------------------------------------------------------------------------

void image_manager_widget::stopping()
{
    this->clear_cards();
    m_series_states.clear();
    m_selected_image_id.clear();
    m_image_selection_group = nullptr;
    this->destroy();
}

//------------------------------------------------------------------------------

} // namespace sight::module::ui::qt::series
