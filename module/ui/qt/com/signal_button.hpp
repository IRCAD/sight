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

#pragma once

#include <core/tools/failed.hpp>

#include <io/joystick/interactor.hpp>

#include <ui/__/editor.hpp>

#include <QAbstractButton>
#include <QPointer>

#include <filesystem>

namespace sight::module::ui::qt::com
{

/**
 * @brief This editor shows a button and sends a signal when it is clicked.
 *
 * If the mode is "checkable", it sends a signal with a boolean in parameter representing the "check" state.
 *
 * @section Signals Signals
 * - \b clicked(): This signal is emitted when the button is clicked.
 * - \b toggled(bool):  This signal is emitted when the button is checked.
 *
 * @section Slot Slot
 * - \b set_checked(bool): allows to check/uncheck the button.
 * - \b check(): allows to check the button.
 * - \b uncheck(): allows to uncheck the button.
 * - \b set_enabled(bool): sets the button executability.
 * - \b enable(): sets the button executable.
 * - \b disable(): sets the button inexecutable.
 * - \b set_visible(bool):s ets the button visibility.
 * - \b show(): shows the button.
 * - \b hide(): hides the button.
 *
 * @section XML XML configuration
 * @code{.xml}
   <service uid="..." type="sight::module::ui::qt::com::signal_button" >
       <config>
          <checkable>true|false</checkable>
          <radio>true|false</radio>
          <radio_group>comparison_mode</radio_group>
          <radio_size>14</radio_size>
          <text>...</text>
          <icon>...</icon>
          <text2>...</text2>
          <icon2>...</icon2>
          <checked>true|false</checked>
          <iconWidth>...</iconWidth>
          <iconHeight>...</iconHeight>
          <joystick>left/right</joystick>
       </config>
   </service>
   @endcode
 *
 * @subsection Configuration Configuration:
 * - \b text (optional, string, default=""): text displayed on the button.
 * - \b icon (optional, string, default=""): icon displayed on the button.
 * - \b checkable (optional, bool, default=false): if true, the button is checkable.
 * - \b radio (optional, bool, default=false): if true, displays a QRadioButton and makes it checkable.
 * - \b radio_group (optional, string): exclusive radio group shared by buttons in the same window.
 * - \b radio_size (optional, unsigned, default=0): radio indicator size in pixels; 0 keeps the theme size.
 * - \b enable (optional, bool, default=true): if true, the button is executable.
 * - \b text2 (optional, string, default=""): text displayed if the button is checked.
 * - \b icon2 (optional, string, default=""): icon displayed if the button is checked.
 * - \b checked (optional, bool, default=false): if true, the button is checked at start.
 * - \b iconWidth (optional, unsigned, default=0): icon width.
 * - \b iconHeight (optional, unsigned, default=0): icon height.
 * - \b joystick (optional, string, default=""): assign left or right joystick push (tz) on button click.
 */
class signal_button final : public QObject,
                            public sight::ui::editor,
                            public sight::io::joystick::interactor
{
Q_OBJECT

public:

    struct signals
    {
        using bool_t = core::com::signal<void (bool)>;
        using void_t = core::com::signal<void ()>;

        static inline const signal_key_t IS_CHECKED = "is_checked";
        /// Same as "is_checked" but kept for legacy reasons.
        static inline const signal_key_t TOGGLED   = "toggled";
        static inline const signal_key_t CLICKED   = "clicked";
        static inline const signal_key_t CHECKED   = "checked";
        static inline const signal_key_t UNCHECKED = "unchecked";
    };

    struct slots
    {
        static inline const slot_key_t SET_CHECKED = "set_checked";
        static inline const slot_key_t CHECK       = "check";
        static inline const slot_key_t UNCHECK     = "uncheck";
        static inline const slot_key_t SET_ENABLED = "set_enabled";
        static inline const slot_key_t ENABLE      = "enable";
        static inline const slot_key_t DISABLE     = "disable";
        static inline const slot_key_t SET_VISIBLE = "set_visible";
        static inline const slot_key_t SHOW        = "show";
        static inline const slot_key_t HIDE        = "hide";
    };

    /// Generates default methods as New, dynamicCast, ...
    SIGHT_DECLARE_SERVICE(signal_button, sight::ui::editor);

    /// Creates signals and slots.
    signal_button() noexcept;

    /// Destroys the service.
    ~signal_button() noexcept final;

    /// SLOT: sets the button executability.
    void set_enabled(bool _is_enabled) final;

    /// SLOT: sets the button executable.
    void enable() final;

    /// SLOT: sets the button inexecutable.
    void disable() final;

    /// SLOT: sets the button visibility.
    void set_visible(bool _is_visible) final;

    /// SLOT: shows the button.
    void show() final;

    /// SLOT: hides he button.
    void hide() final;

protected:

    /// Configures the class parameters.
    void configuring() final;

    /// Launches the editor::starting method.
    void starting() final;

    ///Does nothing.
    void updating() final;

    /// Launches the editor::stopping method.
    void stopping() final;

    /**
     * @brief Manage joystick events
     *
     * @param _event
     */
    void joystick_axis_direction_event(const sight::io::joystick::axis_direction_event& _event) final;

private Q_SLOTS:

    void on_clicked();

    void on_toggled(bool /*toggled*/);

private:

    /// SLOT: checks or unchecks the button.
    void set_checked(bool _checked);

    /// SLOT: checks the button.
    void check();

    /// SLOT: unchecks the button.
    void uncheck();

    /// Contains the button
    QPointer<QAbstractButton> m_button {nullptr};

    /// Defines the button's text.
    std::string m_text;

    /// Defines the button's text when it is checked.
    std::string m_text2;

    /// Defines the path of the button's icon.
    std::filesystem::path m_icon;

    /// Defines the path of the button's icon when it is checked.
    std::filesystem::path m_icon2;

    /// Defines if the button is checkable.
    bool m_checkable {false};

    /// Displays a radio button instead of a push button.
    bool m_radio {false};

    /// Name of the exclusive radio group within the window, or empty for an independent button.
    std::string m_radio_group;

    /// Radio indicator size in pixels, or zero to keep the theme size.
    unsigned m_radio_size {0};

    /// Defines if the button is executable.
    bool m_enable {true};

    /// Defines if the button is checked at start.
    bool m_check_at_start {false};

    /// Defines the icon width.
    unsigned m_icon_width {0};

    /// Defines the icon height.
    unsigned m_icon_height {0};

    /// Defines the button tooltip.
    std::string m_tool_tip;

    /// Left/Right or none for joystick usage.
    sight::io::joystick::joystick_t m_joystick_alias {sight::io::joystick::joystick_t::unknown};
};

} // namespace sight::module::ui::qt::com
