/************************************************************************
 *
 * Copyright (C) 2024-2026 IRCAD France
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

#include "settings.hpp"

#include <core/location/single_file.hpp>
#include <core/location/single_folder.hpp>
#include <core/runtime/path.hpp>

#include <data/boolean.hpp>
#include <data/color.hpp>
#include <data/dvec2.hpp>
#include <data/dvec3.hpp>
#include <data/integer.hpp>
#include <data/ivec2.hpp>
#include <data/ivec3.hpp>
#include <data/real.hpp>
#include <data/string.hpp>

#include <ui/__/dialog/location.hpp>
#include <ui/qt/container/widget.hpp>
#include <ui/qt/naming.hpp>
#include <ui/qt/widget/non_linear_slider.hpp>

#include <boost/tokenizer.hpp>

#include <QAbstractButton>
#include <QApplication>
#include <QButtonGroup>
#include <QColorDialog>
#include <QEvent>
#include <QFormLayout>
#include <QGraphicsColorizeEffect>
#include <QGroupBox>
#include <QLineEdit>
#include <QScopedValueRollback>
#include <QScrollArea>
#include <QScrollBar>
#include <QSpinBox>
#include <QString>
#include <QStyle>
#include <QToolButton>
#include <QVariantMap>

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <limits>
#include <string>
#include <string_view>
#include <utility>

namespace sight::module::ui::qt
{

//-----------------------------------------------------------------------------

/// The uid of an object as the XML names it: a configuration launched with an instance number prefixes its objects
/// with `<configuration>-<number>-` (`activity-0-mode`, `app::home-4-mode`).
static std::string xml_uid(std::string_view _uid)
{
    for(std::size_t dash = _uid.find('-') ; dash != std::string_view::npos ; dash = _uid.find('-', dash + 1))
    {
        const std::size_t digits_end = _uid.find_first_not_of("0123456789", dash + 1);
        if(digits_end > dash + 1 && digits_end != std::string_view::npos && _uid[digits_end] == '-'
           && digits_end + 1 < _uid.size())
        {
            return std::string(_uid.substr(digits_end + 1));
        }
    }

    return std::string(_uid);
}

/// The key of an item, as GUI test locators name it: its `key`, else the map entry it edits (`data="${map}.entry"`,
/// resolved as `map.entry`), else the XML uid of the object.
static std::string item_key(const service::config_t& _item, const sight::data::object& _object)
{
    if(const auto key = _item.get_optional<std::string>("<xmlattr>.key"); key.has_value())
    {
        return *key;
    }

    const std::string data = _item.get<std::string>("<xmlattr>.data", "");
    if(const auto entry = data.rfind('.'); entry != std::string::npos)
    {
        return data.substr(entry + 1);
    }

    return xml_uid(_object.get_id());
}

// Use border around buttons, when selection is made using joysticks.
static constexpr std::string_view S_BUTTON_WITHOUT_BORDER = "border : 1px solid transparent;";
static constexpr std::string_view S_BUTTON_WITH_BORDER    = "border : 1px solid white;";

//------------------------------------------------------------------------------

/// An item is enabled when both its "enabled" attribute and its dependency allow it (unset means allowed); its
/// label and reset button follow, the reset button staying disabled while the item is read-only.
static void apply_item_enabled(QWidget* _box)
{
    using qt_property = settings::qt_property;
    const auto allows = [_box](const char* _name)
                        {
                            const auto value = _box->property(_name);
                            return !value.isValid() || value.toBool();
                        };
    const bool enabled = allows(qt_property::s_item_enabled) && allows(qt_property::s_depends_enabled);

    _box->setEnabled(enabled);
    if(auto* label = _box->property(qt_property::s_label).value<QWidget*>())
    {
        label->setEnabled(enabled);
    }

    if(auto* reset = _box->property("reset_button").value<QPushButton*>())
    {
        reset->setEnabled(enabled && !_box->property(qt_property::s_read_only).toBool());
    }
}

//------------------------------------------------------------------------------

static void set_depends_enabled(QWidget* _box, bool _enabled)
{
    _box->setProperty(settings::qt_property::s_depends_enabled, _enabled);
    apply_item_enabled(_box);
}

//------------------------------------------------------------------------------

/// Checks only _selected in the group, or no button when it is null or hidden, without emitting a selection.
/// Returns whether a button is checked.
static bool select_button(QButtonGroup* _group, QAbstractButton* _selected, bool _joystick)
{
    if(_selected != nullptr && _selected->isHidden())
    {
        _selected = nullptr;
    }

    // An exclusive group cannot uncheck its last checked button
    _group->setExclusive(false);
    for(auto* button : _group->buttons())
    {
        button->setChecked(button == _selected);
        if(_joystick)
        {
            const auto style = button == _selected ? S_BUTTON_WITH_BORDER : S_BUTTON_WITHOUT_BORDER;
            button->setStyleSheet(QString::fromLatin1(style.data(), static_cast<qsizetype>(style.size())));
        }
    }

    _group->setExclusive(true);
    return _selected != nullptr;
}

//------------------------------------------------------------------------------

inline static void set_minimum_size(QWidget* _widget, const settings::param_widget& _params)
{
    if(_params.min_width.has_value())
    {
        _widget->setMinimumWidth(std::max(_widget->minimumWidth(), *_params.min_width));
    }

    if(_params.min_height.has_value())
    {
        _widget->setMinimumHeight(std::max(_widget->minimumHeight(), *_params.min_height));
    }
}

//------------------------------------------------------------------------------

/// Restore optional enum icons by stored value after creating or rebuilding a combobox.
inline static void apply_combobox_icons(QComboBox* _combobox)
{
    const auto icons = _combobox->property("sight_enum_icons").toMap();
    if(icons.isEmpty())
    {
        return;
    }

    for(int index = 0 ; index < _combobox->count() ; ++index)
    {
        const auto value = _combobox->itemData(index);
        const auto key   = value.isValid() ? value.toString() : _combobox->itemText(index);
        _combobox->setItemIcon(index, icons.value(key).value<QIcon>());
    }
}

//-----------------------------------------------------------------------------

settings::settings() noexcept
{
    new_slot("apply_enabled", &settings::apply_enabled, this);
}

//-----------------------------------------------------------------------------

void settings::configuring()
{
    this->initialize();

    // A real slider moves by steps of 10^-decimals over [0, INT_MAX]: 10 decimals cannot cover a range of 1.
    for(const auto& [element, item] : this->get_config())
    {
        const auto decimals = element == "item" ? item.get_optional<int>("<xmlattr>.decimals") : boost::none;
        if(!decimals)
        {
            continue;
        }

        const bool slider = item.get<std::string>("<xmlattr>.widget", "") == "slider";
        const int maximum = slider ? std::numeric_limits<int>::digits10 : std::numeric_limits<int>::max();
        SIGHT_THROW_IF(
            get_id() << ": the decimals of " << std::quoted(item.get<std::string>("<xmlattr>.key", ""))
            << " must be between 0 and " << maximum << ", not " << *decimals,
            *decimals != std::clamp(*decimals, 0, maximum)
        );
    }
}

//-----------------------------------------------------------------------------

void settings::starting()
{
    this->block_signals(true);
    this->create();

    const std::set<std::string> is_text_widget {
        "text", "file", "dir", "file_read", "file_write", "dir_write", "dir_read"
    };

    // The containing view names the service container (ui::detail::registry::view::manage()).
    auto qt_container = std::dynamic_pointer_cast<sight::ui::qt::container::widget>(this->get_container());

    QScrollArea* scroll_area = nullptr;

    service::config_t config = this->get_config();

    const auto& item_cfg  = config;
    const auto config_cfg = config.get_child_optional("config");
    const bool scrollable = config_cfg && config_cfg->get<bool>("<xmlattr>.scrollable", false);
    const auto spacing    = config_cfg ? config_cfg->get_optional<int>("<xmlattr>.spacing") : boost::optional<int> {};

    auto* layout = new QFormLayout;
    layout->setAlignment(Qt::AlignCenter);
    layout->setFormAlignment(Qt::AlignCenter);
    layout->setLabelAlignment(Qt::AlignVCenter | Qt::AlignLeft);
    layout->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);

    if(spacing)
    {
        layout->setVerticalSpacing(*spacing);
    }

    if(scrollable)
    {
        scroll_area = new QScrollArea(qt_container->get_qt_container()->parentWidget());
        scroll_area->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        scroll_area->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
        auto* const viewport = new QWidget(qt_container->get_qt_container());
        viewport->setLayout(layout);
        scroll_area->setWidgetResizable(true);
        scroll_area->setWidget(viewport);
    }

    // We don't support having multiple properties with the same key (this isn't a good idea any way).
    // This set keeps tracks of the ones we add, and triggers and assert if it already exists.
    [[maybe_unused]] std::set<std::string> keys;

    // Indexed like the "item.*" data: the key and the form row of each item.
    std::vector<std::string> item_keys;
    std::vector<QLayout*> item_rows;

    // Indexed like the "item.item.*" data, i.e. by the rank of the nested <item> tag in the whole configuration:
    // the button and the item index of each buttonBar button, nothing for other nested tags.
    struct bar_button
    {
        QToolButton* button;
        std::size_t item;
    };
    std::vector<std::optional<bar_button> > bar_buttons;

    // Create widgets
    for(std::size_t data_index = 0 ; const auto& param : boost::make_iterator_range(item_cfg.equal_range("item")))
    {
        const service::config_t& cfg = param.second;

        const auto orientation = cfg.get<std::string>("<xmlattr>.orientation", "horizontal") == "horizontal"
                                 ? Qt::Horizontal
                                 : Qt::Vertical;

        const auto param_box_direction = orientation
                                         == Qt::Vertical ? QBoxLayout::TopToBottom : QBoxLayout::LeftToRight;

        param_widget widget
        {
            .name         = cfg.get<std::string>("<xmlattr>.name"),
            .reset_button = cfg.get<bool>("<xmlattr>.reset", true),
            .hide_min_max = cfg.get<bool>("<xmlattr>.hide_min_max", false),
            .min_width    = cfg.get_optional<int>("<xmlattr>.min_width"),
            .min_height   = cfg.get_optional<int>("<xmlattr>.min_height"),
            .use_index    = cfg.get<bool>("<xmlattr>.use_index", true)
        };

        widget.data_index = data_index++;

        const std::string type =
            [&, this]()
            {
                sight::data::mt::locked_ptr<const sight::data::object> lock;
                sight::data::object::csptr obj;
                lock       = m_settings[widget.data_index].const_lock();
                obj        = lock.get_shared();
                widget.key = item_key(cfg, *obj);

                auto serializable_data = std::dynamic_pointer_cast<const sight::data::string_serializable>(obj);
                widget.default_value = serializable_data->to_string();

                SIGHT_ERROR_IF(
                    "No type should be defined for " << std::quoted(widget.name)
                    << " when passing a data object. It will be ignored.",
                    cfg.get_optional<std::string>("<xmlattr>.type").has_value()
                );
                return obj->get_classname();
            }();

        SIGHT_ASSERT(
            get_id() << ": Key of widget " << std::quoted(widget.name) << " already exists.",
            keys.insert(widget.key).second
        );

        auto* const param_box = new QWidget;
        const auto qt_key     = widget_name(widget.key, "box");
        param_box->setProperty(qt_property::s_key, qt_key);
        sight::ui::qt::detail::set_name(*param_box, qt_key);
        param_box->setContentsMargins(0, 0, 0, 0);

        if(orientation == Qt::Vertical)
        {
            param_box->setSizePolicy(QSizePolicy::Maximum, QSizePolicy::MinimumExpanding);
        }
        else
        {
            param_box->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::MinimumExpanding);
        }

        m_param_boxes.emplace_back(param_box);

        auto* const param_box_layout = new QBoxLayout {param_box_direction, param_box};
        param_box_layout->setContentsMargins(0, 0, 0, 0);

        auto* const row_layout = new QHBoxLayout;
        row_layout->setContentsMargins(0, 0, 0, 0);
        item_keys.push_back(widget.key);
        item_rows.push_back(row_layout);

        if(orientation == Qt::Vertical)
        {
            row_layout->addWidget(param_box, 0, Qt::AlignCenter);
        }
        else
        {
            row_layout->addWidget(param_box, 0, Qt::AlignVCenter);
        }

        // Label
        if(!widget.name.empty())
        {
            auto* const parameter_label = new QLabel(QString::fromStdString(widget.name));
            param_box->setProperty(qt_property::s_label, QVariant::fromValue<QWidget*>(parameter_label));
            parameter_label->setSizePolicy(QSizePolicy::MinimumExpanding, QSizePolicy::MinimumExpanding);
            parameter_label->setWordWrap(true);
            parameter_label->setAlignment(Qt::AlignCenter);

            // When horizontal, the label is added to the "main" widget layout, otherwise, at the top of the box
            if(orientation == Qt::Vertical)
            {
                param_box_layout->addWidget(parameter_label, 0, Qt::AlignCenter);
                layout->addRow(row_layout);
            }
            else
            {
                layout->addRow(parameter_label, row_layout);
            }
        }
        else
        {
            layout->addRow(row_layout);
        }

        // If we have a reset button, we need to add it to the row layout
        QPushButton* reset = nullptr;

        bool created = false; // Just needed for integer type

        // Widget who is able to be controlled by a joystick
        if(const auto& joystick = to_joystick(cfg.get<std::string>("<xmlattr>.joystick", ""));
           joystick != sight::io::joystick::joystick_t::unknown)
        {
            std::vector<std::string> axes;
            boost::split(
                axes,
                cfg.get<std::string>("<xmlattr>.joystick_axis", ""),
                boost::is_any_of(",; \t"),
                boost::token_compress_on
            );

            m_widget_joysticks.insert_or_assign(
                widget.key,
                widget_joystick {
                    .alias  = joystick,
                    .axis_1 = !axes.empty() ? to_axis(axes[0]) : sight::io::joystick::axis_t::unknown,
                    .axis_2 = axes.size() > 1 ? to_axis(axes[1]) : sight::io::joystick::axis_t::unknown,
                    .axis_3 = axes.size() > 2 ? to_axis(axes[2]) : sight::io::joystick::axis_t::unknown
                });
        }

        if(type == "sight::data::boolean")
        {
            const std::string widget_type = cfg.get<std::string>("<xmlattr>.widget", "check_box");
            reset = this->create_bool_widget(param_box_layout, widget, orientation, widget_type);
        }
        else if(type == "sight::data::color")
        {
            reset = this->create_color_widget(param_box_layout, widget);
        }
        else if(type == "sight::data::real" || type == "sight::data::dvec2" || type == "sight::data::dvec3")
        {
            const std::string widget_type = cfg.get<std::string>("<xmlattr>.widget", "spin");

            const auto min_ptr = std::as_const(m_min)[widget.data_index].lock();
            const auto max_ptr = std::as_const(m_max)[widget.data_index].lock();
            const double min   = min_ptr ? min_ptr->value() : 0.;
            const double max   = max_ptr ? max_ptr->value() : 1.;

            const double_widget widget_double = {
                {widget, min, max},
                cfg.get_optional<int>("<xmlattr>.decimals"),
                cfg.get_optional<double>("<xmlattr>.step")
            };

            const int count = (type == "sight::data::dvec3") ? 3 : (type == "sight::data::dvec2" ? 2 : 1);

            if(widget_type == "spin")
            {
                reset = this->create_double_spin_widget(
                    param_box_layout,
                    widget_double,
                    count,
                    orientation
                );
            }
            else if(widget_type == "slider")
            {
                // TODO: this could be supported now
                SIGHT_ASSERT(get_id() << ": Count > 1 is not supported with sliders", count == 1);

                const bool on_release = cfg.get<bool>("<xmlattr>.emit_on_release", false);

                reset = this->create_double_slider_widget(
                    param_box_layout,
                    widget_double,
                    orientation,
                    on_release
                );

                if(orientation == Qt::Vertical)
                {
                    param_box->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Expanding);
                }
            }
            else
            {
                SIGHT_ERROR(
                    get_id() << ": Unknown widget type : " << std::quoted(widget_type) << " for "
                    << std::quoted(widget.name)
                    << ". Must be 'spin' or 'slider'."
                );
            }
        }
        else if(type == "sight::data::integer" || type == "sight::data::ivec2" || type == "sight::data::ivec3")
        {
            const auto widget_type = cfg.get<std::string>("<xmlattr>.widget");

            const auto min_ptr          = std::as_const(m_min)[widget.data_index].lock();
            const auto max_ptr          = std::as_const(m_max)[widget.data_index].lock();
            const int min               = min_ptr ? static_cast<int>(min_ptr->value()) : 0;
            const int max               = max_ptr ? static_cast<int>(max_ptr->value()) : 100;
            const int_widget widget_int = {widget, min, max};

            const int count = (type == "sight::data::ivec3") ? 3 : (type == "sight::data::ivec2" ? 2 : 1);

            if(widget_type == "spin")
            {
                reset   = this->create_integer_spin_widget(param_box_layout, widget_int, count, orientation);
                created = true;
            }
            else if(widget_type == "slider")
            {
                // TODO: this could be supported now
                SIGHT_ASSERT(get_id() << ": Count > 1 is not supported with sliders", count == 1);

                const bool on_release = cfg.get<bool>("<xmlattr>.emit_on_release", false);
                reset = this->create_integer_slider_widget(param_box_layout, widget_int, orientation, on_release);

                if(orientation == Qt::Vertical)
                {
                    param_box->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Expanding);
                }

                created = true;
            }
            else
            {
                SIGHT_ERROR_IF(
                    get_id() << ": Unknown widget type : " << std::quoted(widget_type) << " for " << widget.name
                    << ". Must be 'spin' or 'slider'.",
                    type != "sight::data::integer"
                );
            }
        }

        if(!created and (type == "sight::data::integer" or type == "sight::data::string"))
        {
            const auto widget_type = cfg.get<std::string>("<xmlattr>.widget", "");

            std::vector<std::string> enum_labels;
            std::vector<std::string> enum_keys;
            if(const auto values_ptr = std::as_const(m_values)[widget.data_index].lock(); values_ptr)
            {
                sight::module::ui::qt::settings::parse_enum_string(
                    values_ptr->value(),
                    enum_labels,
                    enum_keys
                );
            }

            if(widget_type == "combobox")
            {
                this->create_enum_combobox_widget(param_box_layout, widget, enum_labels, enum_keys, cfg);
            }
            else if(widget_type == "comboslider")
            {
                const bool on_release = cfg.get<bool>("<xmlattr>.emit_on_release", false);

                this->create_enum_slider_widget(param_box_layout, widget, enum_labels, orientation, on_release);

                if(orientation == Qt::Vertical)
                {
                    param_box->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Expanding);
                }
            }
            else if(widget_type == "buttonBar")
            {
                const int h_offset      = cfg.get<int>("<xmlattr>.hOffset", 0);
                const int width         = cfg.get<int>("<xmlattr>.width", 0);
                const int height        = cfg.get<int>("<xmlattr>.height", 0);
                const std::string style = cfg.get<std::string>("<xmlattr>.style", "iconOnly");

                const auto value_config = cfg.equal_range("item");
                std::vector<enum_button_param> button_list;
                for(auto value_config_it = value_config.first ; value_config_it != value_config.second ;
                    ++value_config_it)
                {
                    const auto value              = value_config_it->second.get<std::string>("<xmlattr>.value");
                    const auto label              = value_config_it->second.get<std::string>("<xmlattr>.label", "");
                    const auto icon_path_relative = value_config_it->second.get<std::string>("<xmlattr>.icon", "");

                    const std::string icon_path =
                        core::runtime::get_module_resource_file_path(icon_path_relative).generic_string();

                    button_list.push_back(enum_button_param({.value = value, .label = label, .icon_path = icon_path}));
                }

                this->create_enum_button_bar_widget(
                    param_box_layout,
                    widget,
                    button_list,
                    width,
                    height,
                    h_offset,
                    style,
                    orientation
                );
            }
            else if(widget_type == "tickmarks")
            {
                this->create_tickmarks_widget(param_box_layout, widget, enum_labels);
            }
            else if(is_text_widget.contains(widget_type))
            {
                reset = this->create_text_widget(param_box_layout, widget, widget_type);
            }
            else
            {
                SIGHT_ERROR("Unknown widget type for key: " + widget.key);
            }
        }

        if(reset != nullptr)
        {
            param_box->setProperty("reset_button", QVariant::fromValue<QPushButton*>(reset));

            // Looks better under the rest
            if(orientation == Qt::Vertical)
            {
                param_box_layout->addWidget(reset, /*stretch = */ 0, Qt::AlignCenter);
            }
            else
            {
                row_layout->addWidget(reset);
            }
        }

        // Every nested <item> takes a rank, so that the ranks match those of the "item.item.*" data
        const bool button_bar = cfg.get<std::string>("<xmlattr>.widget", "") == "buttonBar";
        for(const auto& child : boost::make_iterator_range(cfg.equal_range("item")))
        {
            std::optional<bar_button> button;
            if(button_bar)
            {
                const auto value  = child.second.get<std::string>("<xmlattr>.value");
                auto* tool_button = param_box->findChild<QToolButton*>(widget_name(widget.key, value));
                SIGHT_ASSERT("Missing button for " << std::quoted(value), tool_button != nullptr);
                button = bar_button {.button = tool_button, .item = widget.data_index};
            }

            bar_buttons.push_back(button);
        }
    }

    for(std::size_t data_index = 0 ; const auto& param : boost::make_iterator_range(item_cfg.equal_range("item")))
    {
        const service::config_t& cfg = param.second;

        const std::string depends       = cfg.get<std::string>("<xmlattr>.depends", "");
        const std::string depends_value = cfg.get<std::string>("<xmlattr>.depends_value", "");
        const bool depends_reverse      = cfg.get<bool>("<xmlattr>.depends_reverse", false);

        if(!depends.empty())
        {
            auto* const depends_widget = get_param_widget(depends);

            // Note: we disable the box containing the widget**s** instead of individual ones, because
            // some parameter create several widgets (3 spinboxes, etc.)
            if(QWidget* const widget = m_param_boxes[data_index])
            {
                widget->installEventFilter(this);
                if(depends_widget != nullptr)
                {
                    depends_widget->installEventFilter(this);
                }

                std::function<void()> refresh;
                if(auto* check_box = qobject_cast<QCheckBox*>(depends_widget); check_box != nullptr)
                {
                    refresh = [ = ]{on_depends_changed(check_box, widget, depends_reverse);};
                    QObject::connect(check_box, &QCheckBox::toggled, this, refresh);
                }
                else if(auto* switch_button = qobject_cast<sight::ui::qt::widget::switch_button*>(depends_widget);
                        switch_button != nullptr)
                {
                    refresh = [ = ]{on_depends_changed(switch_button, widget, depends_reverse);};
                    QObject::connect(
                        switch_button,
                        &sight::ui::qt::widget::switch_button::state_changed,
                        this,
                        refresh
                    );
                }
                else if(auto* combo_box = qobject_cast<QComboBox*>(depends_widget); combo_box != nullptr)
                {
                    refresh = [ = ]{on_depends_changed(combo_box, widget, depends_value, depends_reverse);};
                    QObject::connect(combo_box, QOverload<int>::of(&QComboBox::currentIndexChanged), this, refresh);
                }

                if(refresh)
                {
                    refresh();
                    m_dependents.emplace(depends_widget, std::move(refresh));
                }
            }
        }

        ++data_index;
    }

    // The widgets get their parent before the attributes below show them, or each one would flash as a window.
    if(scroll_area != nullptr)
    {
        auto* main_layout = new QHBoxLayout();
        main_layout->addWidget(scroll_area);
        main_layout->setContentsMargins(0, 0, 0, 0);
        qt_container->set_layout(main_layout);
    }
    else
    {
        qt_container->set_layout(layout);
    }

    // Applies each bound attribute now, then again whenever its data is modified. _apply(value, index) gets the index
    // of the data in its group, i.e. the item index for "item.*" and the nested <item> rank for "item.item.*".
    const auto bind =
        [this](auto& _data, auto _apply)
        {
            for(const auto& [index, data_ptr] : _data)
            {
                const auto data = data_ptr->lock().get_shared();
                if(!data)
                {
                    continue;
                }

                _apply(data->value(), index);

                const auto slot = core::com::new_slot([data, index, _apply]{_apply(data->value(), index);});
                slot->set_worker(this->worker());
                data->template signal<data::signals::modified_t>(data::signals::MODIFIED)->connect(slot);
                m_attribute_slots.push_back(slot);
            }
        };

    bind(m_values, [this, item_keys](const std::string& _v, std::size_t _i){update_range(_v, item_keys[_i]);});
    bind(m_min, [this, item_keys](double /*_v*/, std::size_t _i){update_bounds(item_keys[_i]);});
    bind(m_max, [this, item_keys](double /*_v*/, std::size_t _i){update_bounds(item_keys[_i]);});
    bind(m_read_only, [this, item_keys](bool _v, std::size_t _i){update_read_only(_v, item_keys[_i]);});

    // Hiding the form row hides the label, the widgets and the reset button, and removes the row spacing
    bind(m_item_visible, [layout, item_rows](bool _v, std::size_t _i){layout->setRowVisible(item_rows[_i], _v);});
    bind(
        m_item_enabled,
        [this](bool _v, std::size_t _i)
        {
            m_param_boxes[_i]->setProperty(qt_property::s_item_enabled, _v);
            apply_item_enabled(m_param_boxes[_i]);
        });

    // A hidden button cannot stay checked: the selection is set again from the data each time a button is shown or
    // hidden. The attributes of nested tags that are not buttonBar buttons are ignored.
    bind(
        m_button_visible,
        [this, item_keys, bar_buttons](bool _v, std::size_t _i)
        {
            if(_i < bar_buttons.size() && bar_buttons[_i])
            {
                bar_buttons[_i]->button->setVisible(_v);
                refresh_button_selection(bar_buttons[_i]->item, item_keys[bar_buttons[_i]->item]);
            }
        });
    bind(
        m_button_enabled,
        [bar_buttons](bool _v, std::size_t _i)
        {
            if(_i < bar_buttons.size() && bar_buttons[_i])
            {
                bar_buttons[_i]->button->setEnabled(_v);
            }
        });
    bind(
        m_button_label,
        [bar_buttons](const std::string& _v, std::size_t _i)
        {
            if(_i < bar_buttons.size() && bar_buttons[_i])
            {
                bar_buttons[_i]->button->setText(QString::fromStdString(_v));
                bar_buttons[_i]->button->setToolTip(QString::fromStdString(_v));
            }
        });

    this->start_listening_joystick();

    this->block_signals(false);
    apply_enabled();
}

