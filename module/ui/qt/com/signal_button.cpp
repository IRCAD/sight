/************************************************************************
 *
 * Copyright (C) 2015-2026 IRCAD France
 * Copyright (C) 2015-2020 IHU Strasbourg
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

#include "signal_button.hpp"

#include <core/ptree.hpp>
#include <core/runtime/path.hpp>

#include <io/joystick/interactor.hpp>

#include <ui/qt/container/widget.hpp>

#include <QButtonGroup>
#include <QPushButton>
#include <QRadioButton>
#include <QVBoxLayout>
#include <QVariant>

namespace sight::module::ui::qt::com
{

//-----------------------------------------------------------------------------

signal_button::signal_button() noexcept
{
    new_signal<signals::void_t>(signals::CLICKED);
    new_signal<signals::bool_t>(signals::IS_CHECKED);
    new_signal<signals::bool_t>(signals::TOGGLED);
    new_signal<signals::void_t>(signals::CHECKED);
    new_signal<signals::void_t>(signals::UNCHECKED);

    new_slot(slots::SET_CHECKED, &signal_button::set_checked, this);
    new_slot(slots::CHECK, &signal_button::check, this);
    new_slot(slots::UNCHECK, &signal_button::uncheck, this);
    new_slot(slots::SET_ENABLED, &signal_button::set_enabled, this);
    new_slot(slots::ENABLE, &signal_button::enable, this);
    new_slot(slots::DISABLE, &signal_button::disable, this);
    new_slot(slots::SET_VISIBLE, &signal_button::set_visible, this);
    new_slot(slots::SHOW, &signal_button::show, this);
    new_slot(slots::HIDE, &signal_button::hide, this);
}

//-----------------------------------------------------------------------------

signal_button::~signal_button() noexcept =
    default;

//-----------------------------------------------------------------------------

void signal_button::configuring()
{
    this->initialize();

    const auto configuration = this->get_config();

    const auto cfg = configuration.get_child_optional("config");

    if(cfg.has_value())
    {
        m_checkable      = cfg->get<bool>("checkable", m_checkable);
        m_radio          = cfg->get<bool>("radio", m_radio);
        m_radio_group    = cfg->get<std::string>("radio_group", m_radio_group);
        m_radio_size     = cfg->get<unsigned>("radio_size", m_radio_size);
        m_check_at_start = cfg->get<bool>("checked", m_check_at_start);
        m_enable         = cfg->get<bool>("enable", m_enable);

        m_text     = cfg->get<std::string>("text", m_text);
        m_text2    = cfg->get<std::string>("text2", m_text2);
        m_tool_tip = core::ptree::get_and_deprecate(*cfg, "tool_tip", "toolTip", "26.0", m_tool_tip);

        if(const auto icon = cfg->get_optional<std::string>("icon"); icon.has_value())
        {
            m_icon = core::runtime::get_module_resource_file_path(icon.value());
        }

        if(const auto icon = cfg->get_optional<std::string>("icon2"); icon.has_value())
        {
            m_icon2 = core::runtime::get_module_resource_file_path(icon.value());
        }

        m_joystick_alias = sight::io::joystick::interactor::to_joystick(cfg->get<std::string>("joystick", ""));

        m_icon_width  = core::ptree::get_and_deprecate(*cfg, "icon_width", "iconWidth", "26.0", m_icon_width);
        m_icon_height = core::ptree::get_and_deprecate(*cfg, "icon_height", "iconHeight", "26.0", m_icon_height);
    }
}

//-----------------------------------------------------------------------------

void signal_button::starting()
{
    this->create();

    auto qt_container = std::dynamic_pointer_cast<sight::ui::qt::container::widget>(this->get_container());

    auto* layout = new QVBoxLayout();
    if(m_radio)
    {
        m_button = new QRadioButton(QString::fromStdString(m_text));
        if(m_radio_size > 0)
        {
            m_button->setStyleSheet(
                QString("QRadioButton::indicator { width: %1px; height: %1px; border-radius: %2px; }")
                .arg(m_radio_size).arg(m_radio_size / 2 + 2)
            );
        }
    }
    else
    {
        m_button = new QPushButton(QString::fromStdString(m_text));
    }

    m_button->setEnabled(m_enable);

    m_button->setProperty("class", "signal-button");
    layout->addWidget(m_button);
    qt_container->set_layout(layout);

    if(m_radio && !m_radio_group.empty())
    {
        auto* window          = qt_container->get_qt_container()->window();
        const auto group_name = QString::fromStdString("sight_radio_group_" + m_radio_group);
        auto* group           = window->findChild<QButtonGroup*>(group_name, Qt::FindDirectChildrenOnly);
        if(group == nullptr)
        {
            group = new QButtonGroup(window);
            group->setObjectName(group_name);
        }

        group->addButton(m_button);
    }

    if(!m_tool_tip.empty())
    {
        m_button->setToolTip(QString::fromStdString(m_tool_tip));
    }

    if(!m_icon.empty())
    {
        m_button->setIcon(QIcon(QString::fromStdString(m_icon.string())));
    }

    if(m_icon_width > 0 && m_icon_height > 0)
    {
        m_button->setIconSize(QSize(static_cast<int>(m_icon_width), static_cast<int>(m_icon_height)));
    }

    if(m_checkable || m_radio)
    {
        m_button->setCheckable(true);

        const auto* group = m_button->group();
        if(m_check_at_start || (group != nullptr && group->checkedButton() == nullptr))
        {
            m_button->setChecked(true);
            if(!m_text2.empty())
            {
                m_button->setText(QString::fromStdString(m_text2));
            }

            if(!m_icon2.empty())
            {
                m_button->setIcon(QIcon(QString::fromStdString(m_icon2.string())));
            }
        }
    }

    QObject::connect(m_button.data(), &QAbstractButton::clicked, this, &signal_button::on_clicked);
    QObject::connect(m_button.data(), &QAbstractButton::toggled, this, &signal_button::on_toggled);

    if(m_joystick_alias != sight::io::joystick::joystick_t::unknown)
    {
        this->start_listening_joystick();
    }
}

//-----------------------------------------------------------------------------

void signal_button::updating()
{
}

//-----------------------------------------------------------------------------

void signal_button::stopping()
{
    this->destroy();

    if(m_joystick_alias != sight::io::joystick::joystick_t::unknown)
    {
        this->stop_listening_joystick();
    }
}

//-----------------------------------------------------------------------------

void signal_button::joystick_axis_direction_event(const sight::io::joystick::axis_direction_event& _event)
{
    if(_event.device->alias == m_joystick_alias)
    {
        if(_event.axis_alias == sight::io::joystick::axis_t::tz and _event.value
           == sight::io::joystick::axis_direction_event::direction_t::backward)
        {
            m_button->animateClick();
        }
    }
}

//-----------------------------------------------------------------------------

void signal_button::on_clicked()
{
    this->async_emit(signals::CLICKED);
}

//-----------------------------------------------------------------------------

void signal_button::on_toggled(bool _toggled)
{
    this->set_checked(_toggled);

    // legacy
    {
        this->async_emit(signals::TOGGLED, _toggled);
    }

    // current signal
    {
        this->async_emit(signals::IS_CHECKED, _toggled);
    }

    // checked/unchecked signals
    if(_toggled)
    {
        this->async_emit(signals::CHECKED);
    }
    else
    {
        this->async_emit(signals::UNCHECKED);
    }
}

//-----------------------------------------------------------------------------

void signal_button::set_checked(bool _checked)
{
    if(_checked)
    {
        if(!m_text2.empty())
        {
            m_button->setText(QString::fromStdString(m_text2));
        }

        if(!m_icon2.empty())
        {
            m_button->setIcon(QIcon(QString::fromStdString(m_icon2.string())));
        }
    }
    else
    {
        if(!m_text.empty())
        {
            m_button->setText(QString::fromStdString(m_text));
        }

        if(!m_icon.empty())
        {
            m_button->setIcon(QIcon(QString::fromStdString(m_icon.string())));
        }
    }

    // properly check/uncheck the button when this method is called from the sight slot.
    this->blockSignals(true);
    const bool auto_exclusive = m_button->autoExclusive();
    // Radio buttons in separate views are unchecked through Sight connections.
    m_button->setAutoExclusive(false);
    m_button->setChecked(_checked);
    m_button->setAutoExclusive(auto_exclusive);
    this->blockSignals(false);
}

//-----------------------------------------------------------------------------

void signal_button::check()
{
    this->set_checked(true);
}

//-----------------------------------------------------------------------------

void signal_button::uncheck()
{
    this->set_checked(false);
}

//-----------------------------------------------------------------------------

void signal_button::set_enabled(bool _is_enabled)
{
    editor::set_enabled(_is_enabled);
    // Keep this in case of signal_button is used outside a view container
    m_button->setEnabled(_is_enabled);
}

//-----------------------------------------------------------------------------

void signal_button::enable()
{
    this->set_enabled(true);
}

//-----------------------------------------------------------------------------

void signal_button::disable()
{
    this->set_enabled(false);
}

//-----------------------------------------------------------------------------

void signal_button::set_visible(bool _is_visible)
{
    editor::set_visible(_is_visible);
    // Keep this in case of signal_button is used outside a view container
    m_button->setVisible(_is_visible);
}

//-----------------------------------------------------------------------------

void signal_button::show()
{
    this->set_visible(true);
}

//-----------------------------------------------------------------------------

void signal_button::hide()
{
    this->set_visible(false);
}

//-----------------------------------------------------------------------------

} // namespace sight::module::ui::qt::com
