/************************************************************************
 *
 * Copyright (C) 2017-2026 IRCAD France
 * Copyright (C) 2017-2020 IHU Strasbourg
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

#include <data/string_serializable.hpp>

#include <ui/__/editor.hpp>

#include <QLabel>
#include <QPointer>

#include <optional>

namespace sight::module::ui::qt
{

/**
 * @brief This service is used to displays and update values (int, double or string) in a QLabel.
 * Values are set using slots or using a data::string input.
 *
 * @section Slots Slots
 * - \b set_int_parameter(int): display the value in the QLabel.
 * - \b set_double_parameter(double): display the value in the QLabel.
 * - \b set_bool_parameter(int): display the value in the QLabel.
 * - \b set_string_parameter(int): display the value in the QLabel.
 *
 * @section XML XML Configuration
 * @code{.xml}
    <service uid="..." type="sight::module::ui::qt::text_status">
        <in key="string" uid="..." />
        <label>my label</label>
        <suffix>units</suffix>
        <color>#FF0000</color>
        <decimals>2<decimals>
    </service>
   @endcode
 *
 * @subsection Input Input
 * - \b string(data::object, optional): data to display, should be displayable as a string, thus inheriting from
 * data::string_serializable.
 *
 * @subsection Configuration Configuration
 * - \b label (optional, default="") : text to show before the data
 * - \b suffix (optional, default="") : text to add after the data
 * - \b prefix.minimum (optional attribute): change value and prefix color when the numeric value reaches this minimum.
 * - \b prefix.color_at_least (optional attribute, default="green"): value and prefix color at or above the minimum.
 * - \b color_prefix (optional): color of the value and optional prefix; defaults to color.
 * - \b color_suffix (optional): fixed suffix color; defaults to color.
 * - \b prefix (optional, default=""): additional text before the suffix.
 * - \b color (optional, default="red") : needed color of the displayed label in a CSS style as names (ex: red),
 * rgb/rgba (ex: rgb(0,255,137,0.3)) or hexadecimal (ex: #355C66).
 * - \b size (optional, default="14pt") : size of the font used in the label, as supported by 'font-size' QSS attribute
 * - \b weight (optional, default="bold") : normal, bold any value supported by 'font-weight' QSS attribute
 * - \b decimals (optional, default="2") : if a sight::data::real data is provided, number of decimals to display
 * - \b word_wrap (optional, default="false") : enable/disable word wrap in the label. Wrapped values expand
 *   horizontally to use the available row width.
 */
class text_status final : public QObject,
                          public sight::ui::editor
{
public:

    /// Generates default methods as New, dynamicCast, ...
    SIGHT_DECLARE_SERVICE(text_status, sight::ui::editor);

    struct slots
    {
        using double_t = core::com::slot<void (double)>;
        using int_t    = core::com::slot<void (int)>;
        using bool_t   = core::com::slot<void (bool)>;
        using string_t = core::com::slot<void (std::string)>;

        static inline const slot_key_t SET_DOUBLE_PARAMETER = "set_double_parameter";
        static inline const slot_key_t SET_INT_PARAMETER    = "set_int_parameter";
        static inline const slot_key_t SET_BOOL_PARAMETER   = "set_bool_parameter";
        static inline const slot_key_t SET_STRING_PARAMETER = "set_string_parameter";
    };

    /// Initializes slots and member.
    text_status();

    /// Destroys the service.
    ~text_status() override = default;

protected:

    /// Configures the service.
    void configuring() override;

    /// Installs the layout and gets the input data if it exists and displays it.
    void starting() override;

    /// Gets the input data if it exists and displays it.
    void updating() override;

    /// Destroys the layout.
    void stopping() override;

    /**
     * @brief Proposals to connect service slots to associated object signals.
     * @return A map of each proposed connection.
     *
     * Connect data::signals::MODIFIED of s_STRING_INPUT to service::slots::UPDATE
     */
    connections_t auto_connections() const override;

private:

    /// Sets the interger to display.
    void set_int_parameter(int _val);

    /// Sets the double to display.
    void set_double_parameter(double _val);

    /// Sets the boolean to display.
    void set_bool_parameter(bool _val);

    /// Sets the string to display.
    void set_string_parameter(std::string _val);

    /// Update the value and prefix colors according to the displayed value and the configured minimum.
    void update_prefix_color();

    /// Stores the label.
    QPointer<QLabel> m_label_value;

    /// Stores the static text to be displayed.
    QPointer<QLabel> m_label_static_text;

    /// Stores the suffix.
    QPointer<QLabel> m_suffix_value;

    /// Stores the prefix.
    QPointer<QLabel> m_prefix_value;

    std::optional<double> m_prefix_minimum;
    QString m_text_style;
    QString m_prefix_color_below;
    QString m_prefix_color_at_least;

    /// Number of decimals if we display a float value
    int m_decimals {2};

    static constexpr std::string_view STRING_INPUT = "string";
    data::ptr<data::object, sight::data::access::in> m_string {this, STRING_INPUT, true};
};

} // namespace sight::module::ui::qt