//-----------------------------------------------------------------------------

void settings::updating()
{
}

//-----------------------------------------------------------------------------

void settings::stopping()
{
    this->stop_listening_joystick();

    m_settings_slots.clear();
    m_attribute_slots.clear();
    m_param_boxes.clear(); // Avoid keeping dangling pointers
    m_dependents.clear();

    // The container is deleted later, from the event loop: until then, its widgets must not reach this service,
    // which may be destroyed by then.
    if(const auto qt_container = std::dynamic_pointer_cast<sight::ui::qt::container::widget>(this->get_container());
       qt_container)
    {
        for(auto* const child : qt_container->get_qt_container()->findChildren<QObject*>())
        {
            child->disconnect(this);
        }
    }

    this->destroy();
}

//-----------------------------------------------------------------------------

bool settings::eventFilter(QObject* _watched, QEvent* _event)
{
    // A disabled widget disables the items depending on it
    if(_event->type() == ::QEvent::EnabledChange)
    {
        refresh_dependents(_watched);
    }

    return false;
}

//-----------------------------------------------------------------------------

void settings::refresh_dependents(const QObject* _widget)
{
    const auto [first, last] = m_dependents.equal_range(_widget);
    for(const auto& refresh : std::ranges::subrange(first, last) | std::views::values)
    {
        refresh();
    }
}

//-----------------------------------------------------------------------------

void settings::on_depends_changed(QCheckBox* _check_box, QWidget* _widget, bool _reverse)
{
    if(!_check_box->isEnabled())
    {
        set_depends_enabled(_widget, false);
    }
    else if(_reverse)
    {
        set_depends_enabled(_widget, _check_box->checkState() == 0U);
    }
    else
    {
        set_depends_enabled(_widget, _check_box->checkState() != 0U);
    }
}

//------------------------------------------------------------------------------

void settings::on_depends_changed(sight::ui::qt::widget::switch_button* _switch_button, QWidget* _widget, bool _reverse)
{
    if(!_switch_button->isEnabled())
    {
        set_depends_enabled(_widget, false);
    }
    else if(_reverse)
    {
        set_depends_enabled(_widget, _switch_button->check_state() == 0U);
    }
    else
    {
        set_depends_enabled(_widget, _switch_button->check_state() != 0U);
    }
}

//------------------------------------------------------------------------------

void settings::on_depends_changed(QComboBox* _combo_box, QWidget* _widget, const std::string& _value, bool _reverse)
{
    // Nothing depends on an unknown value
    if(!_combo_box->isEnabled() || _combo_box->currentIndex() < 0)
    {
        set_depends_enabled(_widget, false);
    }
    else
    {
        const std::string current = _combo_box->currentText().toStdString();
        std::vector<std::string> accepted;
        boost::split(accepted, _value, boost::is_any_of(";"));
        const bool matches = std::ranges::any_of(
            accepted,
            [&current](std::string _value)
            {
                boost::trim(_value);
                return _value == current;
            });
        set_depends_enabled(_widget, matches != _reverse);
    }
}

