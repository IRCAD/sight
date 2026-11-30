/************************************************************************
 *
 * Copyright (C) 2014-2026 IRCAD France
 * Copyright (C) 2014-2020 IHU Strasbourg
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

#include "text_status.hpp"

#include <data/real.hpp>

#include <ui/qt/container/widget.hpp>

#include <QHBoxLayout>

namespace sight::module::ui::qt
{

text_status::text_status() :
    m_label_static_text(new QLabel()),
    m_suffix_value(new QLabel()),
    m_prefix_value(new QLabel())
{
    new_slot(slots::SET_DOUBLE_PARAMETER, &text_status::set_double_parameter, this);
    new_slot(slots::SET_INT_PARAMETER, &text_status::set_int_parameter, this);
    new_slot(slots::SET_BOOL_PARAMETER, &text_status::set_bool_parameter, this);
    new_slot(slots::SET_STRING_PARAMETER, &text_status::set_string_parameter, this);
}

//------------------------------------------------------------------------------

void text_status::configuring()
{
    this->initialize();

    const auto config = this->get_config();

    const auto size      = config.get<std::string>("size", "14pt");
    const auto weight    = config.get<std::string>("weight", "normal");
    const auto word_wrap = config.get<bool>("word_wrap", false);
    m_decimals = config.get<int>("decimals", m_decimals);

    const auto color        = config.get<std::string>("color", "red");
    const auto color_suffix = config.get<std::string>("color_suffix", color);
    m_prefix_color_below    = QString::fromStdString(config.get<std::string>("color_prefix", color));
    m_prefix_color_at_least = QString::fromStdString(
        config.get<std::string>("prefix.<xmlattr>.color_at_least", "green")
    );
    m_prefix_minimum.reset();
    if(const auto minimum = config.get_optional<double>("prefix.<xmlattr>.minimum"); minimum)
    {
        m_prefix_minimum = *minimum;
    }

    m_text_style = "font-size: " + QString::fromStdString(size) + ";font-weight: "
                   + QString::fromStdString(weight) + ";padding: 0px;";
    const auto stylesheet_prefix = m_text_style + "color: " + m_prefix_color_below + ";";

    m_label_value = new QLabel();
    m_label_value->setStyleSheet(stylesheet_prefix);
    m_label_value->setWordWrap(word_wrap);
    // Wrapped values fill the row instead of sharing spare width with empty prefix/suffix labels.
    if(word_wrap)
    {
        m_label_value->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    }

    m_label_static_text->setText(QString::fromStdString(config.get<std::string>("label", "")));
    m_label_static_text->setStyleSheet(m_text_style + "color: " + QString::fromStdString(color) + ";");
    m_suffix_value->setText(QString::fromStdString(config.get<std::string>("suffix", "")));
    m_suffix_value->setStyleSheet(m_text_style + "color: " + QString::fromStdString(color_suffix) + ";");
    m_prefix_value->setText(QString::fromStdString(config.get<std::string>("prefix", "")));
    m_prefix_value->setStyleSheet(stylesheet_prefix);
}

//------------------------------------------------------------------------------

void text_status::starting()
{
    this->create();

    auto* const layout = new QHBoxLayout();
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    if(!m_label_value->wordWrap())
    {
        layout->setAlignment(Qt::AlignLeft);
    }

    layout->addWidget(m_label_static_text);
    layout->addWidget(m_label_value);
    layout->addWidget(m_prefix_value);
    layout->addWidget(m_suffix_value);

    auto qt_container = std::dynamic_pointer_cast<sight::ui::qt::container::widget>(this->get_container());
    qt_container->set_layout(layout);
    m_label_static_text->setVisible(!m_label_static_text->text().isEmpty());
    m_prefix_value->setVisible(!m_prefix_value->text().isEmpty());
    m_suffix_value->setVisible(!m_suffix_value->text().isEmpty());

    this->updating();
}

//------------------------------------------------------------------------------

service::connections_t text_status::auto_connections() const
{
    service::connections_t connections;
    connections.push(STRING_INPUT, data::signals::MODIFIED, service::slots::UPDATE);

    return connections;
}

//------------------------------------------------------------------------------

void text_status::updating()
{
    if(const auto string_input = m_string.lock(); string_input)
    {
        if(const auto real = std::dynamic_pointer_cast<const data::real>(string_input.get_shared()); real)
        {
            m_label_value->setText(QString::number(real->value(), 'f', m_decimals));
        }
        else if(const auto string =
                    std::dynamic_pointer_cast<const data::string_serializable>(string_input.get_shared()); string)
        {
            m_label_value->setText(QString::fromStdString(string->to_string()));
        }
        else
        {
            SIGHT_ERROR("Provided data does inherit from data::string_serializable, it cannot be displayed as string.");
        }

        this->update_prefix_color();
        m_label_value->parentWidget()->adjustSize();
    }
}

//------------------------------------------------------------------------------

void text_status::stopping()
{
    this->destroy();
}

//------------------------------------------------------------------------------

void text_status::set_int_parameter(int _val)
{
    QString str;
    str.setNum(_val);
    m_label_value->setText(str);
    this->update_prefix_color();
}

//------------------------------------------------------------------------------

void text_status::set_double_parameter(double _val)
{
    QString str;
    str.setNum(_val, 'f', m_decimals);
    m_label_value->setText(str);
    this->update_prefix_color();
}

//------------------------------------------------------------------------------

void text_status::set_bool_parameter(bool _val)
{
    QString str(_val ? "ON" : "OFF");
    m_label_value->setText(str);
    this->update_prefix_color();
}

//------------------------------------------------------------------------------

void text_status::set_string_parameter(std::string _val)
{
    m_label_value->setText(QString::fromStdString(_val));
    this->update_prefix_color();
}

//------------------------------------------------------------------------------

void text_status::update_prefix_color()
{
    if(!m_prefix_minimum)
    {
        return;
    }

    bool numeric      = false;
    const auto value  = m_label_value->text().toDouble(&numeric);
    const auto& color = numeric && value >= *m_prefix_minimum ? m_prefix_color_at_least : m_prefix_color_below;
    const auto style  = m_text_style + "color: " + color + ";";
    m_label_value->setStyleSheet(style);
    m_prefix_value->setStyleSheet(style);
}

//------------------------------------------------------------------------------

} // namespace sight::module::ui::qt
