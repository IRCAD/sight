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

#pragma once

#include <io/joystick/interactor.hpp>

#include <data/boolean.hpp>
#include <data/real.hpp>
#include <data/string.hpp>

#include <ui/__/editor.hpp>
#include <ui/qt/widget/non_linear_slider.hpp>
#include <ui/qt/widget/switch_button.hpp>
#include <ui/qt/widget/tickmarks_slider.hpp>

#include <QCheckBox>
#include <QComboBox>
#include <QGridLayout>
#include <QGroupBox>
#include <QLabel>
#include <QObject>
#include <QPointer>
#include <QPushButton>
#include <QSlider>

#include <functional>
#include <map>
#include <optional>

namespace sight::module::ui::qt
{

/**
 * @brief Generic editor to interact with properties.
 *
 * It allows to setup an editor with several properties.
 * User changes update the bound data and emit MODIFIED. External data changes refresh the matching widgets.
 * Supported types include booleans, integers, reals, colors, strings, and two- or three-component numeric vectors.
 *
 * @section Data
 * - \b config.enabled [sight::data::boolean] (optional): enables or disables the complete editor group.
 * - \b item.data [sight::data::object] (mandatory): value edited by the matching item.
 * - \b item.values [sight::data::string] (optional): tokenized values of the matching item.
 * - \b item.min [sight::data::real] (optional): minimum bound of the matching item.
 * - \b item.max [sight::data::real] (optional): maximum bound of the matching item.
 * - \b item.visible, item.enabled [sight::data::boolean] (optional): item presentation and availability.
 * - \b item.item.visible, item.item.enabled [sight::data::boolean] (optional): buttonBar button state.
 * - \b item.item.label [sight::data::string] (optional): buttonBar button text.
 *
 * @section XML XML Configuration
 *
 * The configuration with several objects is as follows:
 *
 * @code{.xml}
       <service uid="..." type="sight::module::ui::qt::settings" >
        <config scrollable="true" />
        <item data="${...}" name="label1" key="param1" />
        <item data="${...}" name="label2" key="param2"  min="1.5" max="42.42" depends="param1" />
        <item data="${...}" name="label3" key="int" min="0" max="2" depends="param1" depends_reverse="true" />
        <item data="${...}" name="label4" key="param4" values="p1,p2,p3" />
        <item data="${...}" name="label5" key="param5" min="0" max="255" depends="param4" depends_value="p2" />
        <item data="${...}" name="button list:" key="buttonRaw" widget="buttonBar" >
                <item value="button1" label="..." icon="..." uncheckedIcon="..."/>
                <item value="button2" label="..." icon="..."/>
                <item value="button3" icon="..."/>
            </item>
        <item data="${...}" name="label6" key="..." widget="slider" orientation="vertical" .../>
        <item data="${...}" name="mode" key="mode" widget="combobox" values="Off=Off;Rot=Rotation" icon_size="24">
            <item value="Off" icon="sight::module::ui::icons/hand.svg" />
            <item value="Rotation" icon="sight::module::ui::icons/play.svg" />
        </item>
       </service>
   @endcode
 *
 * Also, the type is defined by the type of the bound object.
 *
 * @subsection Configuration Configuration:
 * <config> tag (individual objects):
 * - \b scrollable: If true, add a scroll bar if the content doesn't fit on the screen. If false, flatten the content
 * <item> tag:
 *
 * Static attributes:
 * - \b name: label to display.
 * - \b key: widget identifier used by dependencies and runtime updates.
 * - \b hide_min_max (optional, boolean): allows to hide the min and max labels.
 * - \b widget (optional) : widget type, available for types 'sight::data::integer', 'sight::data::real',
 * 'sight::data::string'.
 * For 'sight::data::real', you can choose between a 'spin' or a 'slider' widget. Defaults to 'spin'.
 * For 'sight::data::bool', you can choose between a 'check_box' or a 'switch_button' . Defaults to 'check_box'
 * For 'sight::data::integer', you can choose between a 'spin', a 'slider', a 'combobox', a 'comboslider', a 'tickmarks'
 *  , or a 'buttonBar'.
 * For 'string', you can choose between 'text', 'file_[read/write]', 'dir_[read/write]',
 * buttonBar widget requires additional configuration.
 *     - \b value: the enum value sent when clicking on the button.
 *     - \b label (optional, string or data::string, default=""): text displayed under the button, and its tooltip.
 *       A bound string is followed on MODIFIED.
 *     - \b icon: path to the icon to display.
 * For a combobox, optional child items associate a stored \b value with an \b icon resource path.
 * The value matches the part after '=' in \b values, or the displayed text when '=' is absent, not the row index.
 * Icons are shown for the selected value and in the popup, and retained by value when choices change.
 * Choices without a matching icon remain text-only; labels and order still come from \b values.
 * - \b icon_size (optional, positive int, default=24): square combobox icon size in logical pixels when icons
 *   are configured. Comboboxes without icon mappings retain the existing size and presentation.
 *   Nonpositive sizes with configured icon mappings cause service startup to fail.
 * - \b decimals (optional): decimal places for real spin boxes and sliders. Sliders default to 2;
 *   spin boxes retain their range-derived precision when omitted.
 * - \b step (optional, double): positive single step for real spin boxes. Defaults to 1/100 of the range.
 * - \b read_only (optional, bool or data::boolean): prevents editing spin boxes and disables their reset button.
 *   Bound data notifications update the lock, including when the settings service is restarted.
 * - \b visible and \b enabled (optional, bool or data::boolean, default=true): control the item and its label,
 *   or an individual nested buttonBar item. Changes to bound booleans are observed on MODIFIED. The enabled state
 *   also respects item dependencies. A hidden or unknown button selection leaves the data unchanged.
 * - \b reset (optional, default=true): display the reset button.
 * - \b depends (optional, string): key of the dependency.
 * - \b depends_value (optional, string): displayed value of an enum dependency; several accepted values can be
 *   separated with ";".
 * - \b depends_reverse (optional, bool, default=false): reverse the dependency status checking.
 * - \b emit_on_release (optional, default = false): sliders only, if true send value when slider is released,
 * send value when value changed otherwise.
 * - \b min_width (optional, int) Minimum width, in device coordinates. @todo Support relative widget size.
 * - \b min_height (optional, int) Minimum height, in device coordinates. @todo Support relative widget size.
 * - \b use_index (optional, bool, default=true): for integer 'combobox' and 'comboslider' widgets, store the
 *   zero-based position when true (or omitted), or the selected numeric value when false. For a 'combobox',
 *   the numeric value is read from the displayed text, not from the value after '='. String comboboxes ignore
 *   this attribute and store the value after '=' (or the displayed text when '=' is absent).
 * - \b joystick (optional, string): joystick alias to use for the widget. It can be 'left' or 'right'.
 * - \b joystick_axis (optional, string): joystick axes to use for the widget. It can be a combination up to three axes.
 *                                        Allowed values: 'rx', 'ry', 'rz', 'tx', 'ty', 'tz'.
 *
 * Runtime-adjustable attributes:
 * - \b values: for 'combobox', 'comboslider', or 'tickmarks' widgets. It accepts either a literal list or a
 *   \c sight::data::string binding. Values are separated by ',', ' ', or ';'. A displayed label and its stored value
 *   can be separated with '='. For example,
 *   \c values="BLEND=imageBlend,CHECKERBOARD=imageCheckerboard" displays \c BLEND and \c CHECKERBOARD while storing
 *   \c imageBlend and \c imageCheckerboard in a bound \c sight::data::string. Integer comboboxes instead store
 *   the position or the displayed numeric value according to \c use_index.
 * - \b min and \b max: for integer and real widgets. Each accepts either a literal numeric value or a
 *   \c sight::data::real binding. For integer widgets, the received value is converted with \c static_cast<int>.
 *
 * Literal values are read when the service starts. Bound \c sight::data::string and \c sight::data::real objects are
 * also observed: changing them and emitting \c sight::data::signals::MODIFIED refreshes the corresponding widget.
 *
 * @subsection Bounds Values and bounds
 * A slider or a spin box always shows a value between its \b min and \b max. When its data is modified, the widget
 * only shows the new value: it does not write the data again. The only exception is a value outside the bounds: the
 * widget brings it back to the nearest bound, writes it in the data and emits \c MODIFIED, as if a user had moved it.
 *
 * @code{.cpp}
       // Bounds 0-50: the widget shows 50, and the data becomes 50 and is notified
       gain->set_value(80);
       gain->async_emit(sight::data::signals::MODIFIED);
   @endcode
 *
 * Each time the min, the max or the value is modified, the widget reads all three again. A producer that changes the
 * bounds and the value together, a device for instance, writes the three before emitting anything: the widget then
 * never sees the new value with the old bounds, and corrects nothing.
 *
 * @code{.cpp}
       // Bounds 0-50 become 60-100 with the value 80: nothing is corrected
       min->set_value(60.);
       max->set_value(100.);
       gain->set_value(80);
       min->async_emit(sight::data::signals::MODIFIED);
       max->async_emit(sight::data::signals::MODIFIED);
       gain->async_emit(sight::data::signals::MODIFIED);
   @endcode
 *
 * Writing and emitting them one at a time instead can show the value with an old bound, and write that bound in the
 * data.
 *
 * A comboslider follows the same rule with its choices: the value and the choices are read together, and a value
 * that is no longer among the choices is replaced by the nearest one, written and notified.
 *
 * @code{.cpp}
       // Choices 25;50;90 become 37;70;105 with the value 90 left alone: the data becomes 105 and is notified
       choices->set_value("37;70;105");
       choices->async_emit(sight::data::signals::MODIFIED);
   @endcode
 *
 * Combobox selection depends on the bound data type and \c use_index:
 * - For \c sight::data::integer with \c use_index="true" or no \c use_index attribute, the data is the zero-based
 *   index. For example, selecting "20" from \c values="10;20;30" stores 1. A valid index is preserved when the
 *   choices change, even if the label at that position changes. For a non-empty list, a negative or out-of-range
 *   index selects the first item and updates the bound data to 0, emitting \c MODIFIED unless signals are blocked.
 *   This normalization applies at startup, after a choices update, and after an external data change.
 *   An empty list has no selection and leaves the bound integer unchanged.
 * - For \c sight::data::integer with \c use_index="false", the displayed text must be an integer. Selecting "20"
 *   from \c values="10;20;30" stores 20. External values select the matching displayed text; if no text matches,
 *   the selection stays as it is and the data is not normalized. After a choices update, an unmatched value leaves
 *   the first item selected (or no selection for an empty list). A non-numeric selection converts to 0.
 * - For \c sight::data::string, \c use_index has no effect: selecting "BLEND" from
 *   \c values="BLEND=imageBlend;CHECKERBOARD=imageCheckerboard" stores "imageBlend".
 *
 * @code{.xml}
 *     <!-- Static values and bounds -->
 *     <item data="${enum_value}" values="low,medium,high" />
 *     <item data="${numeric_value}" min="0" max="100" />
 *
 *     <!-- Integer combobox: selecting "20" stores 1 when use_index is omitted or true -->
 *     <item data="${choice_index}" widget="combobox" values="10;20;30" />
 *     <item data="${choice_index}" widget="combobox" values="10;20;30" use_index="true" />
 *     <!-- Integer combobox: selecting "20" stores 20 -->
 *     <item data="${choice_value}" widget="combobox" values="10;20;30" use_index="false" />
 *
 *     <!-- Dynamically updated values and bounds -->
 *     <item data="${enum_value}" values="${list_of_values}" />
 *     <item data="${numeric_value}" min="${minimum}" max="${maximum}" />
 * @endcode
 */
class settings : public QObject,
                 public sight::ui::editor,
                 public sight::io::joystick::interactor
{
Q_OBJECT

public:

    SIGHT_DECLARE_SERVICE(settings, sight::ui::editor);

    struct enum_button_param
    {
        std::string value {};
        std::string label {};
        std::string icon_path {};
    };

    struct param_widget
    {
        std::string name {};
        std::string key {};
        std::size_t data_index {0};
        std::string default_value {};
        bool reset_button {true};
        bool hide_min_max {false};
        bool preference {false};
        boost::optional<int> min_width {};
        boost::optional<int> min_height {};
        bool use_index {true};
    };

    struct qt_property
    {
        inline static const char* s_key        = "key";
        inline static const char* s_data_index = "data_index";
        inline static const char* s_count      = "count";
        inline static const char* s_index      = "index";
        inline static const char* s_use_index  = "use_index";

        // Item box state, combined by apply_item_enabled()
        inline static const char* s_label           = "item_label";
        inline static const char* s_item_enabled    = "item_enabled";
        inline static const char* s_depends_enabled = "depends_enabled";
        inline static const char* s_read_only       = "read_only";
    };

    template<typename T>
    struct scalar_widget : param_widget
    {
        T min = T {0};
        T max = T {1};
    };

    using int_widget = scalar_widget<int>;

    struct double_widget : scalar_widget<double>
    {
        boost::optional<int> decimals {};
        boost::optional<double> step {};
    };

    settings() noexcept;

    /// Destructor. Does nothing
    ~settings() noexcept override = default;

    /**
     * @brief Called on all dependent widget to update it.
     * @param _watched Widget to update.
     * @param _event Event type, only care about ::QEvent::EnabledChange
     * @return False.
     */
    bool eventFilter(QObject* _watched, QEvent* _event) override;

protected:

    service::connections_t auto_connections() const override;

    /// Configure the editor.
    void configuring() override;

    /// Initializes Qt input widgets for settings according to xml configuration
    void starting() override;

    /// This method launches the editor::stopping method
    void stopping() override;

    /// This method is used to update services. Does nothing
    void updating() override;

    /**
     * @brief Manage joystick events
     *
     * @param _event
     */
    void joystick_axis_direction_event(const sight::io::joystick::axis_direction_event& _event) final;

private:

    /// Observe config.enabled to enable or disable the complete settings group.
    void apply_enabled();

private Q_SLOTS:

    /**
     * @brief Called when a dependency widget state (enable or disable) has changed to modify the state of the child
     * widget.
     * @param _check_box Dependency widget.
     * @param _widget Child widget.
     * @param _reverse Reverse the state check.
     */
    static void on_depends_changed(QCheckBox* _check_box, QWidget* _widget, bool _reverse);

    /**
     * @brief Called when a dependency widget state (enable or disable) has changed to modify the state of the child
     * widget.
     * @param _switch_button Dependency widget.
     * @param _widget Child widget.
     * @param _reverse Reverse the state check.
     */
    static void on_depends_changed(
        sight::ui::qt::widget::switch_button* _switch_button,
        QWidget* _widget,
        bool _reverse
    );

    /**
     * @brief Called when a dependency widget state (enable or disable) has changed to modify the state of the child
     * widget.
     * @param _combo_box Dependency widget.
     * @param _widget Child widget.
     * @param _value Value of the combo box.
     * @param _reverse Reverse the state check.
     */
    static void on_depends_changed(QComboBox* _combo_box, QWidget* _widget, const std::string& _value, bool _reverse);

    /// This method is called when a color button is clicked
    void on_color_button();

    /// This method is called when an integer value changes
    void on_change_integer(int _value);

    /// This method is called when a double value changes
    void on_change_double(double _value);

    /// This method is called when a double slider value changes
    void on_change_double_slider(int _value);

    /// This method is called to connect sliders to their labels
    static void on_slider_mapped(QLabel* _label, QSlider* _slider);

    /// This method is called to connect double sliders to their labels
    static void on_double_slider_mapped(QLabel* _label, QSlider* _slider);

    /// This method is called to connect reset buttons and checkboxes
    void on_reset_boolean(QWidget* _widget);

    /// This method is called to connect reset buttons and color widgets
    void on_reset_color(QWidget* _widget);

    /// This method is called to connect reset buttons and sliders
    void on_reset_integer(QWidget* _widget);

    /// This method is called to connect reset buttons and sliders
    void on_reset_double(QWidget* _widget);

    /// This method is called to connect reset buttons and text widgets
    void on_reset_string(QWidget* _widget);

    /// This method is called when the integer slider range is modified, it updates the min and max labels
    static void on_slider_range_mapped(QLabel* _min_label, QLabel* _max_label, QSlider* _slider);

    /// This method is called when the double slider range is modified, it updates the min and max labels
    static void on_double_slider_range_mapped(QLabel* _min_label, QLabel* _max_label, QSlider* _slider);

private:

    /// Creates a reset button for one widget.
    /// @param _key Name of the parameter it resets.
    /// @param _on_click Slot to call when the button is clicked (when QPushButton::clicked is sent)
    /// @returns The reset button, to put in a layout of your choice, or nullptr if not required.
    [[nodiscard]]
    QPushButton* create_reset_button(const std::string& _key, std::function<void()> _on_click) const;

    /// Create a widget associated with a boolean type
    /// @returns The reset button, to put in a layout of your choice, or nullptr if not required.
    [[nodiscard]]
    QPushButton* create_bool_widget(
        QBoxLayout* _layout,
        const param_widget& _setup,
        Qt::Orientation _orientation,
        std::string _widget_type
    );

    /// Create a widget associated with a color type
    /// @returns The reset button, to put in a layout of your choice, or nullptr if not required.
    [[nodiscard]]
    QPushButton* create_color_widget(QBoxLayout* _layout, const param_widget& _setup);

    /// Create a widget associated with a double type
    /// @returns The reset button, to put in a layout of your choice, or nullptr if not required.
    [[nodiscard]]
    QPushButton* create_double_spin_widget(
        QBoxLayout* _layout,
        const double_widget& _setup,
        int _count,
        Qt::Orientation _orientation
    );

    /// Create a slider widget associated with a double type.
    /// @returns The reset button, to put in a layout of your choice, or nullptr if not required.
    [[nodiscard]]
    QPushButton* create_double_slider_widget(
        QBoxLayout* _layout,
        const double_widget& _setup,
        Qt::Orientation _orientation,
        bool _on_release
    );

    /// Create a slider widget associated with an integer type
    /// @returns The reset button, to put in a layout of your choice, or nullptr if not required.
    [[nodiscard]]
    QPushButton* create_integer_slider_widget(
        QBoxLayout* _layout,
        const int_widget& _setup,
        Qt::Orientation _orientation,
        bool _on_release
    );

    /// Create a spin widget associated with an integer type
    /// @returns The reset button, to put in a layout of your choice, or nullptr if not required.
    [[nodiscard]]
    QPushButton* create_integer_spin_widget(
        QBoxLayout* _layout,
        const int_widget& _setup,
        int _count,
        Qt::Orientation _orientation
    );

    /// Parses the string for an enum
    static void parse_enum_string(
        const std::string& _options,
        std::vector<std::string>& _labels,
        std::vector<std::string>& _keys,
        std::string _separators = ",;\n\t"
    );

    /// Create a multi-choice widget with optional value-keyed icons and logical-pixel size from _config.
    void create_enum_combobox_widget(
        QBoxLayout* _layout,
        const param_widget& _setup,
        const std::vector<std::string>& _values,
        const std::vector<std::string>& _data,
        const service::config_t& _config
    );

    /// Create a multi choice widget with integer values
    void create_enum_slider_widget(
        QBoxLayout* _layout,
        const param_widget& _setup,
        const std::vector<std::string>& _values,
        Qt::Orientation _orientation,
        bool _on_release
    );

    /// Create a tickmarks widget
    void create_tickmarks_widget(
        QBoxLayout* _layout,
        const param_widget& _setup,
        const std::vector<std::string>& _values
    );

    void create_enum_button_bar_widget(
        QBoxLayout* _layout,
        const param_widget& _setup,
        const std::vector<enum_button_param>& _button_list,
        int _width,
        int _height,
        int _spacing,
        const std::string& _style,
        Qt::Orientation _orientation
    );

    /// Create a text widget associated with a string type
    /// @returns The reset button, to put in a layout of your choice, or nullptr if not required.
    [[nodiscard]]
    QPushButton* create_text_widget(QBoxLayout* _layout, const param_widget& _setup, const std::string& _type);

    /**
     * @name Slots
     * @{
     */

    template<class DATATYPE, class SUBTYPE = DATATYPE::value_t>
    requires std::derived_from<DATATYPE, sight::data::generic<SUBTYPE> >
    void set_parameter(const SUBTYPE& _val, std::string _key);

    /// SLOT: This method is used to set an enum parameter.
    void set_enum_parameter(std::string _val, std::string _key);

    /// SLOT: This method sets an enum parameter using the index of the enum
    void set_enum_index_parameter(int /*val*/, std::string _key);

    /// Updates all enum values using a tokenized string ("value1;value2").
    void update_range(const std::string& _options, const std::string& _key);

    /**
     * @brief Shows an index in an integer combobox using indices, without writing its data.
     * @param _combobox Combobox bound to an integer with use_index enabled.
     * @param _value Requested index, checked before conversion to int.
     * @return the index shown instead, 0, when the requested one is out of a non-empty list
     */
    [[nodiscard]] static std::optional<std::int64_t> set_combobox_index(QComboBox* _combobox, std::int64_t _value);

    /**
     * @brief Writes a value a widget corrected its data to, and notifies it, as a user edit would.
     *
     * It is notified even while the widgets are refreshed from their data.
     *
     * @param _widget the widget of the data
     * @param _value the corrected value
     */
    template<class DATATYPE, class SUBTYPE = DATATYPE::value_t>
    requires std::derived_from<DATATYPE, sight::data::generic<SUBTYPE> >
    void write_correction(const QObject* _widget, const SUBTYPE& _value);

    /**
     * @brief Shows the value of the data of a combobox and refreshes the items depending on it.
     *
     * A value that is not among the choices shows none. The data is not written, except an index corrected to the
     * choices, notified, and -1 when the choices changed to none.
     *
     * @param _combobox the combobox, with its choices
     * @param _choices_changed whether the choices were just rebuilt
     */
    void show_combobox_value(QComboBox* _combobox, bool _choices_changed);

    /**
     * @brief Shows the value of the data of a slider and refreshes its labels.
     *
     * A value outside the bounds is brought back to the nearest bound, which is written in the data and notified.
     * Otherwise nothing is written.
     *
     * @param _slider an integer or real slider
     */
    void show_slider_value(QSlider* _slider);

    /**
     * @brief Shows the choices and the value of the data of a comboslider, and refreshes its labels.
     *
     * The choices and the value are read together, whichever one was modified. A value that is not among the choices
     * is replaced by the nearest one, and an index out of them by the first one: it is written in the data and
     * notified. Otherwise nothing is written.
     *
     * @param _slider a comboslider
     */
    void show_enum_slider_value(sight::ui::qt::widget::non_linear_slider* _slider);

    /// Refreshes the items depending on a widget, without the widget signals that write its data.
    void refresh_dependents(const QObject* _widget);

    /// @}

    /**
     * @brief Applies the min and max data of an item to its widget, then shows the value of its data.
     *
     * The bounds are read with the value, whichever one was modified, so the widget never checks a new value against an
     * old bound. A value outside the bounds is then brought back to the nearest bound, as show_slider_value() does.
     *
     * @param _key the key of the item
     */
    void update_bounds(const std::string& _key);

    /**
     * @brief Shows the values of the data of a spin box group, within new bounds if given.
     *
     * A value outside the bounds is brought back to the nearest bound, which is written in the data and notified.
     * Otherwise nothing is written.
     *
     * @param _widget any spin box of the group
     * @param _min the new minimum, or none to keep it
     * @param _max the new maximum, or none to keep it
     * @return false if the widget is not a spin box
     */
    bool show_spin_box_values(
        QObject* _widget,
        std::optional<double> _min,
        std::optional<double> _max
    );

    /// Updates the values of tickmarks widgets
    void update_tickmarks(
        sight::ui::qt::widget::tickmarks_slider* _tickmarks,
        const std::string& _options
    );

    /// Return the widget of the parameter with the given key, or nullptr if it does not exist
    QObject* get_param_widget(const std::string& _key);

    /**
     * @brief The object name of the widget of a key, or of one of its parts, which GUI tests and this service use to
     * find it.
     *
     * @param _key  the key of the parameter.
     * @param _part the part of its widget, or empty.
     * @return "<uid>/<key>[/<part>]".
     */
    [[nodiscard]] QString widget_name(std::string_view _key, std::string_view _part = {}) const;

    /// Compute the double slider value from a slider position.
    static double get_double_slider_value(const QSlider* _slider);

    /// Compute the double slider range according to the min and max property, update the internal slider value
    /// according to the new range
    static void set_double_slider_range(QSlider* _slider, double _current_value);

    /// Adjust the minimum size of a label according to the range values
    template<typename T>
    static void set_label_minimum_size(QLabel* _label, T _min, T _max, std::uint8_t _decimals = 0);

    template<typename T>
    static QString value_to_string_label(T _value, std::uint8_t _decimals);

    /// Block (or not) signal emission for this service
    void block_signals(bool _block);

    /// Returns the data pointer at the given index and key
    template<class DATATYPE, class SUBTYPE = DATATYPE::value_t>
    requires std::derived_from<DATATYPE,
                               sight::data::generic<SUBTYPE> > sight::csptr<DATATYPE> data(const QObject* _widget);

    template<class DATATYPE, class SUBTYPE = DATATYPE::value_t>
    requires std::derived_from<DATATYPE, sight::data::generic<SUBTYPE> >
    void connect_data(const sight::csptr<DATATYPE>& _obj, const std::string& _key);

    template<class DATATYPE, class SUBTYPE = DATATYPE::value_t>
    requires std::derived_from<DATATYPE, sight::data::generic<SUBTYPE> >
    void update_data(const QObject* _widget, const SUBTYPE& _val);

    /// if true, the signals are not emitted
    bool m_block_signals {false};

    /// The list of intermediate boxes containing each widgets. This array is processed each time we need to find
    /// a parameter with a given key (when enabling/disabling, etc.).
    /// This vector is cleared upon stopping().
    std::vector<QPointer<QWidget> > m_param_boxes;

    /// Refreshes the state of each item depending on a widget, by widget. Cleared upon stopping().
    std::multimap<const QObject*, std::function<void()> > m_dependents;

    /// Used when we bind widgets to data
    data::ptr_vector<data::object, data::access::inout> m_settings {this, "item.data"};

    /// Optional tokenized values associated with the settings items by their XML occurrence.
    data::ptr_vector<data::string, data::access::in> m_values {this, "item.values", std::nullopt};

    /// Optional minimum bounds associated with the settings items by their XML occurrence.
    data::ptr_vector<data::real, data::access::in> m_min {this, "item.min", std::nullopt};

    /// Optional maximum bounds associated with the settings items by their XML occurrence.
    data::ptr_vector<data::real, data::access::in> m_max {this, "item.max", std::nullopt};

    /// Optional editing locks associated with spin settings by their XML occurrence.
    data::ptr_vector<data::boolean, data::access::in> m_read_only {this, "item.read_only", std::nullopt};

    /// Optional visibility and availability of the settings items, by their XML occurrence.
    data::ptr_vector<data::boolean, data::access::in> m_item_visible {this, "item.visible", std::nullopt};
    data::ptr_vector<data::boolean, data::access::in> m_item_enabled {this, "item.enabled", std::nullopt};

    /// Optional visibility and availability of the buttonBar buttons, by the rank of their nested <item> tag.
    data::ptr_vector<data::boolean, data::access::in> m_button_visible {this, "item.item.visible", std::nullopt};
    data::ptr_vector<data::boolean, data::access::in> m_button_enabled {this, "item.item.enabled", std::nullopt};
    data::ptr_vector<data::string, data::access::in> m_button_label {this, "item.item.label", std::nullopt};

    /// Updates all spin boxes and the reset button belonging to the named setting.
    void update_read_only(bool _read_only, const std::string& _key);

    /// Checks the button of the current value of a buttonBar again, once its buttons were shown or hidden.
    void refresh_button_selection(std::size_t _index, const std::string& _key);

    using object_modified_t         = core::com::slot<void ()>;
    using settings_slot_container_t = std::map<std::string, sight::sptr<object_modified_t> >;
    settings_slot_container_t m_settings_slots;

    /// Slots following the data bound to item attributes (values, min, max, read_only, visible, enabled, label).
    std::vector<sight::sptr<object_modified_t> > m_attribute_slots;

    struct widget_joystick
    {
        sight::io::joystick::joystick_t  alias {sight::io::joystick::joystick_t::unknown};
        sight::io::joystick::axis_t axis_1 {sight::io::joystick::axis_t::unknown};
        sight::io::joystick::axis_t axis_2 {sight::io::joystick::axis_t::unknown};
        sight::io::joystick::axis_t axis_3 {sight::io::joystick::axis_t::unknown};
    };

    std::map<std::string, widget_joystick> m_widget_joysticks;

    ptr_in<data::boolean> m_enabled {this, "config.enabled", std::nullopt};
};

//------------------------------------------------------------------------------

} //namespace sight::module::ui::qt