//------------------------------------------------------------------------------

void settings::on_color_button()
{
    QObject* sender = this->sender();

    // Create Color choice dialog.
    auto qt_container        = std::dynamic_pointer_cast<sight::ui::qt::container::widget>(this->get_container());
    QWidget* const container = qt_container->get_qt_container();
    SIGHT_ASSERT(get_id() << ": Container not instantiated yet.", container);

    const auto old_color  = sender->property("color").value<QColor>();
    const QColor color_qt = QColorDialog::getColor(
        old_color,
        container,
        "pick a color",
        QColorDialog::ShowAlphaChannel
    );

    if(color_qt.isValid())
    {
        auto* colour_button = dynamic_cast<QPushButton*>(sender);
        colour_button->setProperty("color", color_qt);

        int icon_size = colour_button->style()->pixelMetric(QStyle::PM_LargeIconSize);
        QPixmap pix(icon_size, icon_size);
        pix.fill(color_qt);

        colour_button->setIcon(QIcon(pix));

        sight::data::color::array_t color_array(
            {color_qt.redF(), color_qt.greenF(), color_qt.blueF(), color_qt.alphaF()});
        update_data<sight::data::color>(sender, color_array);
    }
}

//-----------------------------------------------------------------------------

void settings::on_change_integer(int _val)
{
    QObject* sender = this->sender();

    auto* slider  = dynamic_cast<QSlider*>(sender);
    auto* spinbox = dynamic_cast<QSpinBox*>(sender);
    if(slider != nullptr)
    {
        update_data<sight::data::integer, std::int64_t>(sender, _val);
    }
    else if(spinbox != nullptr)
    {
        const int count = spinbox->property(qt_property::s_count).toInt();
        SIGHT_ASSERT(get_id() << ": Invalid widgets count, must be <= 3", count <= 3);

        if(count == 1)
        {
            update_data<sight::data::integer, std::int64_t>(sender, _val);
        }
        else
        {
            const auto index = spinbox->property(qt_property::s_index).toUInt();
            SIGHT_ASSERT(get_id() << ": Invalid widgets index, must be <= 3", index <= 3);

            if(count <= 2)
            {
                const auto obj = data<sight::data::ivec2>(sender);
                auto value     = obj->value();
                value[index] = _val;
                update_data<sight::data::ivec2>(sender, value);
            }
            else
            {
                const auto obj = data<sight::data::ivec3>(sender);
                auto value     = obj->value();
                value[index] = _val;
                update_data<sight::data::ivec3>(sender, value);
            }
        }
    }
}

//-----------------------------------------------------------------------------

void settings::on_change_double(double _val)
{
    QObject* sender = this->sender();

    auto* slider  = dynamic_cast<QSlider*>(sender);
    auto* spinbox = dynamic_cast<QDoubleSpinBox*>(sender);
    if(slider != nullptr)
    {
        update_data<sight::data::real>(sender, _val);
    }
    else if(spinbox != nullptr)
    {
        const int count = spinbox->property(qt_property::s_count).toInt();
        SIGHT_ASSERT(get_id() << ": Invalid widgets count, must be <= 3", count <= 3);

        if(count == 1)
        {
            update_data<sight::data::real>(sender, _val);
        }
        else
        {
            const auto index = spinbox->property(qt_property::s_index).toUInt();
            SIGHT_ASSERT(get_id() << ": Invalid widgets index, must be <= 3", index <= 3);

            if(count <= 2)
            {
                const auto obj = data<sight::data::dvec2>(sender);
                auto value     = obj->value();
                value[index] = _val;
                update_data<sight::data::dvec2>(sender, value);
            }
            else
            {
                const auto obj = data<sight::data::dvec3>(sender);
                auto value     = obj->value();
                value[index] = _val;
                update_data<sight::data::dvec3>(sender, value);
            }
        }
    }
}

//-----------------------------------------------------------------------------

void settings::on_change_double_slider(int /*unused*/)
{
    auto* slider       = qobject_cast<QSlider*>(this->sender());
    const double value = sight::module::ui::qt::settings::get_double_slider_value(slider);
    update_data<sight::data::real>(slider, static_cast<double>(value));
}

//-----------------------------------------------------------------------------

void settings::on_slider_mapped(QLabel* _label, QSlider* _slider)
{
    _label->setText(QString::number(_slider->value()));
}

//-----------------------------------------------------------------------------

void settings::on_slider_range_mapped(QLabel* _min_label, QLabel* _max_label, QSlider* _slider)
{
    const int min = _slider->minimum();
    const int max = _slider->maximum();

    _min_label->setText(QString::number(min));
    _max_label->setText(QString::number(max));
}

//-----------------------------------------------------------------------------

void settings::on_double_slider_mapped(QLabel* _label, QSlider* _slider)
{
    const double new_value = get_double_slider_value(_slider);
    const int decimals     = _slider->property("decimals").toInt();

    _label->setText(QString::number(new_value, 'f', decimals));
}

//-----------------------------------------------------------------------------

void settings::on_double_slider_range_mapped(QLabel* _min_label, QLabel* _max_label, QSlider* _slider)
{
    const double min   = _slider->property("min").toDouble();
    const double max   = _slider->property("max").toDouble();
    const int decimals = _slider->property("decimals").toInt();

    _min_label->setText(QString::number(min, 'g', decimals));
    _max_label->setText(QString::number(max, 'g', decimals));
}

//-----------------------------------------------------------------------------

void settings::on_reset_boolean(QWidget* _widget)
{
    auto* checkbox = qobject_cast<QCheckBox*>(_widget);
    if(checkbox != nullptr)
    {
        const auto value = data<sight::data::boolean>(checkbox)->default_value();
        checkbox->setCheckState(value ? Qt::Checked : Qt::Unchecked);
    }

    auto* switch_button = qobject_cast<sight::ui::qt::widget::switch_button*>(_widget);
    if(switch_button != nullptr)
    {
        const auto value = data<sight::data::boolean>(switch_button)->default_value();
        switch_button->set_check_state(value ? Qt::Checked : Qt::Unchecked);
    }
}

//-----------------------------------------------------------------------------

void settings::on_reset_color(QWidget* _widget)
{
    auto* colour_button = qobject_cast<QPushButton*>(_widget);
    if(colour_button != nullptr)
    {
        const auto color = data<sight::data::color>(colour_button)->default_value();

        QColor color_qt;
        color_qt.setRgbF(color[0], color[1], color[2], color[3]);

        int icon_size = colour_button->style()->pixelMetric(QStyle::PM_LargeIconSize);
        QPixmap pix(icon_size, icon_size);
        pix.fill(color_qt);

        colour_button->setIcon(QIcon(pix));
        colour_button->setProperty("color", color_qt);

        update_data<sight::data::color>(_widget, color);
    }
}

//-----------------------------------------------------------------------------

void settings::on_reset_integer(QWidget* _widget)
{
    auto* slider  = qobject_cast<QSlider*>(_widget);
    auto* spinbox = qobject_cast<QSpinBox*>(_widget);

    if(slider != nullptr)
    {
        const auto value = data<sight::data::integer, std::int64_t>(slider)->default_value();
        slider->setValue(static_cast<int>(value));
    }
    else if(spinbox != nullptr)
    {
        const int count = spinbox->property(qt_property::s_count).toInt();
        SIGHT_ASSERT(get_id() << ": Invalid widgets count, must be <= 3", count <= 3);

        auto* spin1 = spinbox->property("widget#0").value<QSpinBox*>();
        if(count == 1)
        {
            const auto value1 = data<sight::data::integer, std::int64_t>(spin1)->default_value();
            spin1->setValue(static_cast<int>(value1));
        }
        else
        {
            auto* spin2 = spinbox->property("widget#1").value<QSpinBox*>();
            if(count <= 2)
            {
                const auto value = data<sight::data::ivec2>(spin2)->default_value();
                spin1->setValue(static_cast<int>(value[0]));
                spin2->setValue(static_cast<int>(value[1]));
            }
            else
            {
                auto* spin3      = spinbox->property("widget#2").value<QSpinBox*>();
                const auto value = data<sight::data::ivec3>(spin3)->default_value();
                spin1->setValue(static_cast<int>(value[0]));
                spin2->setValue(static_cast<int>(value[1]));
                spin3->setValue(static_cast<int>(value[2]));
            }
        }
    }
}

//-----------------------------------------------------------------------------

void settings::on_reset_double(QWidget* _widget)
{
    auto* spinbox = qobject_cast<QDoubleSpinBox*>(_widget);
    auto* slider  = qobject_cast<QSlider*>(_widget);

    if(slider != nullptr)
    {
        const double value       = data<sight::data::real>(slider)->default_value();
        const double min         = slider->property("min").toDouble();
        const double max         = slider->property("max").toDouble();
        const double value_range = max - min;
        const int slider_val     = static_cast<int>(std::round(
                                                        ((value - min) / value_range)
                                                        * static_cast<double>(slider->maximum())
        ));
        slider->setValue(slider_val);
    }
    else if(spinbox != nullptr)
    {
        const unsigned int count = spinbox->property(qt_property::s_count).toUInt();
        SIGHT_ASSERT(get_id() << ": Invalid widgets count, must be <= 3", count <= 3);

        auto* spin1 = spinbox->property("widget#0").value<QDoubleSpinBox*>();

        if(count == 1)
        {
            const double value = data<sight::data::real>(spin1)->default_value();
            spin1->setValue(value);
        }
        else
        {
            auto* spin2 = spinbox->property("widget#1").value<QDoubleSpinBox*>();
            if(count <= 2)
            {
                const auto value = data<sight::data::dvec2>(spin2)->default_value();
                spin1->setValue(value[0]);
                spin2->setValue(value[1]);
            }
            else
            {
                auto* spin3      = spinbox->property("widget#2").value<QDoubleSpinBox*>();
                const auto value = data<sight::data::dvec3>(spin3)->default_value();
                spin1->setValue(value[0]);
                spin2->setValue(value[1]);
                spin3->setValue(value[2]);
            }
        }
    }
}

//-----------------------------------------------------------------------------

void settings::on_reset_string(QWidget* _widget)
{
    auto* edit = qobject_cast<QLineEdit*>(_widget);
    if(edit != nullptr)
    {
        const auto value = data<sight::data::string>(edit)->default_value();
        edit->setText(QString::fromStdString(value));
    }
}

//-----------------------------------------------------------------------------

[[nodiscard]]
QPushButton* settings::create_reset_button(const std::string& _key, std::function<void()> _on_click) const
{
    auto* reset_button = new QPushButton("R");
    sight::ui::qt::detail::set_name(*reset_button, widget_name(_key, "reset"));
    reset_button->setFocusPolicy(Qt::NoFocus);
    reset_button->setToolTip("Reset to the default value.");
    reset_button->setMaximumWidth(20);
    reset_button->setStyleSheet(qApp->styleSheet());

    QObject::connect(reset_button, &QPushButton::clicked, this, _on_click);

    return reset_button;
}

//-----------------------------------------------------------------------------

[[nodiscard]]
QPushButton* settings::create_bool_widget(
    QBoxLayout* _layout,
    const param_widget& _setup,
    Qt::Orientation _orientation,
    std::string _widget_type
)
{
    if(_widget_type == "check_box")
    {
        auto* checkbox = new QCheckBox();
        // Base properties
        const auto key = QString::fromStdString(_setup.key);
        sight::ui::qt::detail::set_name(*checkbox, widget_name(_setup.key));
        checkbox->setProperty(qt_property::s_key, key);
        checkbox->setProperty(qt_property::s_data_index, static_cast<uint>(_setup.data_index));

        // Data
        const auto obj        = data<sight::data::boolean>(checkbox);
        const auto init_value = obj->value();
        checkbox->setCheckState(init_value ? Qt::Checked : Qt::Unchecked);
        connect_data(obj, _setup.key);

        // Style
        checkbox->setTristate(false);
        checkbox->setStyleSheet(qApp->styleSheet());

        if(_orientation == Qt::Vertical)
        {
            _layout->addWidget(checkbox, 0, Qt::AlignCenter);
        }
        else
        {
            _layout->addWidget(checkbox, 0, Qt::AlignLeft | Qt::AlignVCenter);
        }

        // Forward to the Sight signal
        QObject::connect(
            checkbox,
            &QCheckBox::toggled,
            this,
            [this, checkbox](bool _checked)
            {
                update_data<sight::data::boolean>(checkbox, _checked);
            });

        // Reset button
        if(_setup.reset_button)
        {
            return this->create_reset_button(_setup.key, [this, checkbox](){on_reset_boolean(checkbox);});
        }
    }
    else if(_widget_type == "switch_button")
    {
        auto* switch_button = new sight::ui::qt::widget::switch_button();
        const auto key      = QString::fromStdString(_setup.key);
        auto path           = core::runtime::get_module_resource_path("sight::module::ui::icons");
        sight::ui::qt::detail::set_name(*switch_button, widget_name(_setup.key));
        switch_button->setProperty(qt_property::s_key, key);

        switch_button->setProperty(qt_property::s_data_index, static_cast<uint>(_setup.data_index));
        switch_button->set_icons(
            QIcon(QString::fromStdString((path / "check.svg").string())),
            QIcon(QString::fromStdString((path / "minus.svg").string()))
        );

        const auto obj        = data<sight::data::boolean>(switch_button);
        const auto init_value = obj->value();

        switch_button->set_check_state(init_value ? Qt::Checked : Qt::Unchecked);
        connect_data(obj, _setup.key);
        switch_button->setStyleSheet(qApp->styleSheet());

        _layout->addWidget(switch_button, 0, Qt::AlignLeft);

        QObject::connect(
            switch_button,
            &sight::ui::qt::widget::switch_button::state_changed,
            this,
            [this, switch_button](int _state)
            {
                update_data<sight::data::boolean>(switch_button, _state == Qt::Checked);
            });

        if(_setup.reset_button)
        {
            return this->create_reset_button(_setup.key, [this, switch_button](){on_reset_boolean(switch_button);});
        }
    }

    return nullptr;
}

//-----------------------------------------------------------------------------

[[nodiscard]]
QPushButton* settings::create_color_widget(QBoxLayout* _layout, const param_widget& _setup)
{
    auto* colour_button = new QPushButton();
    {
        // Base properties
        sight::ui::qt::detail::set_name(*colour_button, widget_name(_setup.key));
        colour_button->setProperty(qt_property::s_key, QString::fromStdString(_setup.key));
        colour_button->setToolTip(tr("Selected color"));
        colour_button->setProperty(qt_property::s_data_index, static_cast<uint>(_setup.data_index));

        // Data
        const auto obj        = data<sight::data::color>(colour_button);
        const auto init_value = obj->value();
        QColor color_qt;
        color_qt.setRgbF(init_value[0], init_value[1], init_value[2], init_value[3]);
        connect_data(obj, _setup.key);

        // Style
        const int icon_size = colour_button->style()->pixelMetric(QStyle::PM_LargeIconSize);
        QPixmap pix(icon_size, icon_size);
        pix.fill(color_qt);

        colour_button->setIcon(QIcon(pix));
        colour_button->setProperty("color", color_qt);

        colour_button->setStyleSheet(qApp->styleSheet());
        set_minimum_size(colour_button, _setup);
    }

    _layout->addWidget(colour_button);

    QObject::connect(colour_button, &QPushButton::clicked, this, &settings::on_color_button);

    // Reset button
    if(_setup.reset_button)
    {
        return this->create_reset_button(_setup.key, [this, colour_button]{on_reset_color(colour_button);});
    }

    return nullptr;
}

//-----------------------------------------------------------------------------

[[nodiscard]]
QPushButton* settings::create_double_spin_widget(
    QBoxLayout* _layout,
    const double_widget& _setup,
    int _count,
    Qt::Orientation _orientation
)
{
    const auto layout_direction = _orientation == Qt::Vertical ? QBoxLayout::TopToBottom : QBoxLayout::LeftToRight;

    auto* const sub_layout = new QBoxLayout {layout_direction};
    sub_layout->setContentsMargins(0, 0, 0, 0);
    _layout->addLayout(sub_layout);
    _layout->setProperty(qt_property::s_key, QString::fromStdString(_setup.key));
    _layout->setProperty(qt_property::s_data_index, static_cast<uint>(_setup.data_index));

    std::array<QDoubleSpinBox*, 3> spinboxes {};
    std::array<double, 3> init_values {0., 0., 0.};

    if(_count == 1)
    {
        const auto obj = data<sight::data::real>(_layout);
        init_values[0] = obj->value();
        connect_data(obj, _setup.key);
    }
    else if(_count == 2)
    {
        const auto obj   = data<sight::data::dvec2>(_layout);
        const auto value = obj->value();
        std::ranges::copy(value, init_values.begin());
        connect_data(obj, _setup.key);
    }
    else if(_count == 3)
    {
        const auto obj   = data<sight::data::dvec3>(_layout);
        const auto value = obj->value();
        std::ranges::copy(value, init_values.begin());
        connect_data(obj, _setup.key);
    }

    // Spinboxes
    for(std::size_t i = 0 ; std::cmp_less(i, _count) ; ++i)
    {
        auto* spinbox = new QDoubleSpinBox();

        // Base properties
        sight::ui::qt::detail::set_name(*spinbox, widget_name(_setup.key, std::to_string(i)));
        spinbox->setProperty(qt_property::s_key, QString::fromStdString(_setup.key));
        spinbox->setProperty(qt_property::s_count, _count);
        spinbox->setProperty(qt_property::s_index, static_cast<unsigned int>(i));
        spinbox->setProperty(qt_property::s_data_index, static_cast<unsigned int>(_setup.data_index));
        spinboxes[i] = spinbox;

        // Data
        auto count_decimals = [](double _num) -> int
                              {
                                  std::stringstream out;
                                  out << _num;
                                  const std::string s = out.str();
                                  const std::string t = s.substr(s.find('.') + 1);
                                  return static_cast<int>(t.length());
                              };

        spinbox->setDecimals(
            _setup.decimals.value_or(std::max({count_decimals(_setup.min), count_decimals(_setup.max), 2}))
        );
        spinbox->setRange(_setup.min, _setup.max);

        // Beware, set setSingleStep after setRange() and setDecimals() otherwise it may fail
        spinbox->setSingleStep(_setup.step.value_or(std::abs(spinbox->maximum() - spinbox->minimum()) / 100.));

        // Set value last only after setting range and decimals, otherwise the value may be truncated

        spinbox->setValue(init_values[i]);

        // Style
        spinbox->setStyleSheet(qApp->styleSheet());
        set_minimum_size(spinbox, _setup);

        sub_layout->addWidget(spinbox);

        QObject::connect(
            spinbox,
            QOverload<double>::of(&QDoubleSpinBox::valueChanged),
            this,
            &settings::on_change_double
        );
    }

    QDoubleSpinBox* spinbox = spinboxes[0];
    sight::ui::qt::detail::set_name(*spinbox, widget_name(_setup.key));

    // Set a property with a pointer on each member of the group
    for(std::size_t i = 0 ; std::cmp_less(i, _count) ; ++i)
    {
        for(std::size_t j = 0 ; std::cmp_less(j, _count) ; ++j)
        {
            const std::string prop_name = std::string("widget#") + std::to_string(j);
            spinboxes[i]->setProperty(prop_name.c_str(), QVariant::fromValue<QDoubleSpinBox*>(spinboxes[j]));
        }
    }

    // Reset button
    if(_setup.reset_button)
    {
        return this->create_reset_button(_setup.key, [this, spinbox]{on_reset_double(spinbox);});
    }

    return nullptr;
}

//-----------------------------------------------------------------------------

[[nodiscard]]
QPushButton* settings::create_double_slider_widget(
    QBoxLayout* _layout,
    const double_widget& _setup,
    Qt::Orientation _orientation,
    bool _on_release
)
{
    const auto decimals         = static_cast<std::uint8_t>(_setup.decimals.value_or(2));
    const auto layout_direction = _orientation == Qt::Vertical ? QBoxLayout::TopToBottom : QBoxLayout::LeftToRight;
    auto* const sub_layout      = new QBoxLayout {layout_direction};
    sub_layout->setContentsMargins(0, 0, 0, 0);
    _layout->addLayout(sub_layout);

    auto* const slider = new QSlider();

    // Base properties
    const double value_range = _setup.max - _setup.min;
    slider->setOrientation(_orientation);
    sight::ui::qt::detail::set_name(*slider, widget_name(_setup.key));
    slider->setProperty(qt_property::s_key, QString::fromStdString(_setup.key));
    slider->setProperty(qt_property::s_count, 1);
    slider->setProperty(qt_property::s_data_index, static_cast<uint>(_setup.data_index));

    // Data
    const auto obj        = data<sight::data::real>(slider);
    const auto init_value = obj->value();
    connect_data(obj, _setup.key);

    slider->setProperty("decimals", decimals);
    slider->setProperty("min", _setup.min);
    slider->setProperty("max", _setup.max);

    // tracking true: emit signal when value change, false: emit signal when slider released.
    slider->setTracking(!_on_release);

    set_double_slider_range(slider, init_value);

    const int default_slider_value =
        static_cast<int>(std::round(
                             ((init_value - _setup.min) / value_range)
                             * static_cast<double>(slider->maximum())
        ));
    slider->setValue(default_slider_value);

    // Compute a "usable" page step
    slider->setPageStep(static_cast<int>(std::round(value_range * 10)));

    // Style
    slider->setProperty("widget#0", QVariant::fromValue<QSlider*>(slider));

    slider->setStyleSheet(qApp->styleSheet());
    set_minimum_size(slider, _setup);

    QFont min_max_labels_font;
    min_max_labels_font.setPointSize(7);
    min_max_labels_font.setItalic(true);

    auto* const min_value_label = new QLabel();
    min_value_label->setFont(min_max_labels_font);
    min_value_label->setText(QString::number(_setup.min, 'f', decimals));
    min_value_label->setToolTip("Minimum value.");
    sight::ui::qt::detail::set_name(*min_value_label, widget_name(_setup.key, "min_label"));
    min_value_label->setAlignment(Qt::AlignCenter);
    min_value_label->setStyleSheet(qApp->styleSheet());

    auto* const max_value_label = new QLabel();
    max_value_label->setFont(min_max_labels_font);
    max_value_label->setText(QString::number(_setup.max, 'f', decimals));
    max_value_label->setToolTip("Maximum value.");
    sight::ui::qt::detail::set_name(*max_value_label, widget_name(_setup.key, "max_label"));
    max_value_label->setAlignment(Qt::AlignCenter);
    max_value_label->setStyleSheet(qApp->styleSheet());

    auto* const value_label = new QLabel();
    slider->setProperty("min_label", QVariant::fromValue<QLabel*>(min_value_label));
    slider->setProperty("max_label", QVariant::fromValue<QLabel*>(max_value_label));
    slider->setProperty("value_label", QVariant::fromValue<QLabel*>(value_label));
    value_label->setStyleSheet("QLabel { font: bold; }");
    value_label->setText(QString::number(init_value, 'f', decimals));
    value_label->setToolTip("Current value.");
    sight::module::ui::qt::settings::set_label_minimum_size(value_label, _setup.min, _setup.max, decimals);
    sight::ui::qt::detail::set_name(*value_label, widget_name(_setup.key, "value_label"));
    value_label->setAlignment(Qt::AlignCenter);
    value_label->setStyleSheet(qApp->styleSheet());

    // Slots
    {
        // Forward to the corresponding Sight signal
        QObject::connect(slider, &QSlider::valueChanged, this, &settings::on_change_double_slider);

        // Update the labels when the value or the range changes
        QObject::connect(
            slider,
            &QSlider::valueChanged,
            this,
            [value_label, slider]
            {
                sight::module::ui::qt::settings::on_double_slider_mapped(value_label, slider);
            });

        QObject::connect(
            slider,
            &QSlider::rangeChanged,
            this,
            [ = ]{on_double_slider_range_mapped(min_value_label, max_value_label, slider);});
    }

    // Sub layout setup
    {
        const auto alignment = _orientation == Qt::Vertical ? Qt::AlignCenter : Qt::Alignment {};

        auto* const first_label  = _orientation == Qt::Vertical ? max_value_label : min_value_label;
        auto* const second_label = _orientation == Qt::Vertical ? min_value_label : max_value_label;

        sub_layout->addWidget(first_label, /*scretch=*/ 0, alignment);
        sub_layout->addWidget(slider, /*scretch=*/ 0, alignment);
        sub_layout->addWidget(second_label, /*scretch=*/ 0, alignment);
        sub_layout->addWidget(value_label, /*scretch=*/ 0, alignment);
        sub_layout->setAlignment(alignment);

        if(_setup.hide_min_max)
        {
            min_value_label->hide();
            max_value_label->hide();
        }
    }

    // Reset button
    if(_setup.reset_button)
    {
        return this->create_reset_button(_setup.key, [this, slider]{on_reset_double(slider);});
    }

    return nullptr;
}

//-----------------------------------------------------------------------------

[[nodiscard]]
QPushButton* settings::create_integer_slider_widget(
    QBoxLayout* _layout,
    const int_widget& _setup,
    Qt::Orientation _orientation,
    bool _on_release
)
{
    const auto layout_direction = _orientation == Qt::Vertical ? QBoxLayout::TopToBottom : QBoxLayout::LeftToRight;
    auto* sub_layout            = new QBoxLayout {layout_direction};
    _layout->addLayout(sub_layout);
    sub_layout->setContentsMargins(0, 0, 0, 0);

    auto* slider = new QSlider();

    // Base properties
    sight::ui::qt::detail::set_name(*slider, widget_name(_setup.key));
    slider->setProperty(qt_property::s_key, QString::fromStdString(_setup.key));
    slider->setProperty(qt_property::s_count, 1);
    slider->setProperty(qt_property::s_data_index, static_cast<uint>(_setup.data_index));
    slider->setProperty("widget#0", QVariant::fromValue<QSlider*>(slider));
    // Data
    const auto obj        = data<sight::data::integer>(slider);
    const auto init_value = obj->value();

    slider->setMinimum(_setup.min);
    slider->setMaximum(_setup.max);
    slider->setValue(static_cast<int>(init_value));
    // tracking true: emit signal when value change, false: emit signal when slider released.
    slider->setTracking(!_on_release);
    connect_data(obj, _setup.key);

    // Style
    slider->setOrientation(_orientation);
    slider->setStyleSheet(qApp->styleSheet());
    set_minimum_size(slider, _setup);

    QFont min_max_labels_font;
    min_max_labels_font.setPointSize(7);
    min_max_labels_font.setItalic(true);

    auto* min_value_label = new QLabel();
    min_value_label->setFont(min_max_labels_font);
    min_value_label->setText(QString::number(slider->minimum()));
    min_value_label->setToolTip("Minimum value.");
    sight::ui::qt::detail::set_name(*min_value_label, widget_name(_setup.key, "min_label"));
    min_value_label->setAlignment(Qt::AlignCenter);
    min_value_label->setStyleSheet(qApp->styleSheet());

    auto* max_value_label = new QLabel();
    max_value_label->setFont(min_max_labels_font);
    max_value_label->setText(QString::number(slider->maximum()));
    max_value_label->setToolTip("Maximum value.");
    sight::ui::qt::detail::set_name(*max_value_label, widget_name(_setup.key, "max_label"));
    max_value_label->setAlignment(Qt::AlignCenter);
    max_value_label->setStyleSheet(qApp->styleSheet());

    auto* value_label = new QLabel();
    slider->setProperty("min_label", QVariant::fromValue<QLabel*>(min_value_label));
    slider->setProperty("max_label", QVariant::fromValue<QLabel*>(max_value_label));
    slider->setProperty("value_label", QVariant::fromValue<QLabel*>(value_label));
    value_label->setStyleSheet("QLabel { font: bold; }");
    value_label->setText(QString("%1").arg(slider->value()));
    value_label->setToolTip("Current value.");
    sight::module::ui::qt::settings::set_label_minimum_size(value_label, _setup.min, _setup.max);
    sight::ui::qt::detail::set_name(*value_label, widget_name(_setup.key, "value_label"));
    value_label->setAlignment(Qt::AlignCenter);
    value_label->setStyleSheet(qApp->styleSheet());

    // Sub layout setup
    {
        const auto alignment = _orientation == Qt::Vertical ? Qt::AlignCenter : Qt::Alignment {};

        auto* const first_label  = _orientation == Qt::Vertical ? max_value_label : min_value_label;
        auto* const second_label = _orientation == Qt::Vertical ? min_value_label : max_value_label;

        sub_layout->addWidget(first_label, /*scretch=*/ 0, alignment);
        sub_layout->addWidget(slider, /*scretch=*/ 0, alignment);
        sub_layout->addWidget(second_label, /*scretch=*/ 0, alignment);
        sub_layout->addWidget(value_label, /*scretch=*/ 0, alignment);
        sub_layout->setAlignment(alignment);

        if(_setup.hide_min_max)
        {
            min_value_label->hide();
            max_value_label->hide();
        }
    }

    // Connections
    {
        // Forward to the corresponding Sight signal
        QObject::connect(slider, &QSlider::valueChanged, this, &settings::on_change_integer);

        // Update the labels when the value or the range changes
        QObject::connect(
            slider,
            &QSlider::valueChanged,
            this,
            [value_label, slider]{sight::module::ui::qt::settings::on_slider_mapped(value_label, slider);});

        QObject::connect(
            slider,
            &QSlider::rangeChanged,
            this,
            [ = ]{on_slider_range_mapped(min_value_label, max_value_label, slider);});
    }

    // Reset button
    if(_setup.reset_button)
    {
        return this->create_reset_button(_setup.key, [this, slider]{on_reset_integer(slider);});
    }

    return nullptr;
}

//-----------------------------------------------------------------------------

[[nodiscard]]
QPushButton* settings::create_integer_spin_widget(
    QBoxLayout* _layout,
    const int_widget& _setup,
    int _count,
    Qt::Orientation _orientation
)
{
    const auto layout_direction = _orientation == Qt::Vertical ? QBoxLayout::TopToBottom : QBoxLayout::LeftToRight;
    auto* sub_layout            = new QBoxLayout {layout_direction};
    sub_layout->setContentsMargins(0, 0, 0, 0);
    _layout->addLayout(sub_layout);
    _layout->setProperty(qt_property::s_key, QString::fromStdString(_setup.key));
    _layout->setProperty(qt_property::s_data_index, static_cast<uint>(_setup.data_index));

    std::array<QSpinBox*, 3> spinboxes {};
    std::array<std::int64_t, 3> init_values {0, 0, 0};

    if(_count == 1)
    {
        const auto obj = data<sight::data::integer>(_layout);
        init_values[0] = obj->value();
        connect_data(obj, _setup.key);
    }
    else if(_count == 2)
    {
        const auto obj   = data<sight::data::ivec2>(_layout);
        const auto value = obj->value();
        std::ranges::copy(value, init_values.begin());
        connect_data(obj, _setup.key);
    }
    else if(_count == 3)
    {
        const auto obj   = data<sight::data::ivec3>(_layout);
        const auto value = obj->value();
        std::ranges::copy(value, init_values.begin());
        connect_data(obj, _setup.key);
    }

    // Spinboxes
    for(std::size_t i = 0 ; std::cmp_less(i, _count) ; ++i)
    {
        auto* spinbox = new QSpinBox();
        spinboxes[i] = spinbox;

        // Base properties
        sight::ui::qt::detail::set_name(*spinbox, widget_name(_setup.key, std::to_string(i)));
        spinbox->setProperty(qt_property::s_key, QString::fromStdString(_setup.key));
        spinbox->setProperty(qt_property::s_count, _count);
        spinbox->setProperty(qt_property::s_index, static_cast<unsigned int>(i));
        spinbox->setProperty(qt_property::s_data_index, static_cast<unsigned int>(_setup.data_index));

        spinbox->setMinimum(_setup.min);
        spinbox->setMaximum(_setup.max);
        spinbox->setValue(static_cast<int>(init_values[i]));

        // Style
        spinbox->setStyleSheet(qApp->styleSheet());
        set_minimum_size(spinbox, _setup);

        sub_layout->addWidget(spinbox);

        // Connect spinbox value with our editor
        QObject::connect(spinbox, QOverload<int>::of(&QSpinBox::valueChanged), this, &settings::on_change_integer);
    }

    QSpinBox* first_spinbox = spinboxes[0];
    sight::ui::qt::detail::set_name(*first_spinbox, widget_name(_setup.key));

    // Set a property with a pointer on each member of the group
    for(std::size_t i = 0 ; std::cmp_less(i, _count) ; ++i)
    {
        for(std::size_t j = 0 ; std::cmp_less(j, _count) ; ++j)
        {
            const std::string prop_name = std::string("widget#") + std::to_string(j);
            spinboxes[i]->setProperty(prop_name.c_str(), QVariant::fromValue<QSpinBox*>(spinboxes[j]));
        }
    }

    // Reset button
    if(_setup.reset_button)
    {
        return this->create_reset_button(
            _setup.key,
            [this, first_spinbox](){on_reset_integer(first_spinbox);});
    }

    return nullptr;
}

//-----------------------------------------------------------------------------

void settings::parse_enum_string(
    const std::string& _options,
    std::vector<std::string>& _labels,
    std::vector<std::string>& _keys,
    std::string _separators
)
{
    const boost::char_separator<char> sep(_separators.c_str());
    const boost::tokenizer<boost::char_separator<char> > tokens {_options, sep};

    for(const auto& token : tokens)
    {
        std::vector<std::string> parts;
        boost::split(parts, token, boost::is_any_of("="));

        _labels.push_back(parts[0]);
        if(parts.size() > 1)
        {
            _keys.push_back(parts[1]);
        }
        else
        {
            _keys.push_back(parts[0]);
        }
    }
}

//------------------------------------------------------------------------------

void settings::create_enum_combobox_widget(
    QBoxLayout* _layout,
    const param_widget& _setup,
    const std::vector<std::string>& _values,
    const std::vector<std::string>& _data,
    const service::config_t& _config
)
{
    auto* combo_box = new QComboBox();
    sight::ui::qt::detail::set_name(*combo_box, widget_name(_setup.key));
    combo_box->setStyleSheet(qApp->styleSheet());

    combo_box->setProperty(qt_property::s_key, QString::fromStdString(_setup.key));
    combo_box->setProperty(qt_property::s_data_index, static_cast<uint>(_setup.data_index));
    combo_box->setProperty(qt_property::s_use_index, _setup.use_index);

    // Keep the association on the widget so dynamic choices do not lose their icons or depend on row order.
    QVariantMap icons;
    for(const auto& [tag, entry] : _config)
    {
        if(tag == "item")
        {
            const auto value = entry.get<std::string>("<xmlattr>.value");
            const auto path  = core::runtime::get_module_resource_file_path(entry.get<std::string>("<xmlattr>.icon"));
            icons.insert(QString::fromStdString(value), QIcon(QString::fromStdString(path.string())));
        }
    }

    if(!icons.isEmpty())
    {
        const auto icon_size = _config.get<int>("<xmlattr>.icon_size", 24);
        SIGHT_THROW_IF("Combobox icon_size must be positive", icon_size <= 0);
        combo_box->setIconSize(QSize(icon_size, icon_size));
        combo_box->setProperty("sight_enum_icons", icons);
    }

    for(int idx = 0 ; const auto& value : _values)
    {
        combo_box->insertItem(idx, QString::fromStdString(value));
        ++idx;
    }

    // Add optional data
    for(int idx = 0 ; const auto& choice : _data)
    {
        combo_box->setItemData(idx, QString::fromStdString(choice));
        ++idx;
    }

    apply_combobox_icons(combo_box);
    _layout->addWidget(combo_box);

    show_combobox_value(combo_box, false);

    if(const auto obj = data<sight::data::string>(combo_box); obj)
    {
        connect_data(obj, _setup.key);

        QObject::connect(
            combo_box,
            QOverload<int>::of(&QComboBox::currentIndexChanged),
            this,
            [this, combo_box](int _value)
            {
                const std::string data = combo_box->itemData(_value).toString().toStdString();
                update_data<sight::data::string>(combo_box, data);
            });
    }
    else if(const auto integer_obj = data<sight::data::integer>(combo_box); integer_obj)
    {
        if(_setup.use_index)
        {
            QObject::connect(
                combo_box,
                QOverload<int>::of(&QComboBox::currentIndexChanged),
                this,
                [this, combo_box](int _value)
                {
                    update_data<sight::data::integer, std::int64_t>(combo_box, _value);
                });
        }
        else
        {
            QObject::connect(
                combo_box,
                &QComboBox::currentTextChanged,
                this,
                [this, combo_box](const QString& _value)
                {
                    update_data<sight::data::integer, std::int64_t>(combo_box, _value.toLongLong());
                });
        }

        connect_data(integer_obj, _setup.key);
    }

    // Style
    set_minimum_size(combo_box, _setup);
}

//------------------------------------------------------------------------------

void settings::create_enum_slider_widget(
    QBoxLayout* _layout,
    const param_widget& _setup,
    const std::vector<std::string>& _values,
    Qt::Orientation _orientation,
    bool _on_release
)
{
    const auto layout_direction = _orientation == Qt::Vertical ? QBoxLayout::TopToBottom : QBoxLayout::LeftToRight;

    auto* sub_layout = new QBoxLayout {layout_direction};
    sub_layout->setContentsMargins(0, 0, 0, 0);
    _layout->addLayout(sub_layout);

    std::vector<int> int_values;
    std::ranges::transform(
        _values,
        std::back_inserter(int_values),
        [](const std::string& _s){return std::stoi(_s);});

    auto* const slider = new sight::ui::qt::widget::non_linear_slider();
    slider->set_orientation(_orientation);
    set_minimum_size(slider, _setup);
    sight::ui::qt::detail::set_name(*slider, widget_name(_setup.key));
    slider->setProperty(qt_property::s_key, QString::fromStdString(_setup.key));
    slider->setProperty(qt_property::s_data_index, static_cast<uint>(_setup.data_index));
    slider->setProperty(qt_property::s_use_index, _setup.use_index);

    slider->set_values(int_values);
    slider->set_tracking(!_on_release);

    // Set the slider to the default value
    if(const auto string_obj = data<sight::data::string>(slider); string_obj)
    {
        slider->set_value(std::stoi(string_obj->value()));
        connect_data(string_obj, _setup.key);
    }
    else if(const auto integer_obj = data<sight::data::integer>(slider); integer_obj)
    {
        const auto value = integer_obj->value();

        if(_setup.use_index)
        {
            slider->set_value(int_values[static_cast<std::size_t>(value)]);
        }
        else
        {
            slider->set_value(static_cast<int>(value));
        }

        connect_data(integer_obj, _setup.key);
    }

    slider->setStyleSheet(qApp->styleSheet());

    QFont min_max_labels_font;
    min_max_labels_font.setPointSize(7);
    min_max_labels_font.setItalic(true);

    // We retrieve the values from the slider because it may have alter them when calling set_value() above.
    const auto slider_values    = slider->values();
    const auto min_value        = slider_values.front();
    auto* const min_value_label = new QLabel();
    min_value_label->setFont(min_max_labels_font);
    min_value_label->setText(QString::fromStdString(std::to_string(min_value)));
    min_value_label->setToolTip("Minimum value.");
    sight::ui::qt::detail::set_name(*min_value_label, widget_name(_setup.key, "min_label"));
    min_value_label->setAlignment(Qt::AlignCenter);
    min_value_label->setStyleSheet(qApp->styleSheet());

    const auto max_value        = slider_values.back();
    auto* const max_value_label = new QLabel();
    max_value_label->setFont(min_max_labels_font);
    max_value_label->setText(QString::fromStdString(std::to_string(max_value)));
    max_value_label->setToolTip("Maximum value.");
    sight::ui::qt::detail::set_name(*max_value_label, widget_name(_setup.key, "max_label"));
    max_value_label->setAlignment(Qt::AlignCenter);
    max_value_label->setStyleSheet(qApp->styleSheet());

    auto* value_label = new QLabel();

    value_label->setStyleSheet("QLabel { font: bold; }");
    value_label->setText(QString::number(slider->value()));
    value_label->setToolTip("Current value.");
    set_label_minimum_size(value_label, min_value, max_value);
    sight::ui::qt::detail::set_name(*value_label, widget_name(_setup.key, "value_label"));
    value_label->setAlignment(Qt::AlignCenter);
    slider->setProperty("value_label", QVariant::fromValue<QLabel*>(value_label));

    // Sub layout setup
    {
        const auto alignment = _orientation == Qt::Vertical ? Qt::AlignCenter : Qt::Alignment {};

        auto* const first_label  = _orientation == Qt::Vertical ? max_value_label : min_value_label;
        auto* const second_label = _orientation == Qt::Vertical ? min_value_label : max_value_label;

        sub_layout->addWidget(first_label, /*scretch=*/ 0, alignment);
        sub_layout->addWidget(slider, /*stretch=*/ 0, alignment);
        sub_layout->addWidget(second_label, /*scretch=*/ 0, alignment);
        sub_layout->addWidget(value_label, /*scretch=*/ 0, alignment);

        if(_setup.hide_min_max)
        {
            min_value_label->hide();
            max_value_label->hide();
        }
    }

    // Connections
    {
        // Forward to the Sight signal
        QObject::connect(
            slider,
            &sight::ui::qt::widget::non_linear_slider::value_changed,
            this,
            [this, key = _setup.key, slider, value_label, use_index = _setup.use_index](int _value)
            {
                if(const auto string_obj = data<sight::data::string>(slider); string_obj)
                {
                    update_data<sight::data::string>(slider, std::to_string(_value));
                }
                else
                {
                    if(use_index)
                    {
                        update_data<sight::data::integer>(slider, static_cast<std::int64_t>(slider->index()));
                    }
                    else
                    {
                        update_data<sight::data::integer>(slider, static_cast<std::int64_t>(_value));
                    }
                }

                value_label->setText(QString::number(_value));
            });

        // Update the labels; new choices reapply the value with the slider signals blocked
        QObject::connect(
            slider,
            &sight::ui::qt::widget::non_linear_slider::range_changed,
            [ = ](int _min, int _max)
            {
                min_value_label->setText(QString::number(_min));
                max_value_label->setText(QString::number(_max));
                value_label->setText(QString::number(slider->value()));
            });
    }
}

//-----------------------------------------------------------------------------

void settings::create_tickmarks_widget(
    QBoxLayout* _layout,
    const param_widget& _setup,
    const std::vector<std::string>& _values
)
{
    auto* tick_widget = new sight::ui::qt::widget::tickmarks_slider();
    tick_widget->setProperty(
        qt_property::s_key,
        QString::fromStdString(_setup.key)
    );
    tick_widget->setProperty(
        qt_property::s_data_index,
        static_cast<uint>(_setup.data_index)
    );

    sight::ui::qt::detail::set_name(*tick_widget, widget_name(_setup.key));
    tick_widget->set_tick_values(_values);
    tick_widget->set_current_tick(0);
    tick_widget->setMinimumSize(100, 50);

    if(const auto string_obj = data<sight::data::string>(tick_widget); string_obj)
    {
        tick_widget->set_current_value(string_obj->value());
        connect_data(string_obj, _setup.key);
    }
    else if(const auto integer_obj = data<sight::data::integer>(tick_widget); integer_obj)
    {
        tick_widget->set_current_tick(static_cast<int>(integer_obj->value()));
        connect_data(integer_obj, _setup.key);
    }

    connect(
        tick_widget,
        &sight::ui::qt::widget::tickmarks_slider::value_changed,
        this,
        [this, tick_widget](int /*_index*/)
        {
            if(auto str = data<sight::data::string>(tick_widget))
            {
                update_data<sight::data::string>(tick_widget, tick_widget->current_value());
            }
            else
            {
                update_data<sight::data::integer>(tick_widget, static_cast<std::int64_t>(tick_widget->current_tick()));
            }
        });

    _layout->addWidget(tick_widget);
    std::string options = boost::algorithm::join(_values, ",");

    this->update_tickmarks(tick_widget, options);
}

//-----------------------------------------------------------------------------

void settings::create_enum_button_bar_widget(
    QBoxLayout* _layout,
    const param_widget& _setup,
    const std::vector<enum_button_param>& _button_list,
    const int _width,
    const int _height,
    const int _spacing,
    const std::string& _style,
    Qt::Orientation _orientation
)
{
    const auto layout_direction = _orientation == Qt::Vertical ? QBoxLayout::TopToBottom : QBoxLayout::LeftToRight;

    auto* sub_layout = new QBoxLayout {layout_direction};
    sub_layout->setContentsMargins(0, 0, 0, 0);

    if(_spacing != 0)
    {
        sub_layout->setSpacing(_spacing);
    }

    _layout->addLayout(sub_layout);

    // create a button group to deactivate the buttons on selection
    auto* button_bar_group = new QButtonGroup(sub_layout);
    sight::ui::qt::detail::set_name(*button_bar_group, widget_name(_setup.key));

    // create the buttons from the provided list
    int button_index                = 0;
    const auto is_button_bar        = _width != 0 || _height != 0;
    const auto widget_uses_joystick = m_widget_joysticks.contains(_setup.key);
    for(const auto& button_param : _button_list)
    {
        auto* enum_button = new QToolButton();
        button_bar_group->addButton(enum_button);

        // Named after its value, to find it when the service is updated through a slot
        sight::ui::qt::detail::set_name(*enum_button, widget_name(_setup.key, button_param.value));
        enum_button->setProperty(qt_property::s_key, QString::fromStdString(_setup.key));
        enum_button->setProperty(qt_property::s_data_index, static_cast<uint>(_setup.data_index));

        enum_button->setIcon(QIcon(QString::fromStdString(button_param.icon_path)));
        enum_button->setToolTip(QString::fromStdString(button_param.label));
        enum_button->setCheckable(true);
        enum_button->setProperty("class", "buttonBar");
        enum_button->setProperty("value", QString::fromStdString(button_param.value));
        enum_button->setProperty("button_index", button_index);

        enum_button->setText(QString::fromStdString(button_param.label));

        enum_button->setStyleSheet(
            QString::fromLatin1(
                S_BUTTON_WITHOUT_BORDER.data(),
                S_BUTTON_WITHOUT_BORDER.size()
            )
        );

        if(_orientation == Qt::Vertical)
        {
            enum_button->setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Expanding);
        }
        else
        {
            enum_button->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Maximum);
        }

        if(_style == "ToolButtonTextOnly")
        {
            enum_button->setToolButtonStyle(Qt::ToolButtonTextOnly);
        }
        else if(_style == "ToolButtonTextBesideIcon")
        {
            enum_button->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
        }
        else if(_style == "ToolButtonTextUnderIcon")
        {
            enum_button->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
        }
        else if(_style == "ToolButtonFollowStyle")
        {
            enum_button->setToolButtonStyle(Qt::ToolButtonFollowStyle);
        }
        else
        {
            enum_button->setToolButtonStyle(Qt::ToolButtonIconOnly);
        }

        // create an effect to make it gray when not selected, and full color when selected
        auto* effect = new QGraphicsColorizeEffect;
        effect->setColor(QColor(10, 10, 10));
        effect->setStrength(0.7);
        enum_button->setGraphicsEffect(effect);

        // the size depends on the configuration. xml > qss
        if(is_button_bar)
        {
            // the size is provided through the xml config. Don't use the qss and ignore _setup.min_size
            const int width  = _width == 0 ? _height : _width;
            const int height = _height == 0 ? _width : _height;
            enum_button->setIconSize({width, height});
        }
        else
        {
            // the size is not provided through the xml. Use the qss style.
            enum_button->setProperty("class", "buttonBarTouchFriendly");
        }

        // add the button in the grid at its place
        sub_layout->addWidget(enum_button, 0, Qt::AlignCenter);

        // create the connection to fire signals when the button is clicked
        QObject::connect(
            enum_button,
            &QToolButton::clicked,
            this,
            [this, button_param, enum_button, button_index]
            {
                if(const auto string_obj = data<sight::data::string>(enum_button); string_obj == nullptr)
                {
                    update_data<sight::data::integer>(enum_button, static_cast<std::int64_t>(button_index));
                }
                else
                {
                    update_data<sight::data::string>(enum_button, button_param.value);
                }
            });

        // create connection to change the display (gray/full color) when the selection state changes
        QObject::connect(
            enum_button,
            &QAbstractButton::toggled,
            [ = ](bool _checked)
            {
                QGraphicsEffect* effect = enum_button->graphicsEffect();
                effect->setEnabled(!_checked);
            });

        const bool is_string = data<sight::data::string>(enum_button) != nullptr;

        // Set the slider to the default value
        if(is_string)
        {
            // set the default value
            const auto obj        = data<sight::data::string>(enum_button);
            const auto init_value = obj->value();
            connect_data(obj, _setup.key);

            if(button_param.value == init_value)
            {
                enum_button->toggle();
                if(widget_uses_joystick)
                {
                    enum_button->setStyleSheet(
                        QString::fromLatin1(
                            S_BUTTON_WITH_BORDER.data(),
                            S_BUTTON_WITH_BORDER.size()
                        )
                    );
                }
            }
        }
        else
        {
            const auto obj        = data<sight::data::integer>(enum_button);
            const auto init_value = obj->value();
            connect_data(obj, _setup.key);
            if(button_index == init_value)
            {
                enum_button->toggle();
                if(widget_uses_joystick)
                {
                    enum_button->setStyleSheet(
                        QString::fromLatin1(
                            S_BUTTON_WITH_BORDER.data(),
                            S_BUTTON_WITH_BORDER.size()
                        )
                    );
                }
            }
        }

        ++button_index;
    }

    // create the connection to fire signals when the button is clicked
    connect(
        button_bar_group,
        &QButtonGroup::buttonClicked,
        [button_bar_group, widget_uses_joystick](QAbstractButton* _selected_button)
        {
            if(widget_uses_joystick)
            {
                for(const auto& button : button_bar_group->buttons())
                {
                    button->setStyleSheet(
                        QString::fromLatin1(
                            S_BUTTON_WITHOUT_BORDER.data(),
                            S_BUTTON_WITHOUT_BORDER.size()
                        )
                    );
                }

                _selected_button->setStyleSheet(
                    QString::fromLatin1(
                        S_BUTTON_WITH_BORDER.data(),
                        S_BUTTON_WITH_BORDER.size()
                    )
                );
            }
        });
}

//-----------------------------------------------------------------------------

[[nodiscard]]
QPushButton* settings::create_text_widget(QBoxLayout* _layout, const param_widget& _setup, const std::string& _type)
{
    auto* edit     = new QLineEdit();
    const auto key = QString::fromStdString(_setup.key);
    sight::ui::qt::detail::set_name(*edit, widget_name(_setup.key));

    // Base properties
    edit->setProperty(qt_property::s_key, key);
    edit->setProperty(qt_property::s_data_index, static_cast<uint>(_setup.data_index));

    // Data
    const auto obj        = data<sight::data::string>(edit);
    const auto init_value = obj->value();
    edit->setText(QString::fromStdString(init_value));
    connect_data(obj, _setup.key);

    edit->setStyleSheet(qApp->styleSheet());
    edit->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Maximum);
    set_minimum_size(edit, _setup);

    _layout->addWidget(edit);

    // Forward to the Sight signal
    QObject::connect(
        edit,
        &QLineEdit::textChanged,
        this,
        [this, key = _setup.key, edit](QString _value)
        {
            update_data<sight::data::string>(edit, _value.toStdString());
        });

    QPushButton* dir_selector = nullptr;

    if(_type == "file" or _type == "file_read" or _type == "file_write")
    {
        dir_selector = new QPushButton("...");

        QObject::connect(
            dir_selector,
            &QPushButton::clicked,
            [edit, _type]()
            {
                static auto default_directory = std::make_shared<core::location::single_folder>();

                sight::ui::dialog::location dialog_file;
                dialog_file.set_title("Select file");
                dialog_file.set_default_location(default_directory);

                using sight::ui::dialog::location;
                dialog_file.set_option(_type == "file_write" ? location::write : location::read);

                dialog_file.set_type(sight::ui::dialog::location::single_file);

                auto result = std::dynamic_pointer_cast<core::location::single_file>(dialog_file.show());
                if(result)
                {
                    default_directory->set_folder(result->get_file().parent_path());
                    edit->setText(QString::fromStdString(result->get_file().string()));
                    dialog_file.save_default_location(default_directory);
                }
            });
    }
    else if(_type == "dir" or _type == "dir_read" or _type == "dir_write")
    {
        dir_selector = new QPushButton("...");

        QObject::connect(
            dir_selector,
            &QPushButton::clicked,
            [edit, _type]()
            {
                static auto default_directory = std::make_shared<core::location::single_folder>();

                sight::ui::dialog::location dialog_file;
                dialog_file.set_title("Select directory");
                dialog_file.set_default_location(default_directory);

                using sight::ui::dialog::location;
                dialog_file.set_option(_type == "dir_read" ? location::read : location::write);

                dialog_file.set_type(sight::ui::dialog::location::folder);

                const auto result = std::dynamic_pointer_cast<core::location::single_folder>(dialog_file.show());
                if(result)
                {
                    default_directory->set_folder(result->get_folder());
                    edit->setText(QString::fromStdString(result->get_folder().string()));
                    dialog_file.save_default_location(default_directory);
                }
            });
    }

    if(dir_selector != nullptr)
    {
        dir_selector->setMaximumWidth(20);
        dir_selector->setStyleSheet(qApp->styleSheet());
        _layout->addWidget(dir_selector, 0, Qt::AlignCenter);
    }

    // Reset button
    if(_setup.reset_button)
    {
        return this->create_reset_button(_setup.key, [this, edit](){on_reset_string(edit);});
    }

    return nullptr;
}

//-----------------------------------------------------------------------------

double settings::get_double_slider_value(const QSlider* _slider)
{
    const double min = _slider->property("min").toDouble();
    const double max = _slider->property("max").toDouble();

    const double value_range = max - min;
    double double_value      = min;
    if(_slider->maximum() != 0)
    {
        double_value = (static_cast<double>(_slider->value()) / _slider->maximum()) * value_range + min;
    }

    return double_value;
}

//------------------------------------------------------------------------------

std::optional<std::int64_t> settings::set_combobox_index(QComboBox* _combobox, std::int64_t _value)
{
    if(_combobox->count() == 0)
    {
        _combobox->setCurrentIndex(-1);
        return std::nullopt;
    }

    const bool invalid = _value < 0 || _value >= _combobox->count();
    _combobox->setCurrentIndex(invalid ? 0 : static_cast<int>(_value));
    return invalid ? std::optional<std::int64_t>(0) : std::nullopt;
}

//------------------------------------------------------------------------------

void settings::show_combobox_value(QComboBox* _combobox, bool _choices_changed)
{
    std::optional<std::int64_t> corrected;
    {
        // The combobox signals would write the data: the items depending on it are refreshed below
        const QSignalBlocker blocker(_combobox);

        // A value no longer among the choices shows none: the first choice would not be the value of the data
        const auto show = [_combobox](const QString& _value)
                          {
                              const auto data_index = _combobox->findData(_value);
                              _combobox->setCurrentIndex(data_index >= 0 ? data_index : _combobox->findText(_value));
                          };

        if(const auto string = data<sight::data::string>(_combobox); string)
        {
            show(QString::fromStdString(string->value()));
        }
        else if(const auto integer = data<sight::data::integer>(_combobox); integer)
        {
            if(_combobox->property(qt_property::s_use_index).toBool())
            {
                // An index out of the choices is corrected; no choice at all holds no index
                corrected = set_combobox_index(_combobox, integer->value());
                if(_choices_changed && _combobox->count() == 0 && integer->value() != -1)
                {
                    corrected = -1;
                }
            }
            else
            {
                show(QString::number(integer->value()));
            }
        }
    }

    refresh_dependents(_combobox);
    if(corrected)
    {
        write_correction<sight::data::integer>(_combobox, *corrected);
    }
}

//------------------------------------------------------------------------------

void settings::show_slider_value(QSlider* _slider)
{
    const auto real    = data<sight::data::real>(_slider);
    const auto integer = real ? nullptr : data<sight::data::integer>(_slider);
    std::optional<double> corrected_real;
    std::optional<std::int64_t> corrected_integer;
    {
        // Shown without the slider signals, which would write the data again
        const QSignalBlocker blocker(_slider);
        if(real)
        {
            const double min   = _slider->property("min").toDouble();
            const double max   = _slider->property("max").toDouble();
            const double value = std::min(std::max(real->value(), min), max);
            set_double_slider_range(_slider, value);
            if(value != real->value())
            {
                corrected_real = value;
            }
        }
        else if(integer)
        {
            const std::int64_t value = std::min<std::int64_t>(
                std::max<std::int64_t>(integer->value(), _slider->minimum()),
                _slider->maximum()
            );
            _slider->setValue(static_cast<int>(value));
            if(value != integer->value())
            {
                corrected_integer = value;
            }
        }
    }

    auto* const min_label   = _slider->property("min_label").value<QLabel*>();
    auto* const max_label   = _slider->property("max_label").value<QLabel*>();
    auto* const value_label = _slider->property("value_label").value<QLabel*>();
    if(real)
    {
        on_double_slider_mapped(value_label, _slider);
        on_double_slider_range_mapped(min_label, max_label, _slider);
    }
    else
    {
        on_slider_mapped(value_label, _slider);
        on_slider_range_mapped(min_label, max_label, _slider);
    }

    if(corrected_real)
    {
        write_correction<sight::data::real>(_slider, *corrected_real);
    }
    else if(corrected_integer)
    {
        write_correction<sight::data::integer>(_slider, *corrected_integer);
    }
}

//------------------------------------------------------------------------------

void settings::show_enum_slider_value(sight::ui::qt::widget::non_linear_slider* _slider)
{
    // The choices are read with the value, whichever one was modified: a producer writes them before emitting, so
    // the slider never shows a new value among old choices
    const auto index = static_cast<std::size_t>(_slider->property(qt_property::s_data_index).toUInt());
    if(const auto choices_data = std::as_const(m_values)[index].lock(); choices_data)
    {
        std::vector<std::string> labels;
        std::vector<std::string> keys;
        parse_enum_string(choices_data->value(), labels, keys);
        std::vector<int> choices;
        std::ranges::transform(labels, std::back_inserter(choices), [](const std::string& _s){return std::stoi(_s);});
        if(choices != _slider->values())
        {
            const QSignalBlocker blocker(_slider);
            _slider->set_values(choices);
        }
    }

    // The nearest choice, as a value is brought back to the nearest bound
    const auto nearest = [_slider](std::int64_t _value)
                         {
                             const auto& choices = _slider->values();
                             const auto above    = std::ranges::lower_bound(choices, _value);
                             if(above == choices.begin())
                             {
                                 return choices.front();
                             }

                             if(above == choices.end() || _value - *std::prev(above) <= *above - _value)
                             {
                                 return *std::prev(above);
                             }

                             return *above;
                         };

    std::optional<std::string> corrected_string;
    std::optional<std::int64_t> corrected_integer;
    {
        // Shown without the slider signals, which would write the data again
        const QSignalBlocker blocker(_slider);
        const bool no_choices = _slider->num_values() == 0;
        if(const auto string = data<sight::data::string>(_slider); string)
        {
            std::optional<int> value;
            try
            {
                value = std::stoi(string->value());
            }
            catch(const std::exception&)
            {
                SIGHT_WARN(get_id() << ": " << std::quoted(string->value()) << " is not an integer.");
            }

            if(no_choices)
            {
                if(value)
                {
                    _slider->set_value(*value);
                }
            }
            else
            {
                const int shown = value ? nearest(*value) : _slider->values().front();
                _slider->set_value(shown);
                if(std::to_string(shown) != string->value())
                {
                    corrected_string = std::to_string(shown);
                }
            }
        }
        else if(const auto integer = data<sight::data::integer>(_slider); integer)
        {
            const std::int64_t value = integer->value();
            if(_slider->property(qt_property::s_use_index).toBool())
            {
                if(!no_choices)
                {
                    const bool invalid = value < 0 || std::cmp_greater_equal(value, _slider->num_values());
                    _slider->set_index(invalid ? 0 : static_cast<std::size_t>(value));
                    if(invalid)
                    {
                        corrected_integer = 0;
                    }
                }
            }
            else if(no_choices)
            {
                _slider->set_value(static_cast<int>(value));
            }
            else
            {
                const int shown = nearest(value);
                _slider->set_value(shown);
                if(shown != value)
                {
                    corrected_integer = shown;
                }
            }
        }
    }

    // Refreshes the labels, which follow the slider signals
    if(_slider->num_values() != 0)
    {
        Q_EMIT _slider->range_changed(_slider->values().front(), _slider->values().back());
        if(auto* const value_label = _slider->property("value_label").value<QLabel*>(); value_label != nullptr)
        {
            value_label->setText(QString::number(_slider->value()));
        }
    }

    if(corrected_string)
    {
        write_correction<sight::data::string>(_slider, *corrected_string);
    }
    else if(corrected_integer)
    {
        write_correction<sight::data::integer>(_slider, *corrected_integer);
    }
}

//------------------------------------------------------------------------------

void settings::update_range(const std::string& _options, const std::string& _key)
{
    QObject* widget = this->get_param_widget(_key);

    // Early return if the widget is not the widget we search for
    if(widget == nullptr)
    {
        return;
    }

    this->block_signals(true);

    std::vector<std::string> values;
    std::vector<std::string> data;
    sight::module::ui::qt::settings::parse_enum_string(_options, values, data);

    if(auto* combobox = qobject_cast<QComboBox*>(widget); combobox != nullptr)
    {
        {
            const QSignalBlocker blocker(combobox);
            combobox->clear();

            for(int idx = 0 ; const auto& value : values)
            {
                combobox->insertItem(idx, QString::fromStdString(value));
                ++idx;
            }

            // Add optional data
            for(int idx = 0 ; const auto& choice : data)
            {
                combobox->setItemData(idx, QString::fromStdString(choice));
                ++idx;
            }

            apply_combobox_icons(combobox);
        }

        // The choices can change without a data value change: the value and the dependent items are shown again
        show_combobox_value(combobox, true);
    }
    else if(auto* const non_linear_slider = qobject_cast<sight::ui::qt::widget::non_linear_slider*>(widget);
            non_linear_slider != nullptr)
    {
        show_enum_slider_value(non_linear_slider);
    }
    else if(auto* const tickmarks = qobject_cast<sight::ui::qt::widget::tickmarks_slider*>(widget);
            tickmarks != nullptr)
    {
        this->update_tickmarks(tickmarks, _options);
    }

    this->block_signals(false);
}

//------------------------------------------------------------------------------

void settings::update_tickmarks(sight::ui::qt::widget::tickmarks_slider* const _tickmarks, const std::string& _options)
{
    QSignalBlocker guard(_tickmarks);

    std::vector<std::string> tick_values;
    std::vector<std::string> tick_data;
    sight::module::ui::qt::settings::parse_enum_string(_options, tick_values, tick_data);

    _tickmarks->set_tick_values(tick_values);

    if(!tick_values.empty())
    {
        if(auto string_data = settings::data<sight::data::string>(_tickmarks); string_data)
        {
            _tickmarks->set_current_value(string_data->value());
        }
        else if(auto integer_data = settings::data<sight::data::integer>(_tickmarks); integer_data)
        {
            _tickmarks->set_current_value(std::to_string(integer_data->value()));
        }
    }
}

//-----------------------------------------------------------------------------

void settings::block_signals(bool _block)
{
    m_block_signals = _block;
}

//------------------------------------------------------------------------------

void settings::update_bounds(const std::string& _key)
{
    QObject* const child = this->get_param_widget(_key);
    if(child == nullptr)
    {
        return;
    }

    // The bounds are read with the value, whichever one was modified: a producer writes the three before emitting, so
    // the widget never shows a new one next to an old one
    const auto index = static_cast<std::size_t>(child->property(qt_property::s_data_index).toUInt());
    std::optional<double> min;
    std::optional<double> max;
    if(const auto bound = std::as_const(m_min)[index].lock(); bound)
    {
        min = bound->value();
    }

    if(const auto bound = std::as_const(m_max)[index].lock(); bound)
    {
        max = bound->value();
    }

    if(auto* slider = qobject_cast<QSlider*>(child); slider != nullptr)
    {
        if(data<sight::data::real>(slider))
        {
            // Applied to the slider positions by show_slider_value()
            if(min)
            {
                slider->setProperty("min", *min);
            }

            if(max)
            {
                slider->setProperty("max", *max);
            }
        }
        else
        {
            const QSignalBlocker blocker(slider);
            slider->setMinimum(min ? static_cast<int>(*min) : slider->minimum());
            slider->setMaximum(max ? static_cast<int>(*max) : slider->maximum());
        }

        show_slider_value(slider);
    }
    else if(!show_spin_box_values(child, min, max))
    {
        SIGHT_ERROR(get_id() << ": Widget " << std::quoted(_key) << " must be a slider or spin box");
    }
}

//-----------------------------------------------------------------------------

bool settings::show_spin_box_values(QObject* _widget, std::optional<double> _min, std::optional<double> _max)
{
    if(qobject_cast<QSpinBox*>(_widget) == nullptr && qobject_cast<QDoubleSpinBox*>(_widget) == nullptr)
    {
        return false;
    }

    // Shows each value of the data in its spin box, brought back within the bounds, then writes a value it corrected
    const auto show = [&]<class DATATYPE>(const sight::csptr<DATATYPE>& _data)
                      {
                          if(!_data)
                          {
                              return;
                          }

                          auto value          = _data->value();
                          bool corrected      = false;
                          const auto show_one =
                              [&](auto& _component, std::size_t _index)
                              {
                                  using component_t = std::remove_cvref_t<decltype(_component)>;
                                  using spin_t      = std::conditional_t<std::is_integral_v<component_t>, QSpinBox,
                                                                         QDoubleSpinBox>;
                                  using spin_value_t = decltype(std::declval<spin_t>().value());

                                  const auto property = QStringLiteral("widget#%1").arg(_index).toLatin1();
                                  auto* const spin    = _widget->property(property.constData()).value<spin_t*>();

                                  // Shown without the spin box signals, which would write the data again
                                  const QSignalBlocker blocker(spin);
                                  spin->setMinimum(_min ? static_cast<spin_value_t>(*_min) : spin->minimum());
                                  spin->setMaximum(_max ? static_cast<spin_value_t>(*_max) : spin->maximum());

                                  const auto shown = std::min(
                                      std::max(_component, static_cast<component_t>(spin->minimum())),
                                      static_cast<component_t>(spin->maximum())
                                  );
                                  corrected  = corrected || shown != _component;
                                  _component = shown;
                                  spin->setValue(static_cast<spin_value_t>(shown));
                              };

                          if constexpr(std::is_arithmetic_v<decltype(value)>)
                          {
                              show_one(value, 0);
                          }
                          else
                          {
                              for(std::size_t index = 0 ; index < value.size() ; ++index)
                              {
                                  show_one(value[index], index);
                              }
                          }

                          if(corrected)
                          {
                              this->write_correction<DATATYPE>(_widget, value);
                          }
                      };

    show(data<sight::data::integer>(_widget));
    show(data<sight::data::real>(_widget));
    show(data<sight::data::ivec2>(_widget));
    show(data<sight::data::ivec3>(_widget));
    show(data<sight::data::dvec2>(_widget));
    show(data<sight::data::dvec3>(_widget));
    return true;
}

//-----------------------------------------------------------------------------

void settings::set_double_slider_range(QSlider* _slider, double _current_value)
{
    const double min         = _slider->property("min").toDouble();
    const double max         = _slider->property("max").toDouble();
    const int decimals       = _slider->property("decimals").toInt();
    const double value_range = max - min;

    // The slider's maximum internal range is [0; 2 147 483 647]
    // We could technically extend this range by setting the minimum to std::numeric_limits<int>::min()
    // but it would be ridiculous to use a slider handling so many values.
    QSignalBlocker guard(_slider);
    _slider->setMinimum(0);

    // Counted in a double, which holds the steps of any range: past INT_MAX, the slider moves by larger steps.
    constexpr double max_steps = std::numeric_limits<int>::max();
    const double steps         = std::pow(10., decimals) * value_range;
    const std::string key      = _slider->property(qt_property::s_key).toString().toStdString();
    SIGHT_ERROR_IF(
        ": The requested value range for " << std::quoted(
            key
        ) << " is too large to be handled by a double slider. "
             "Please reduce your range, the number of decimals or use a 'spin' widget.",
        steps > max_steps
    );
    const int max_slider_value = steps >= 1. ? static_cast<int>(std::min(steps, max_steps)) : 1;

    _slider->setMaximum(max_slider_value);

    // Update the slider integer value according to the new mix/max
    if(_current_value <= min)
    {
        _slider->setValue(0);
    }
    else if(_current_value > max)
    {
        _slider->setValue(max_slider_value);
    }
    else
    {
        const int slider_val = static_cast<int>(std::round(
                                                    ((_current_value - min) / value_range)
                                                    * static_cast<double>(_slider->maximum())
        ));
        _slider->setValue(slider_val);
    }
}

//-----------------------------------------------------------------------------

void settings::update_read_only(bool _read_only, const std::string& _key)
{
    const auto box_key = widget_name(_key, "box");
    for(const auto& box : m_param_boxes)
    {
        if(box->objectName() != box_key)
        {
            continue;
        }

        for(auto* spin : box->findChildren<QAbstractSpinBox*>())
        {
            spin->setReadOnly(_read_only);
        }

        box->setProperty(qt_property::s_read_only, _read_only);
        apply_item_enabled(box);
    }
}

//-----------------------------------------------------------------------------

QString settings::widget_name(std::string_view _key, std::string_view _part) const
{
    std::string name = base_id() + "/" + std::string(_key);
    if(!_part.empty())
    {
        name += "/" + std::string(_part);
    }

    return QString::fromStdString(name);
}

//-----------------------------------------------------------------------------

QObject* settings::get_param_widget(const std::string& _key)
{
    const auto key = QString::fromStdString(_key);

    const auto it = std::ranges::find_if(
        m_param_boxes,
        [box_key = widget_name(_key, "box")](const QWidget* const _w){return _w->objectName() == box_key;});

    if(it == m_param_boxes.cend())
    {
        SIGHT_DEBUG(get_id() << ": No param with '" + _key + "' found");
        return nullptr;
    }

    auto* widget = (*it)->findChild<QObject*>(widget_name(_key));

    // The child widget *MUST* exist if a parameter exists with this name, if it does not exist, this is a regression
    // caused by modifications in create_xxx_widgets.
    SIGHT_ASSERT(get_id() << ": Widget " << std::quoted(_key) << " not found in its parent box.", widget != nullptr);

    return widget;
}

//------------------------------------------------------------------------------

template<>
inline QString settings::value_to_string_label<int>(int _value, std::uint8_t /*unused*/)
{
    return QString("%1").arg(_value);
}

//------------------------------------------------------------------------------

template<>
inline QString settings::value_to_string_label<double>(double _value, std::uint8_t _decimals)
{
    return QString::number(_value, 'f', _decimals);
}

//------------------------------------------------------------------------------

template<typename T>
void settings::set_label_minimum_size(QLabel* _label, T _min, T _max, std::uint8_t _decimals)
{
    const auto min_string = value_to_string_label(_min, _decimals);
    const auto max_string = value_to_string_label(_max, _decimals);

    // Create a dummy label with same properties
    QLabel dummy_label;
    dummy_label.setFont(_label->font());
    dummy_label.setStyleSheet(_label->styleSheet());

    // Fill it with the string of the max value and request the size from Qt
    dummy_label.setText(max_string);
    const QSize size_with_max_value = dummy_label.sizeHint();

    // Fill it with the string of the min value and request the size from Qt
    dummy_label.setText(min_string);
    const QSize size_with_min_value = dummy_label.sizeHint();

    // Compute the maximum size and set it to our label
    const QSize max_size = size_with_max_value.expandedTo(size_with_min_value);
    _label->setMinimumSize(max_size);
}

//------------------------------------------------------------------------------

template<>
void settings::set_parameter<sight::data::boolean>(const bool& _val, std::string _key)
{
    this->block_signals(true);
    QObject* child      = this->get_param_widget(_key);
    auto* checkbox      = qobject_cast<QCheckBox*>(child);
    auto* switch_button = qobject_cast<sight::ui::qt::widget::switch_button*>(child);
    if(checkbox != nullptr)
    {
        checkbox->setCheckState(_val ? Qt::Checked : Qt::Unchecked);
    }

    if(switch_button != nullptr)
    {
        switch_button->set_check_state(_val ? Qt::Checked : Qt::Unchecked);
    }

    this->block_signals(false);
}

//------------------------------------------------------------------------------

template<>
void settings::set_parameter<sight::data::color>(const sight::data::color::array_t& _val, std::string _key)
{
    this->block_signals(true);
    QObject* child     = this->get_param_widget(_key);
    auto* color_button = qobject_cast<QPushButton*>(child);

    if(color_button != nullptr)
    {
        const int icon_size = color_button->style()->pixelMetric(QStyle::PM_LargeIconSize);
        QPixmap pix(icon_size, icon_size);
        QColor color_qt;
        color_qt.setRgbF(_val[0], _val[1], _val[2], _val[3]);
        pix.fill(color_qt);

        color_button->setIcon(QIcon(pix));
        color_button->setProperty("color", color_qt);
    }

    this->block_signals(false);
}

//------------------------------------------------------------------------------

template<>
void settings::set_parameter<sight::data::string>(const std::string& _val, std::string _key)
{
    const bool signals_were_blocked = m_block_signals;
    this->block_signals(true);

    QObject* widget                = this->get_param_widget(_key);
    const auto widget_use_joystick = m_widget_joysticks.contains(_key);

    auto* combobox = qobject_cast<QComboBox*>(widget);

    if(combobox != nullptr)
    {
        show_combobox_value(combobox, false);
        SIGHT_WARN_IF(
            get_id() << ": value " << std::quoted(_val) << " is not a choice of " << std::quoted(_key) << ".",
            combobox->currentIndex() < 0 && combobox->count() > 0
        );
    }
    else if(auto* non_linear_slider = qobject_cast<sight::ui::qt::widget::non_linear_slider*>(widget);
            non_linear_slider != nullptr)
    {
        show_enum_slider_value(non_linear_slider);
    }
    else if(auto* button_group = qobject_cast<QButtonGroup*>(widget);
            button_group != nullptr)
    {
        const auto enum_key = widget_name(_key, _val);

        const auto& buttons = button_group->buttons();
        auto button_it      = std::ranges::find_if(
            buttons,
            [&enum_key](const auto* const _b)
            {
                return _b->objectName() == enum_key;
            });

        auto* const selected = button_it == buttons.cend() ? nullptr : *button_it;
        if(!select_button(button_group, selected, widget_use_joystick))
        {
            SIGHT_WARN(
                get_id() << ": Value " << std::quoted(_val) << " has no visible button for "
                << std::quoted(_key)
            );
        }
    }
    else if(auto* line_edit = qobject_cast<QLineEdit*>(widget);
            line_edit != nullptr)
    {
        line_edit->setText(QString::fromStdString(_val));
    }
    else if(auto* tickmarks_widget = qobject_cast<sight::ui::qt::widget::tickmarks_slider*>(widget);
            tickmarks_widget != nullptr)
    {
        tickmarks_widget->set_current_value(_val);
    }
    else
    {
        SIGHT_ERROR("Unknown widget type in set_parameter callback");
    }

    this->block_signals(signals_were_blocked);
}

//------------------------------------------------------------------------------

template<>
void settings::set_parameter<sight::data::integer>(const std::int64_t& _val, std::string _key)
{
    const bool signals_were_blocked = m_block_signals;
    this->block_signals(true);
    QObject* widget                = this->get_param_widget(_key);
    const auto widget_use_joystick = m_widget_joysticks.contains(_key);

    const auto val = static_cast<int>(_val);
    if(qobject_cast<QSpinBox*>(widget) != nullptr || qobject_cast<QSlider*>(widget) != nullptr)
    {
        update_bounds(_key);
    }
    else if(auto* non_linear_slider = qobject_cast<sight::ui::qt::widget::non_linear_slider*>(widget);
            non_linear_slider != nullptr)
    {
        show_enum_slider_value(non_linear_slider);
    }
    else if(auto* tickmarks_widget = qobject_cast<sight::ui::qt::widget::tickmarks_slider*>(widget);
            tickmarks_widget != nullptr)
    {
        tickmarks_widget->set_current_tick(val);
    }
    else if(auto* combobox = qobject_cast<QComboBox*>(widget); combobox != nullptr)
    {
        show_combobox_value(combobox, false);
    }
    else if(auto* button_group = qobject_cast<QButtonGroup*>(widget); button_group != nullptr)
    {
        const auto button_index = static_cast<int>(_val);

        const auto& buttons  = button_group->buttons();
        const auto button_it = std::ranges::find_if(
            buttons,
            [&button_index](const auto* const _b)
            {
                return _b->property("button_index").toInt() == button_index;
            });

        auto* const selected = button_it == buttons.cend() ? nullptr : *button_it;
        if(!select_button(button_group, selected, widget_use_joystick))
        {
            SIGHT_WARN(get_id() << ": Index " << _val << " has no visible button for " << std::quoted(_key));
        }
    }

    this->block_signals(signals_were_blocked);
}

//------------------------------------------------------------------------------

void settings::refresh_button_selection(std::size_t _index, const std::string& _key)
{
    const auto value = m_settings[_index].const_lock();
    if(const auto string = std::dynamic_pointer_cast<const data::string>(value.get_shared()); string)
    {
        set_parameter<data::string>(string->value(), _key);
    }
    else if(const auto integer = std::dynamic_pointer_cast<const data::integer>(value.get_shared()); integer)
    {
        set_parameter<data::integer>(integer->value(), _key);
    }
}

//------------------------------------------------------------------------------

template<>
void settings::set_parameter<sight::data::ivec2>(const sight::data::ivec2::array_t& /*_val*/, std::string _key)
{
    this->block_signals(true);
    update_bounds(_key);

    this->block_signals(false);
}

//------------------------------------------------------------------------------

template<>
void settings::set_parameter<sight::data::ivec3>(const sight::data::ivec3::array_t& /*_val*/, std::string _key)
{
    this->block_signals(true);
    update_bounds(_key);

    this->block_signals(false);
}

//------------------------------------------------------------------------------

template<>
void settings::set_parameter<sight::data::real>(const double& /*_val*/, std::string _key)
{
    this->block_signals(true);
    update_bounds(_key);
    this->block_signals(false);
}

//------------------------------------------------------------------------------

template<>
void settings::set_parameter<sight::data::dvec2>(const sight::data::dvec2::array_t& /*_val*/, std::string _key)
{
    this->block_signals(true);
    update_bounds(_key);

    this->block_signals(false);
}

//------------------------------------------------------------------------------

template<>
void settings::set_parameter<sight::data::dvec3>(const sight::data::dvec3::array_t& /*_val*/, std::string _key)
{
    this->block_signals(true);
    update_bounds(_key);

    this->block_signals(false);
}

//------------------------------------------------------------------------------

template<class DATATYPE, class SUBTYPE>
requires std::derived_from<DATATYPE, sight::data::generic<SUBTYPE> >
std::shared_ptr<const DATATYPE> settings::data(const QObject* _widget)
{
    if(const auto data_index = _widget->property(qt_property::s_data_index); data_index.isValid())
    {
        sight::data::mt::locked_ptr<const sight::data::object> lock;
        sight::data::object::csptr obj;
        lock = m_settings[static_cast<std::size_t>(data_index.toUInt())].const_lock();
        obj  = lock.get_shared();

        const auto typed_obj = std::dynamic_pointer_cast<const DATATYPE>(obj);
        return typed_obj;
    }

    return nullptr;
}

//------------------------------------------------------------------------------

template<class DATATYPE, class SUBTYPE>
requires std::derived_from<DATATYPE, sight::data::generic<SUBTYPE> >
void settings::connect_data(const sight::csptr<DATATYPE>& _obj, const std::string& _key)
{
    const auto sig  = _obj->template signal<data::signals::modified_t>(data::signals::MODIFIED);
    const auto slot = core::com::new_slot(
        [_obj, _key, this]()
        {
            this->set_parameter<DATATYPE, SUBTYPE>(_obj->value(), _key);
        });
    slot->set_worker(this->worker());

    m_settings_slots[_key] = slot;
    sig->connect(slot);
}

//------------------------------------------------------------------------------

template<class DATATYPE, class SUBTYPE>
requires std::derived_from<DATATYPE, sight::data::generic<SUBTYPE> >
void settings::update_data(const QObject* _widget, const SUBTYPE& _val)
{
    if(const auto data_index = _widget->property(qt_property::s_data_index); data_index.isValid())
    {
        sight::data::mt::locked_ptr<sight::data::object> lock;
        sight::data::object::sptr obj;
        lock = m_settings[static_cast<std::size_t>(data_index.toUInt())].lock();
        obj  = lock.get_shared();

        const auto typed_obj = std::dynamic_pointer_cast<DATATYPE>(obj);
        typed_obj->set_value(_val);

        if(not m_block_signals)
        {
            obj->async_emit(this, data::signals::MODIFIED);
        }
    }
}

//------------------------------------------------------------------------------

template<class DATATYPE, class SUBTYPE>
requires std::derived_from<DATATYPE, sight::data::generic<SUBTYPE> >
void settings::write_correction(const QObject* _widget, const SUBTYPE& _value)
{
    // A correction changes the data: it is notified even while the widgets are refreshed from the data
    const QScopedValueRollback unblocked(m_block_signals, false);
    update_data<DATATYPE>(_widget, _value);
}

//-----------------------------------------------------------------------------

void settings::joystick_axis_direction_event(const sight::io::joystick::axis_direction_event& _event)
{
    using direction_t = sight::io::joystick::axis_direction_event::direction_t;

    SIGHT_DEBUG("Joystick alias: " << this->to_string(_event.device->alias));
    SIGHT_DEBUG("Joystick axis alias: " << this->to_string(_event.axis_alias));
    SIGHT_DEBUG("Joystick axis: " << int(_event.axis));
    SIGHT_DEBUG("Joystick direction: " << this->to_string(_event.value));

    for(const auto& [widget_key, widget_joystick] : m_widget_joysticks)
    {
        auto* const widget = get_param_widget(widget_key);

        if(auto* const button_group = dynamic_cast<QButtonGroup*>(widget); button_group != nullptr)
        {
            // Filter the joystick event to only handle the right joystick
            if((_event.axis_alias != widget_joystick.axis_1
                && _event.axis_alias != widget_joystick.axis_2)
               || _event.device->alias != widget_joystick.alias)
            {
                continue;
            }

            // Get the list of buttons
            const auto& buttons = button_group->buttons();

            // Get the checked button
            auto* const checked_button = button_group->checkedButton();

            // Find the current index of the checked button
            const auto checked_index = buttons.indexOf(checked_button);

            // Increment / decrement the index according to the joystick event
            if(_event.axis_alias == widget_joystick.axis_1 && _event.value == direction_t::left)
            {
                const auto go_left_or_down =
                    [&buttons](auto _next_index) -> auto
                    {
                        while(--_next_index >= 0)
                        {
                            if(auto* const next_button = buttons[_next_index];
                               next_button->isEnabled() && next_button->isVisible())
                            {
                                next_button->toggle();

                                return _next_index;
                            }
                        }

                        return _next_index;
                    };

                auto next_index = go_left_or_down(checked_index);

                if(next_index < 0)
                {
                    go_left_or_down(buttons.size());
                }
            }
            else if(_event.axis_alias == widget_joystick.axis_1 && _event.value == direction_t::right)
            {
                const auto go_right_or_up =
                    [&buttons](auto _next_index) -> auto
                    {
                        while(++_next_index < buttons.size())
                        {
                            if(auto* const next_button = buttons[_next_index];
                               next_button->isEnabled() && next_button->isVisible())
                            {
                                next_button->toggle();

                                return _next_index;
                            }
                        }

                        return _next_index;
                    };

                auto next_index = go_right_or_up(checked_index);

                if(next_index >= buttons.size())
                {
                    go_right_or_up(-1);
                }
            }
            else if(_event.axis_alias == widget_joystick.axis_2 && _event.value == direction_t::backward
                    && checked_button != nullptr)
            {
                checked_button->animateClick();
                button_group->idClicked(static_cast<int>(checked_index));
            }
        }
        else if(auto* const non_linear_slider = dynamic_cast<sight::ui::qt::widget::non_linear_slider*>(widget);
                non_linear_slider != nullptr)
        {
            // Filter the joystick event to only handle the right joystick
            if(_event.axis_alias != widget_joystick.axis_1
               || _event.device->alias != widget_joystick.alias)
            {
                continue;
            }

            if(_event.value == direction_t::left)
            {
                const int new_index = static_cast<int>(non_linear_slider->index()) - 1;
                non_linear_slider->set_index(
                    new_index
                    < 0 ? static_cast<std::size_t>(0) : static_cast<std::size_t>(new_index)
                );
            }
            else if(_event.value == direction_t::right)
            {
                const int new_index  = static_cast<int>(non_linear_slider->index()) + 1;
                const int last_index = std::max(0, static_cast<int>(non_linear_slider->num_values()) - 1);
                non_linear_slider->set_index(
                    new_index
                    > last_index ? static_cast<std::size_t>(last_index) : static_cast<std::size_t>(new_index)
                );
            }
        }
        else if(auto* const slider = dynamic_cast<QSlider*>(widget); slider != nullptr)
        {
            // Filter the joystick event to only handle the right joystick
            if((_event.axis_alias != widget_joystick.axis_1
                && _event.axis_alias != widget_joystick.axis_2)
               || _event.device->alias != widget_joystick.alias)
            {
                continue;
            }

            const auto get_step =
                [&_event, &slider]
                {
                    if(_event.value == direction_t::centered)
                    {
                        return 0;
                    }

                    if(_event.axis == 0)
                    {
                        return slider->singleStep();
                    }

                    if(_event.axis == 4)
                    {
                        if(slider->property("decimals").isNull() || _event.count < 10)
                        {
                            return slider->singleStep();
                        }

                        if(_event.count < 20)
                        {
                            return std::max(slider->singleStep(), slider->pageStep() / 4);
                        }

                        if(_event.count < 40)
                        {
                            return std::max(slider->singleStep(), slider->pageStep() / 3);
                        }

                        if(_event.count < 80)
                        {
                            return std::max(slider->singleStep(), slider->pageStep() / 2);
                        }

                        if(_event.count < 160)
                        {
                            return std::max(slider->singleStep(), slider->pageStep());
                        }
                    }

                    return slider->singleStep();
                };

            if(_event.axis_alias == widget_joystick.axis_2)
            {
                if(_event.value == direction_t::left)
                {
                    slider->setValue(slider->value() - get_step());
                }
                else if(_event.value == direction_t::right)
                {
                    slider->setValue(slider->value() + get_step());
                }
            }
            else if(_event.axis_alias == widget_joystick.axis_1)
            {
                if(_event.value == direction_t::right)
                {
                    slider->setValue(slider->value() + get_step());
                }
                else if(_event.value == direction_t::left)
                {
                    slider->setValue(slider->value() - get_step());
                }
            }
        }
    }
}

//-----------------------------------------------------------------------------

service::connections_t settings::auto_connections() const
{
    return {{m_enabled, data::signals::MODIFIED, "apply_enabled"}};
}

//------------------------------------------------------------------------------

void settings::apply_enabled()
{
    if(const auto enabled = m_enabled.lock())
    {
        this->set_enabled(enabled->value());
    }
}

} // namespace sight::module::ui::qt
