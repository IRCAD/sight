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

#include <ui/test/gui_fixture.hpp>

#include <data/boolean.hpp>
#include <data/integer.hpp>
#include <data/ivec2.hpp>
#include <data/real.hpp>
#include <data/string.hpp>

#include <core/com/slot.hpp>
#include <core/thread/worker.hpp>
#include <core/tools/uuid.hpp>

#include <service/op.hpp>

#include <utest/wait.hpp>

#include <doctest/doctest.h>

#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QEvent>
#include <QFormLayout>
#include <QLabel>
#include <QPushButton>
#include <QSlider>
#include <QTest>
#include <QToolButton>
#include <QWidget>

#include <array>
#include <atomic>
#include <limits>
#include <memory>
#include <string>
#include <string_view>

namespace sight::module::ui::qt::ut
{

//------------------------------------------------------------------------------

/// The name settings gives the widget of _key, or one of its parts: "<service uid>/<key>[/<part>]".
static std::string name(const service::base::sptr& _service, std::string_view _key)
{
    return _service->base_id() + "/" + std::string(_key);
}

//------------------------------------------------------------------------------

static void add_item(
    service::config_t& _config,
    const std::string& _key,
    const std::string& _type,
    const std::string& _depends       = {},
    const std::string& _depends_value = {})
{
    service::config_t item;
    item.put("<xmlattr>.name", _key);
    item.put("<xmlattr>.key", _key);
    item.put("<xmlattr>.data", _key + "_data");
    item.put("<xmlattr>.reset", "false");
    if(_type == "integer")
    {
        item.put("<xmlattr>.widget", "spin");
    }

    if(_type == "combobox" || _type == "plain_combobox")
    {
        item.put("<xmlattr>.widget", "combobox");
        item.put("<xmlattr>.values", _type == "combobox" ? "Alpha=alpha;Beta=beta;Gamma=gamma" : "Alpha;Beta");
    }

    if(!_depends.empty())
    {
        item.put(
            "<xmlattr>.depends",
            _depends
        );
        if(!_depends_value.empty())
        {
            item.put("<xmlattr>.depends_value", _depends_value);
        }
    }

    _config.add_child("item", item);
}

//------------------------------------------------------------------------------

namespace
{

/// Counts the widgets shown as windows: a widget shown before it has a parent flashes on screen as a window.
struct window_show_counter : QObject
{
    int count {0};

    //------------------------------------------------------------------------------

    bool eventFilter(QObject* _watched, QEvent* _event) override
    {
        if(_event->type() == QEvent::Show && _watched->isWidgetType() && static_cast<QWidget*>(_watched)->isWindow())
        {
            ++count;
        }

        return false;
    }
};

} // namespace

} // namespace sight::module::ui::qt::ut

TEST_SUITE("sight::module::ui::qt::settings")
{
    TEST_CASE_FIXTURE(sight::ui::test::gui_fixture, "button_bars_observe_visibility_enabled_and_label")
    {
        test_service(
            "sight::module::ui::qt::settings",
            [](const sight::service::base::sptr& _service)
        {
            auto first   = std::make_shared<sight::data::string>("first");
            auto second  = std::make_shared<sight::data::string>("second");
            auto visible = std::make_shared<sight::data::boolean>(true);
            auto enabled = std::make_shared<sight::data::boolean>(false);
            auto label   = std::make_shared<sight::data::string>("Second (?)");
            auto worker  = sight::core::thread::get_default_worker();
            sight::service::config_t config;
            for(const auto& [key, value] : std::vector<std::pair<std::string, std::string> > {
                {"bar1", "first"}, {"bar2", "second"}
            })
            {
                sight::service::config_t bar;
                bar.put("<xmlattr>.name", key);
                bar.put("<xmlattr>.key", key);
                bar.put("<xmlattr>.data", key + "_data");
                bar.put("<xmlattr>.widget", "buttonBar");
                sight::service::config_t button;
                button.put("<xmlattr>.value", value);
                button.put("<xmlattr>.icon", "sight::module::ui::icons/hand.svg");
                if(key == "bar2")
                {
                    button.put("<xmlattr>.visible", "visible");
                    button.put("<xmlattr>.enabled", "enabled");
                    button.put("<xmlattr>.label", "label");
                }
                else
                {
                    button.put("<xmlattr>.label", "First");
                }

                bar.add_child("item", button);
                if(key == "bar1")
                {
                    sight::service::config_t hidden_button;
                    hidden_button.put("<xmlattr>.value", "hidden");
                    hidden_button.put("<xmlattr>.icon", "sight::module::ui::icons/hand.svg");
                    hidden_button.put("<xmlattr>.visible", false);
                    hidden_button.put("<xmlattr>.enabled", false);
                    bar.add_child("item", hidden_button);
                }

                config.add_child("item", bar);
            }

            _service->set_inout(first, "item.data", true, false, 0);
            _service->set_inout(second, "item.data", true, false, 1);
            _service->set_input(visible, "item.item.visible", true, false, 2);
            _service->set_input(enabled, "item.item.enabled", true, false, 2);
            _service->set_input(label, "item.item.label", true, false, 2);
            worker->post_task<void>([&]{_service->configure(config); _service->start().get();}).get();
            const auto first_name  = sight::module::ui::qt::ut::name(_service, "bar1/first");
            const auto hidden_name = sight::module::ui::qt::ut::name(_service, "bar1/hidden");
            const auto second_name = sight::module::ui::qt::ut::name(_service, "bar2/second");
            const auto text        = [](auto* _w){return _w->text().toStdString();};
            CHECK(query_widget<QToolButton>(first_name, text) == "First");
            CHECK(query_widget<QToolButton>(second_name, text) == "Second (?)");
            CHECK(query_widget<QToolButton>(first_name, [](auto* _w){return _w->isChecked();}) == true);
            CHECK(query_widget<QToolButton>(hidden_name, [](auto* _w){return _w->isHidden();}) == true);
            CHECK(query_widget<QToolButton>(hidden_name, [](auto* _w){return _w->isEnabled();}) == false);
            CHECK(query_widget<QToolButton>(second_name, [](auto* _w){return _w->isChecked();}) == true);
            CHECK(query_widget<QToolButton>(second_name, [](auto* _w){return _w->isEnabled();}) == false);
            worker->post_task<void>(
                [&]
            {
                visible->set_value(false);
                visible->async_emit(sight::data::signals::MODIFIED);
                enabled->set_value(true);
                enabled->async_emit(sight::data::signals::MODIFIED);
                label->set_value("Second (C5-2R60S-3)");
                label->async_emit(sight::data::signals::MODIFIED);
            }).get();
            SIGHT_TEST_FAIL_WAIT(query_widget<QToolButton>(second_name, text) == "Second (C5-2R60S-3)");
            SIGHT_TEST_FAIL_WAIT(query_widget<QToolButton>(second_name, [](auto* _w){return _w->isHidden();}) == true);
            SIGHT_TEST_FAIL_WAIT(query_widget<QToolButton>(second_name, [](auto* _w){return _w->isEnabled();}) == true);
            CHECK(query_widget<QToolButton>(second_name, [](auto* _w){return _w->isChecked();}) == false);
            CHECK(query_widget<QToolButton>(first_name, [](auto* _w){return _w->isChecked();}) == true);
            CHECK(second->value() == "second");
            worker->post_task<void>(
                [&]
            {
                visible->set_value(true);
                visible->async_emit(sight::data::signals::MODIFIED);
            }).get();
            SIGHT_TEST_FAIL_WAIT(query_widget<QToolButton>(second_name, [](auto* _w){return _w->isChecked();}) == true);
            worker->post_task<void>(
                [&]
            {
                second->set_value("unknown");
                second->async_emit(sight::data::signals::MODIFIED);
            }).get();
            SIGHT_TEST_FAIL_WAIT(
                query_widget<QToolButton>(
                    second_name,
                    [](auto* _w)
            {
                return _w->isChecked();
            }) == false
            );
            CHECK(second->value() == "unknown");
            worker->post_task<void>([&]{_service->stop().get(); _service->start().get();}).get();
            CHECK(query_widget<QToolButton>(second_name, [](auto* _w){return _w->isChecked();}) == false);
            worker->post_task<void>([&]{_service->stop().get();}).get();
        });
    }

    TEST_CASE_FIXTURE(sight::ui::test::gui_fixture, "item_state_respects_dependency")
    {
        test_service(
            "sight::module::ui::qt::settings",
            [](const sight::service::base::sptr& _service)
        {
            auto dependency    = std::make_shared<sight::data::boolean>(false);
            auto value         = std::make_shared<sight::data::boolean>(true);
            auto visible       = std::make_shared<sight::data::boolean>(false);
            auto enabled       = std::make_shared<sight::data::boolean>(false);
            auto literal_value = std::make_shared<sight::data::boolean>(true);
            auto worker        = sight::core::thread::get_default_worker();
            sight::service::config_t config;
            sight::module::ui::qt::ut::add_item(config, "dependency", "bool");
            config.back().second.put("<xmlattr>.visible", true);
            sight::service::config_t item;
            item.put("<xmlattr>.name", "dependent");
            item.put("<xmlattr>.key", "dependent");
            item.put("<xmlattr>.data", "value");
            item.put("<xmlattr>.visible", "visible");
            item.put("<xmlattr>.enabled", "enabled");
            item.put("<xmlattr>.depends", "dependency");
            config.add_child("item", item);
            sight::service::config_t literal;
            literal.put("<xmlattr>.name", "literal");
            literal.put("<xmlattr>.key", "literal");
            literal.put("<xmlattr>.data", "literal_value");
            literal.put("<xmlattr>.visible", false);
            literal.put("<xmlattr>.enabled", false);
            config.add_child("item", literal);
            _service->set_inout(dependency, "item.data", true, false, 0);
            _service->set_inout(value, "item.data", true, false, 1);
            _service->set_inout(literal_value, "item.data", true, false, 2);
            _service->set_input(visible, "item.visible", true, false, 1);
            _service->set_input(enabled, "item.enabled", true, false, 1);
            int windows_shown = -1;
            worker->post_task<void>(
                [&]
            {
                sight::module::ui::qt::ut::window_show_counter windows;
                qApp->installEventFilter(&windows);
                _service->configure(config);
                _service->start().get();
                qApp->removeEventFilter(&windows);
                windows_shown = windows.count;
            }).get();
            CHECK(windows_shown == 0);
            const auto box_name     = sight::module::ui::qt::ut::name(_service, "dependent/box");
            const auto literal_name = sight::module::ui::qt::ut::name(_service, "literal/box");

            // 1 or 0 when the form row of the box is visible or hidden, -1 when not found. Hiding only the widgets
            // of a row would keep its spacing: the row itself must be hidden.
            const auto row_visible = [](QWidget* _box)
                                     {
                                         auto* const form = qobject_cast<QFormLayout*>(_box->parentWidget()->layout());
                                         for(int row = 0 ; form != nullptr && row < form->rowCount() ; ++row)
                                         {
                                             for(const auto role : {QFormLayout::FieldRole, QFormLayout::SpanningRole})
                                             {
                                                 auto* const item = form->itemAt(row, role);
                                                 if(item != nullptr && item->layout() != nullptr
                                                    && item->layout()->indexOf(_box) >= 0)
                                                 {
                                                     return form->isRowVisible(row) ? 1 : 0;
                                                 }
                                             }
                                         }

                                         return -1;
                                     };
            CHECK(query_widget<QWidget>(literal_name, row_visible) == 0);
            CHECK(query_widget<QWidget>(box_name, row_visible) == 0);
            CHECK(query_widget<QWidget>(literal_name, [](auto* _w){return _w->isHidden();}) == true);
            CHECK(query_widget<QWidget>(literal_name, [](auto* _w){return _w->isEnabled();}) == false);
            CHECK(query_widget<QWidget>(box_name, [](auto* _w){return _w->isHidden();}) == true);
            CHECK(
                query_widget<QWidget>(
                    box_name,
                    [](QWidget* _w){return _w->property("item_label").value<QWidget*>()->isHidden();}) == true
            );
            worker->post_task<void>(
                [&]
            {
                visible->set_value(true);
                visible->async_emit(sight::data::signals::MODIFIED);
                enabled->set_value(true);
                enabled->async_emit(sight::data::signals::MODIFIED);
            }).get();
            SIGHT_TEST_FAIL_WAIT(query_widget<QWidget>(box_name, [](auto* _w){return _w->isHidden();}) == false);
            CHECK(query_widget<QWidget>(box_name, row_visible) == 1);
            CHECK(query_widget<QWidget>(box_name, [](auto* _w){return _w->isEnabled();}) == false);
            worker->post_task<void>(
                [&]
            {
                dependency->set_value(true);
                dependency->async_emit(sight::data::signals::MODIFIED);
            }).get();
            SIGHT_TEST_FAIL_WAIT(query_widget<QWidget>(box_name, [](auto* _w){return _w->isEnabled();}) == true);
            worker->post_task<void>(
                [&]
            {
                enabled->set_value(false);
                enabled->async_emit(sight::data::signals::MODIFIED);
            }).get();
            SIGHT_TEST_FAIL_WAIT(query_widget<QWidget>(box_name, [](auto* _w){return _w->isEnabled();}) == false);
            CHECK(value->value());
            worker->post_task<void>([&]{_service->stop().get();}).get();
        });
    }

    TEST_CASE_FIXTURE(sight::ui::test::gui_fixture, "integer_button_bar_preserves_unknown_and_hidden_values")
    {
        test_service(
            "sight::module::ui::qt::settings",
            [](const sight::service::base::sptr& _service)
        {
            auto value  = std::make_shared<sight::data::integer>(9);
            auto worker = sight::core::thread::get_default_worker();
            sight::service::config_t config;
            sight::service::config_t bar;
            bar.put("<xmlattr>.name", "choice");
            bar.put("<xmlattr>.key", "choice");
            bar.put("<xmlattr>.data", "value");
            bar.put("<xmlattr>.widget", "buttonBar");
            for(const auto& [name, visible] : std::vector<std::pair<std::string, bool> > {
                {"shown", true}, {"hidden", false}
            })
            {
                sight::service::config_t button;
                button.put("<xmlattr>.value", name);
                button.put("<xmlattr>.icon", "sight::module::ui::icons/hand.svg");
                button.put("<xmlattr>.visible", visible);
                bar.add_child("item", button);
            }

            config.add_child("item", bar);
            _service->set_inout(value, "item.data", true, false, 0);
            worker->post_task<void>([&]{_service->configure(config); _service->start().get();}).get();
            const auto shown_name  = sight::module::ui::qt::ut::name(_service, "choice/shown");
            const auto hidden_name = sight::module::ui::qt::ut::name(_service, "choice/hidden");
            CHECK(query_widget<QToolButton>(shown_name, [](auto* _w){return _w->isChecked();}) == false);
            CHECK(query_widget<QToolButton>(hidden_name, [](auto* _w){return _w->isChecked();}) == false);
            CHECK(value->value() == 9);
            worker->post_task<void>(
                [&]
            {
                value->set_value(0);
                value->async_emit(sight::data::signals::MODIFIED);
            }).get();
            SIGHT_TEST_FAIL_WAIT(query_widget<QToolButton>(shown_name, [](auto* _w){return _w->isChecked();}) == true);
            worker->post_task<void>(
                [&]
            {
                value->set_value(1);
                value->async_emit(sight::data::signals::MODIFIED);
            }).get();
            SIGHT_TEST_FAIL_WAIT(query_widget<QToolButton>(shown_name, [](auto* _w){return _w->isChecked();}) == false);
            CHECK(query_widget<QToolButton>(hidden_name, [](auto* _w){return _w->isChecked();}) == false);
            CHECK(value->value() == 1);
            worker->post_task<void>([&]{_service->stop().get();}).get();
        });
    }

    TEST_CASE_FIXTURE(sight::ui::test::gui_fixture, "combobox_icons_follow_values_and_external_selection")
    {
        int icon_size = 24;
        SUBCASE("default icon size")
        {
        }
        SUBCASE("custom icon size")
        {
            icon_size = 32;
        }
        test_service(
            "sight::module::ui::qt::settings",
            [&](const sight::service::base::sptr& _service)
        {
            auto mode         = std::make_shared<sight::data::string>("Rotation");
            auto plain        = std::make_shared<sight::data::string>("Beta");
            auto choices      = std::make_shared<sight::data::string>("Off=Off;Free=Free;Rot=Rotation");
            const auto worker = sight::core::thread::get_default_worker();
            sight::service::config_t config;
            sight::module::ui::qt::ut::add_item(config, "mode", "plain_combobox");
            config.put("item.<xmlattr>.values", "choices");
            if(icon_size != 24)
            {
                config.put("item.<xmlattr>.icon_size", icon_size);
            }

            for(const auto& [value, icon] : std::vector<std::pair<std::string, std::string> > {
                {"Off", "hand.svg"}, {"Free", "play.svg"}, {"Rotation", "disconnect.svg"
                }
            })
            {
                sight::service::config_t mapping;
                mapping.put("<xmlattr>.value", value);
                mapping.put("<xmlattr>.icon", "sight::module::ui::icons/" + icon);
                config.add_child("item.item", mapping);
            }

            sight::module::ui::qt::ut::add_item(config, "plain", "plain_combobox");
            _service->set_inout(mode, "item.data", true, false, 0);
            _service->set_input(choices, "item.values", true, false, 0);
            _service->set_inout(plain, "item.data", true, false, 1);
            worker->post_task<void>([&]{_service->configure(config); _service->start().get();}).get();
            const std::string mode_name = sight::module::ui::qt::ut::name(_service, "mode");
            const auto combo            = find_widget<QComboBox>(mode_name);
            const auto plain_combo      = find_widget<QComboBox>(sight::module::ui::qt::ut::name(_service, "plain"));
            REQUIRE_FALSE(combo.isNull());
            REQUIRE_FALSE(plain_combo.isNull());
            qint64 off_icon      = 0;
            qint64 free_icon     = 0;
            qint64 rotation_icon = 0;
            worker->post_task<void>(
                [&]
            {
                CHECK(combo->iconSize() == QSize(icon_size, icon_size));
                CHECK(combo->currentText() == "Rot");
                CHECK(combo->currentData().toString() == "Rotation");
                for(int index = 0 ; index < 3 ; ++index)
                {
                    CHECK_FALSE(combo->itemIcon(index).isNull());
                }

                off_icon      = combo->itemIcon(0).cacheKey();
                free_icon     = combo->itemIcon(1).cacheKey();
                rotation_icon = combo->itemIcon(2).cacheKey();
                CHECK(off_icon != free_icon);
                CHECK(rotation_icon != free_icon);
                CHECK(plain_combo->currentText() == "Beta");
                for(int index = 0 ; index < plain_combo->count() ; ++index)
                {
                    CHECK(plain_combo->itemIcon(index).isNull());
                }

                combo->setCurrentIndex(1);
                CHECK(mode->value() == "Free");
                // A controller rejection or Resume updates this same bound value.
                mode->set_value("Off");
                mode->async_emit(sight::data::signals::MODIFIED);
            }).get();
            SIGHT_TEST_FAIL_WAIT(query_widget<QComboBox>(mode_name, [](auto* _w){return _w->currentText();}) == "Off");
            worker->post_task<void>(
                [&]
            {
                choices->set_value("Rot=Rotation;Off=Off;Free=Free;Other=Other");
                choices->async_emit(sight::data::signals::MODIFIED);
            }).get();
            SIGHT_TEST_FAIL_WAIT(query_widget<QComboBox>(mode_name, [](auto* _w){return _w->count();}) == 4);
            worker->post_task<void>(
                [&]
            {
                CHECK(combo->currentData().toString() == "Off");
                CHECK(combo->itemIcon(0).cacheKey() == rotation_icon);
                CHECK(combo->itemIcon(1).cacheKey() == off_icon);
                CHECK(combo->itemIcon(2).cacheKey() == free_icon);
                CHECK(combo->itemIcon(3).isNull());
                combo->setCurrentIndex(0);
                CHECK(mode->value() == "Rotation");
                _service->stop().get();
                _service->start().get();
            }).get();
            CHECK(query_widget<QComboBox>(mode_name, [](auto* _w){return _w->currentText();}) == "Rot");
            CHECK(query_widget<QComboBox>(mode_name, [](auto* _w){return _w->itemIcon(0).isNull();}) == false);
        });
    }

    TEST_CASE_FIXTURE(sight::ui::test::gui_fixture, "real_spin_step_precision_and_read_only_survive_restart")
    {
        test_service(
            "sight::module::ui::qt::settings",
            [](const sight::service::base::sptr& _service)
        {
            auto value         = std::make_shared<sight::data::real>(123.4);
            auto locked        = std::make_shared<sight::data::boolean>(false);
            auto group_enabled = std::make_shared<sight::data::boolean>(true);
            auto worker        = sight::core::thread::get_default_worker();
            sight::service::config_t config;
            sight::module::ui::qt::ut::add_item(config, "length", "real");
            config.put("item.<xmlattr>.min", 0.);
            config.put("item.<xmlattr>.max", 100000.);
            config.put("item.<xmlattr>.step", 1.);
            config.put("item.<xmlattr>.decimals", 1);
            config.put("item.<xmlattr>.read_only", "locked");
            config.put("item.<xmlattr>.reset", true);
            _service->set_inout(value, "item.data", true, false, 0);
            _service->set_input(locked, "item.read_only", true, false, 0);
            _service->set_input(group_enabled, "config.enabled", true);
            worker->post_task<void>([&]{_service->configure(config); _service->start().get();}).get();
            const std::string length_name = sight::module::ui::qt::ut::name(_service, "length");
            auto spin                     = find_widget<QDoubleSpinBox>(length_name);
            REQUIRE_FALSE(spin.isNull());
            worker->post_task<void>(
                [&]
            {
                CHECK(spin->singleStep() == 1.);
                CHECK(spin->decimals() == 1);
                CHECK_FALSE(spin->isReadOnly());
                spin->stepUp();
                CHECK(value->value() == doctest::Approx(124.4));
                locked->set_value(true);
                locked->async_emit(sight::data::signals::MODIFIED);
            }).get();
            SIGHT_TEST_FAIL_WAIT(
                query_widget<QDoubleSpinBox>(
                    length_name,
                    [](auto* _w)
            {
                return _w->isReadOnly();
            }) == true
            );
            worker->post_task<void>(
                [&]
            {
                QTest::keyClick(spin, Qt::Key_Up);
                QTest::keyClicks(spin, "999");
                CHECK(value->value() == doctest::Approx(124.4));
                _service->stop().get();
                _service->start().get();
            }).get();
            spin = find_widget<QDoubleSpinBox>(length_name);
            REQUIRE_FALSE(spin.isNull());
            CHECK(query_widget<QDoubleSpinBox>(length_name, [](auto* _w){return _w->isReadOnly();}) == true);
            worker->post_task<void>(
                [&]
            {
                locked->set_value(false);
                locked->async_emit(sight::data::signals::MODIFIED);
            }).get();
            SIGHT_TEST_FAIL_WAIT(
                query_widget<QDoubleSpinBox>(
                    length_name,
                    [](auto* _w)
            {
                return _w->isReadOnly();
            }) == false
            );
            worker->post_task<void>(
                [&]
            {
                spin->stepDown();
                CHECK(value->value() == doctest::Approx(123.4));
                group_enabled->set_value(false);
                group_enabled->async_emit(sight::data::signals::MODIFIED);
            }).get();
            SIGHT_TEST_FAIL_WAIT(
                query_widget<QDoubleSpinBox>(length_name, [](auto* _w){return _w->isEnabled();})
                == false
            );
            worker->post_task<void>(
                [&]
            {
                locked->set_value(true);
                locked->async_emit(sight::data::signals::MODIFIED);
            }).get();
            SIGHT_TEST_FAIL_WAIT(
                query_widget<QDoubleSpinBox>(length_name, [](auto* _w){return _w->isReadOnly();})
                == true
            );
            worker->post_task<void>(
                [&]
            {
                locked->set_value(false);
                locked->async_emit(sight::data::signals::MODIFIED);
            }).get();
            SIGHT_TEST_FAIL_WAIT(
                query_widget<QDoubleSpinBox>(length_name, [](auto* _w){return _w->isReadOnly();})
                == false
            );
            worker->post_task<void>(
                [&]
            {
                group_enabled->set_value(true);
                group_enabled->async_emit(sight::data::signals::MODIFIED);
            }).get();
            const auto box_name = sight::module::ui::qt::ut::name(_service, "length/box");
            SIGHT_TEST_FAIL_WAIT(
                query_widget<QWidget>(
                    box_name,
                    [](QWidget* _w){return _w->property("reset_button").value<QPushButton*>()->isEnabled();})
                == true
            );
            worker->post_task<void>([&]{_service->stop().get();}).get();
        });
    }

    TEST_CASE_FIXTURE(sight::ui::test::gui_fixture, "settings_group_observes_enabled_data")
    {
        test_service(
            "sight::module::ui::qt::settings",
            [](const sight::service::base::sptr& _service)
        {
            auto enabled = std::make_shared<sight::data::boolean>(false);
            auto value   = std::make_shared<sight::data::boolean>(true);
            auto worker  = sight::core::thread::get_default_worker();
            sight::service::config_t config;
            sight::module::ui::qt::ut::add_item(config, "group_value", "bool");
            _service->set_inout(value, "item.data", true, false, 0);
            _service->set_input(enabled, "config.enabled", true);
            worker->post_task<void>([&]{_service->configure(config); _service->start().get();}).get();
            CHECK(
                query_widget<QCheckBox>(
                    sight::module::ui::qt::ut::name(_service, "group_value"),
                    [](auto* _w)
            {
                return _w->isEnabled();
            }) == false
            );
            for(const bool state : {true, false, true})
            {
                worker->post_task<void>(
                    [&]
                {
                    enabled->set_value(state);
                    enabled->async_emit(sight::data::signals::MODIFIED);
                }).get();
                SIGHT_TEST_FAIL_WAIT(
                    query_widget<QCheckBox>(
                        sight::module::ui::qt::ut::name(_service, "group_value"),
                        [](auto* _w)
                {
                    return _w->isEnabled();
                }) == state
                );
                CHECK(value->value());
            }

            worker->post_task<void>([&]{_service->stop().get();}).get();
        });
    }

    TEST_CASE_FIXTURE(sight::ui::test::gui_fixture, "comboslider_values_stay_among_choices_read_together")
    {
        test_service(
            "sight::module::ui::qt::settings",
            [](const sight::service::base::sptr& _service)
        {
            auto value   = std::make_shared<sight::data::integer>(90);
            auto choices = std::make_shared<sight::data::string>("25;50;90;120;150");
            auto worker  = sight::core::thread::get_default_worker();
            std::atomic<int> notifications {0};
            auto observer = sight::core::com::new_slot([&]{++notifications;});
            observer->set_worker(worker);
            auto connection = value->signal(sight::data::signals::MODIFIED)->connect(observer);

            sight::service::config_t config;
            sight::module::ui::qt::ut::add_item(config, "nonlin", "integer");
            config.put("item.<xmlattr>.widget", "comboslider");
            config.put("item.<xmlattr>.use_index", false);
            config.put("item.<xmlattr>.values", "choices");
            _service->set_inout(value, "item.data", true, false, 0);
            _service->set_input(choices, "item.values", true, false, 0);
            worker->post_task<void>([&]{_service->configure(config); _service->start().get();}).get();
            const auto labels = [&_service]
                                {
                                    std::string text;
                                    for(const auto* part : {"min_label", "value_label", "max_label"})
                                    {
                                        text += query_widget<QLabel>(
                                            sight::module::ui::qt::ut::name(_service, std::string("nonlin/") + part),
                                            [](QLabel* _label){return _label->text().toStdString();}).value_or("?")
                                                + " ";
                                    }

                                    return text;
                                };
            const auto set = [&](const auto& _data, auto _value, bool _notify = true)
                             {
                                 worker->post_task<void>(
                                     [&]
                {
                    _data->set_value(_value);
                    if(_notify)
                    {
                        _data->async_emit(sight::data::signals::MODIFIED);
                    }
                }).get();
                             };
            const auto value_is = [&](std::int64_t _value)
                                  {
                                      return worker->post_task<bool>([&]{return value->value() == _value;}).get();
                                  };
            SIGHT_TEST_FAIL_WAIT(labels() == "25 90 150 ");

            // New choices alone, without the value: it is replaced by the nearest choice, written and notified
            set(choices, std::string("37;70;105;135;160"));
            SIGHT_TEST_FAIL_WAIT((labels() == "37 105 160 " && value_is(105) && notifications == 1));

            // Choices and value written together, then notified, the value first: nothing is corrected
            set(choices, std::string("10;20;30"), false);
            set(value, std::int64_t {20}, false);
            worker->post_task<void>(
                [&]
            {
                value->async_emit(sight::data::signals::MODIFIED);
                choices->async_emit(sight::data::signals::MODIFIED);
            }).get();
            SIGHT_TEST_FAIL_WAIT((labels() == "10 20 30 " && value_is(20) && notifications == 2));

            // A value set alone, not among the choices: it is replaced by the nearest one, written and notified
            set(value, std::int64_t {26});
            SIGHT_TEST_FAIL_WAIT((labels() == "10 30 30 " && value_is(30) && notifications == 4));
            worker->post_task<void>(
                [&]
            {
                // The values set by the test, and one correction each time a value was not among the choices
                CHECK(notifications == 4);
                connection.disconnect();
                _service->stop().get();
            }).get();
        });
    }

    TEST_CASE_FIXTURE(sight::ui::test::gui_fixture, "integer_combobox_normalizes_invalid_indices")
    {
        test_service(
            "sight::module::ui::qt::settings",
            [](const sight::service::base::sptr& _service)
        {
            auto selected = std::make_shared<sight::data::integer>(std::numeric_limits<std::int64_t>::max());
            auto choices  = std::make_shared<sight::data::string>("Raw;Left eye;Right eye");
            auto worker   = sight::core::thread::get_default_worker();
            std::atomic<int> notifications {0};
            std::atomic<bool> invalid_notification {false};
            auto observer = sight::core::com::new_slot(
                [&]
            {
                ++notifications;
                invalid_notification = invalid_notification || selected->value() < 0;
            });
            observer->set_worker(worker);
            auto connection = selected->signal(sight::data::signals::MODIFIED)->connect(observer);

            auto raw_only = std::make_shared<sight::data::boolean>(true);
            sight::service::config_t config;
            sight::module::ui::qt::ut::add_item(config, "preview", "plain_combobox");
            config.put("item.<xmlattr>.values", "choices");
            sight::module::ui::qt::ut::add_item(config, "raw_only", "bool", "preview", "Raw");
            _service->set_inout(selected, "item.data", true, false, 0);
            _service->set_input(choices, "item.values", true, false, 0);
            _service->set_inout(raw_only, "item.data", true, false, 1);
            worker->post_task<void>([&]{_service->configure(config); _service->start().get();}).get();
            const auto raw_only_enabled = [&_service]
                                          {
                                              return query_widget<QWidget>(
                                                  sight::module::ui::qt::ut::name(_service, "raw_only/box"),
                                                  [](QWidget* _widget){return _widget->isEnabled();});
                                          };
            const auto combo =
                sight::ui::test::gui_fixture::find_widget<QComboBox>(
                    sight::module::ui::qt::ut::name(
                        _service,
                        "preview"
                    )
                );
            REQUIRE(combo);
            SIGHT_TEST_FAIL_WAIT(notifications >= 1);
            worker->post_task<void>(
                [&]
            {
                CHECK(selected->value() == 0);
                CHECK(combo->currentIndex() == 0);
                combo->setCurrentIndex(2);
                CHECK(selected->value() == 2);
                choices->set_value("Raw");
                choices->async_emit(sight::data::signals::MODIFIED);
            }).get();
            SIGHT_TEST_FAIL_WAIT(
                query_widget<QComboBox>(
                    sight::module::ui::qt::ut::name(
                        _service,
                        "preview"
                    ),
                    [](auto* _w){return _w->count();}) == 1
            );
            worker->post_task<void>([&]{CHECK(selected->value() == 0); CHECK(combo->currentIndex() == 0);}).get();
            CHECK_FALSE(invalid_notification);

            for(const auto value : {
                static_cast<std::int64_t>(-1),
                static_cast<std::int64_t>(4),
                std::numeric_limits<std::int64_t>::max()
            })
            {
                worker->post_task<void>(
                    [&]
                {
                    selected->set_value(value);
                    selected->async_emit(
                        sight::data::signals::MODIFIED
                    );
                }).get();
                SIGHT_TEST_FAIL_WAIT(
                    query_widget<QComboBox>(
                        sight::module::ui::qt::ut::name(_service, "preview"),
                        [&](auto*){return selected->value();}) == 0
                );
            }

            // Restore stereo and retain a valid external selection across repeated choices notifications.
            query_widget<QComboBox>(sight::module::ui::qt::ut::name(_service, "preview"), [](auto*){return 0;});
            worker->post_task<void>([]{}).get();
            const int before_choices = notifications;
            worker->post_task<void>(
                [&]
            {
                choices->set_value("Raw;Left eye;Right eye");
                choices->async_emit(
                    sight::data::signals::MODIFIED
                );
            }).get();
            SIGHT_TEST_FAIL_WAIT(
                query_widget<QComboBox>(
                    sight::module::ui::qt::ut::name(
                        _service,
                        "preview"
                    ),
                    [](auto* _w){return _w->count();}) == 3
            );

            // The index is valid in the new choices: the earlier corrections of external values are not notified again
            query_widget<QComboBox>(sight::module::ui::qt::ut::name(_service, "preview"), [](auto*){return 0;});
            worker->post_task<void>([]{}).get();
            CHECK(notifications == before_choices);
            worker->post_task<void>(
                [&]
            {
                selected->set_value(1);
                selected->async_emit(
                    sight::data::signals::MODIFIED
                );
            }).get();
            SIGHT_TEST_FAIL_WAIT(
                query_widget<QComboBox>(
                    sight::module::ui::qt::ut::name(
                        _service,
                        "preview"
                    ),
                    [](auto* _w){return _w->currentIndex();}) == 1
            );

            // The items depending on the combobox follow a value changed outside
            SIGHT_TEST_FAIL_WAIT(raw_only_enabled() == false);
            worker->post_task<void>(
                [&]
            {
                selected->set_value(0);
                selected->async_emit(sight::data::signals::MODIFIED);
            }).get();
            SIGHT_TEST_FAIL_WAIT(raw_only_enabled() == true);
            worker->post_task<void>(
                [&]
            {
                selected->set_value(1);
                selected->async_emit(sight::data::signals::MODIFIED);
            }).get();
            SIGHT_TEST_FAIL_WAIT(raw_only_enabled() == false);
            worker->post_task<void>([&]{choices->async_emit(sight::data::signals::MODIFIED);}).get();
            worker->post_task<void>([&]{CHECK(selected->value() == 1); CHECK(combo->currentIndex() == 1);}).get();
            CHECK(notifications < 30);
            worker->post_task<void>(
                [&]
            {
                choices->set_value("");
                choices->async_emit(
                    sight::data::signals::MODIFIED
                );
            }).get();
            SIGHT_TEST_FAIL_WAIT(
                query_widget<QComboBox>(
                    sight::module::ui::qt::ut::name(
                        _service,
                        "preview"
                    ),
                    [](auto* _w){return _w->count();}) == 0
            );
            SIGHT_TEST_FAIL_WAIT(
                query_widget<QComboBox>(
                    sight::module::ui::qt::ut::name(_service, "preview"),
                    [&](auto*){return selected->value();}) == -1
            );
            worker->post_task<void>([&]{connection.disconnect(); _service->stop().get();}).get();
        });
    }

    TEST_CASE_FIXTURE(sight::ui::test::gui_fixture, "combobox_non_index_values_remain_unchanged")
    {
        test_service(
            "sight::module::ui::qt::settings",
            [](const sight::service::base::sptr& _service)
        {
            auto numeric = std::make_shared<sight::data::integer>(20);
            auto text    = std::make_shared<sight::data::string>("Beta");
            sight::service::config_t config;
            sight::service::config_t item;
            item.put("<xmlattr>.data", "numeric");
            item.put("<xmlattr>.key", "numeric");
            item.put("<xmlattr>.name", "Numeric");
            item.put("<xmlattr>.widget", "combobox");
            item.put("<xmlattr>.values", "10;20");
            item.put("<xmlattr>.use_index", false);
            item.put("<xmlattr>.reset", false);
            config.add_child("item", item);
            sight::module::ui::qt::ut::add_item(config, "text", "plain_combobox");
            auto numeric_choices = std::make_shared<sight::data::string>("10;20");
            _service->set_inout(numeric, "item.data", true, false, 0);
            _service->set_input(numeric_choices, "item.values", true, false, 0);
            _service->set_inout(text, "item.data", true, false, 1);
            auto worker = sight::core::thread::get_default_worker();
            worker->post_task<void>([&]{_service->configure(config); _service->start().get();}).get();
            CHECK(
                query_widget<QComboBox>(
                    sight::module::ui::qt::ut::name(_service, "numeric"),
                    [](auto* _w)
            {
                return _w->currentText();
            }) == "20"
            );

            // Choices without the value show none, rather than a first choice that is not the value of the data
            worker->post_task<void>(
                [&]
            {
                numeric_choices->set_value("10;30");
                numeric_choices->async_emit(sight::data::signals::MODIFIED);
            }).get();
            SIGHT_TEST_FAIL_WAIT(
                query_widget<QComboBox>(
                    sight::module::ui::qt::ut::name(_service, "numeric"),
                    [](QComboBox* _w){return _w->itemText(1) == "30";})
            );
            CHECK(
                query_widget<QComboBox>(
                    sight::module::ui::qt::ut::name(_service, "numeric"),
                    [](QComboBox* _w){return _w->currentIndex();}) == -1
            );
            worker->post_task<void>([&]{CHECK(numeric->value() == 20);}).get();
            CHECK(
                query_widget<QComboBox>(
                    sight::module::ui::qt::ut::name(_service, "text"),
                    [](auto* _w)
            {
                return _w->currentText();
            }) == "Beta"
            );
            worker->post_task<void>(
                [&]
            {
                numeric->set_value(999);
                numeric->async_emit(sight::data::signals::MODIFIED);
                text->set_value("Missing");
                text->async_emit(sight::data::signals::MODIFIED);
            }).get();
            worker->post_task<void>(
                [&]
            {
                CHECK(numeric->value() == 999);
                CHECK(text->value() == "Missing");
                _service->stop().get();
            }).get();
        });
    }

    TEST_CASE_FIXTURE(sight::ui::test::gui_fixture, "multi_value_and_chained_dependencies")
    {
        test_service(
            "sight::module::ui::qt::settings",
            [](const sight::service::base::sptr& _service)
        {
            auto mode         = std::make_shared<sight::data::string>();
            mode->value()     = "gamma";
            auto selected     = std::make_shared<sight::data::boolean>();
            selected->value() = true;
            auto nested       = std::make_shared<sight::data::boolean>();
            nested->value()   = true;
            auto leaf         = std::make_shared<sight::data::integer>();
            leaf->value()     = 5;
            auto plain        = std::make_shared<sight::data::string>();
            plain->value()    = "Beta";

            _service->set_inout(mode, "item.data", true, false, 0);
            _service->set_inout(selected, "item.data", true, false, 1);
            _service->set_inout(nested, "item.data", true, false, 2);
            _service->set_inout(leaf, "item.data", true, false, 3);
            _service->set_inout(plain, "item.data", true, false, 4);

            sight::service::config_t config;
            sight::module::ui::qt::ut::add_item(config, "mode", "combobox");
            sight::module::ui::qt::ut::add_item(config, "selected", "bool", "mode", "Alpha;Beta");
            sight::module::ui::qt::ut::add_item(config, "nested", "bool", "selected");
            sight::module::ui::qt::ut::add_item(config, "leaf", "integer", "nested");
            sight::module::ui::qt::ut::add_item(config, "plain", "plain_combobox");

            auto worker = sight::core::thread::get_default_worker();
            worker->post_task<void>(
                [_service, config]
            {
                _service->set_config(config);
                _service->configure();
                _service->start().get();
            }).get();

            const auto enabled = [&_service](const std::string& _name)
                                 {
                                     return sight::ui::test::gui_fixture::query_widget<QWidget>(
                                         sight::module::ui::qt::ut::name(_service, _name + "/box"),
                                         [](QWidget* _widget){return _widget->isEnabled();});
                                 };

            CHECK_EQ(
                sight::ui::test::gui_fixture::query_widget<QComboBox>(
                    sight::module::ui::qt::ut::name(_service, "plain"),
                    [](QComboBox* _widget){return _widget->currentText().toStdString();}),
                "Beta"
            );
            CHECK_EQ(enabled("selected"), false);
            CHECK_EQ(enabled("nested"), false);
            CHECK_EQ(enabled("leaf"), false);

            const auto combo =
                sight::ui::test::gui_fixture::find_widget<QComboBox>(
                    sight::module::ui::qt::ut::name(
                        _service,
                        "mode"
                    )
                );
            REQUIRE_FALSE(combo.isNull());
            CHECK_EQ(
                sight::ui::test::gui_fixture::query_widget<QComboBox>(
                    sight::module::ui::qt::ut::name(_service, "mode"),
                    [](QComboBox* _widget){return _widget->currentData().toString().toStdString();}),
                "gamma"
            );
            worker->post_task<void>([combo]{combo->setCurrentIndex(0);}).get();
            CHECK_EQ(enabled("selected"), true);
            CHECK_EQ(enabled("nested"), true);
            CHECK_EQ(enabled("leaf"), true);

            const auto check =
                sight::ui::test::gui_fixture::find_widget<QCheckBox>(
                    sight::module::ui::qt::ut::name(
                        _service,
                        "selected"
                    )
                );
            REQUIRE_FALSE(check.isNull());
            worker->post_task<void>([check]{check->setChecked(false);}).get();
            CHECK_EQ(enabled("nested"), false);
            CHECK_EQ(enabled("leaf"), false);

            worker->post_task<void>(
                [check, combo]
            {
                check->setChecked(true);
                combo->setCurrentIndex(1);
            }).get();
            CHECK_EQ(enabled("selected"), true);
            CHECK_EQ(enabled("leaf"), true);
            worker->post_task<void>([combo]{combo->setCurrentIndex(2);}).get();
            CHECK_EQ(enabled("selected"), false);
            CHECK_EQ(enabled("leaf"), false);
        });
    }

    TEST_CASE_FIXTURE(sight::ui::test::gui_fixture, "refreshing_dependencies_writes_no_data")
    {
        test_service(
            "sight::module::ui::qt::settings",
            [](const sight::service::base::sptr& _service)
        {
            auto mode     = std::make_shared<sight::data::string>("a");
            auto choices  = std::make_shared<sight::data::string>("Alpha=a;Beta=b");
            auto selected = std::make_shared<sight::data::boolean>(true);
            auto leaf     = std::make_shared<sight::data::integer>(5);
            auto worker   = sight::core::thread::get_default_worker();
            std::atomic<int> writes {0};
            auto observer = sight::core::com::new_slot([&]{++writes;});
            observer->set_worker(worker);
            auto mode_connection     = mode->signal(sight::data::signals::MODIFIED)->connect(observer);
            auto selected_connection = selected->signal(sight::data::signals::MODIFIED)->connect(observer);

            sight::service::config_t config;
            sight::module::ui::qt::ut::add_item(config, "mode", "plain_combobox");
            config.put("item.<xmlattr>.values", "choices");
            sight::module::ui::qt::ut::add_item(config, "selected", "bool", "mode", "Gamma");
            sight::module::ui::qt::ut::add_item(config, "leaf", "integer", "selected");
            _service->set_inout(mode, "item.data", true, false, 0);
            _service->set_input(choices, "item.values", true, false, 0);
            _service->set_inout(selected, "item.data", true, false, 1);
            _service->set_inout(leaf, "item.data", true, false, 2);
            worker->post_task<void>([&]{_service->configure(config); _service->start().get();}).get();
            const auto enabled = [&_service](const std::string& _name)
                                 {
                                     return query_widget<QWidget>(
                                         sight::module::ui::qt::ut::name(_service, _name + "/box"),
                                         [](QWidget* _widget){return _widget->isEnabled();});
                                 };
            SIGHT_TEST_FAIL_WAIT(enabled("leaf") == false);

            // The same value under another label: the dependent items follow, no value is written
            worker->post_task<void>(
                [&]
            {
                choices->set_value("Gamma=a;Beta=b");
                choices->async_emit(sight::data::signals::MODIFIED);
            }).get();
            SIGHT_TEST_FAIL_WAIT(enabled("leaf") == true);

            // The value is not among the choices: none is shown, the dependent items are disabled, the value is kept
            worker->post_task<void>(
                [&]
            {
                choices->set_value("Gamma=g;Beta=b");
                choices->async_emit(sight::data::signals::MODIFIED);
            }).get();
            SIGHT_TEST_FAIL_WAIT(enabled("leaf") == false);
            CHECK(
                query_widget<QComboBox>(
                    sight::module::ui::qt::ut::name(_service, "mode"),
                    [](QComboBox* _combo){return _combo->currentIndex();}) == -1
            );
            worker->post_task<void>(
                [&]
            {
                choices->set_value("Gamma=a;Beta=b");
                choices->async_emit(sight::data::signals::MODIFIED);
            }).get();
            SIGHT_TEST_FAIL_WAIT(enabled("leaf") == true);

            // No choice left: the dependent items are disabled and the value is kept
            worker->post_task<void>(
                [&]
            {
                choices->set_value("");
                choices->async_emit(sight::data::signals::MODIFIED);
            }).get();
            SIGHT_TEST_FAIL_WAIT(enabled("leaf") == false);
            worker->post_task<void>(
                [&]
            {
                CHECK(mode->value() == "a");
                CHECK(selected->value());
                CHECK(writes == 0);
                mode_connection.disconnect();
                selected_connection.disconnect();
                _service->stop().get();
            }).get();
        });
    }

    TEST_CASE_FIXTURE(sight::ui::test::gui_fixture, "values_stay_within_bounds_read_together")
    {
        test_service(
            "sight::module::ui::qt::settings",
            [](const sight::service::base::sptr& _service)
        {
            auto gain      = std::make_shared<sight::data::integer>(30);
            auto gain_min  = std::make_shared<sight::data::real>(0.);
            auto gain_max  = std::make_shared<sight::data::real>(50.);
            auto level     = std::make_shared<sight::data::real>(0.3);
            auto level_min = std::make_shared<sight::data::real>(0.);
            auto level_max = std::make_shared<sight::data::real>(0.5);
            auto count     = std::make_shared<sight::data::ivec2>(sight::data::ivec2::array_t {30, 40});
            auto count_min = std::make_shared<sight::data::real>(0.);
            auto count_max = std::make_shared<sight::data::real>(50.);
            auto worker    = sight::core::thread::get_default_worker();
            std::atomic<int> notifications {0};
            auto observer = sight::core::com::new_slot([&]{++notifications;});
            observer->set_worker(worker);
            auto gain_connection  = gain->signal(sight::data::signals::MODIFIED)->connect(observer);
            auto level_connection = level->signal(sight::data::signals::MODIFIED)->connect(observer);
            auto count_connection = count->signal(sight::data::signals::MODIFIED)->connect(observer);

            sight::service::config_t config;
            sight::module::ui::qt::ut::add_item(config, "gain", "integer");
            config.back().second.put("<xmlattr>.widget", "slider");
            config.back().second.put("<xmlattr>.min", "gain_min");
            config.back().second.put("<xmlattr>.max", "gain_max");
            sight::module::ui::qt::ut::add_item(config, "level", "real");
            config.back().second.put("<xmlattr>.widget", "slider");
            config.back().second.put("<xmlattr>.decimals", 2);
            config.back().second.put("<xmlattr>.min", "level_min");
            config.back().second.put("<xmlattr>.max", "level_max");
            sight::module::ui::qt::ut::add_item(config, "count", "integer");
            config.back().second.put("<xmlattr>.min", "count_min");
            config.back().second.put("<xmlattr>.max", "count_max");
            _service->set_inout(gain, "item.data", true, false, 0);
            _service->set_input(gain_min, "item.min", true, false, 0);
            _service->set_input(gain_max, "item.max", true, false, 0);
            _service->set_inout(level, "item.data", true, false, 1);
            _service->set_input(level_min, "item.min", true, false, 1);
            _service->set_input(level_max, "item.max", true, false, 1);
            _service->set_inout(count, "item.data", true, false, 2);
            _service->set_input(count_min, "item.min", true, false, 2);
            _service->set_input(count_max, "item.max", true, false, 2);
            worker->post_task<void>([&]{_service->configure(config); _service->start().get();}).get();
            const auto label = [&_service](const std::string& _key)
                               {
                                   return query_widget<QLabel>(
                                       sight::module::ui::qt::ut::name(_service, _key + "/value_label"),
                                       [](QLabel* _label){return _label->text().toStdString();});
                               };
            const auto spin = [&_service](const std::string& _name)
                              {
                                  return query_widget<QSpinBox>(
                                      sight::module::ui::qt::ut::name(_service, _name),
                                      [](QSpinBox* _spin){return _spin->value();});
                              };
            SIGHT_TEST_FAIL_WAIT(label("gain") == "30");

            const auto set = [&](const auto& _data, auto _value, bool _notify = true)
                             {
                                 worker->post_task<void>(
                                     [&]
                {
                    _data->set_value(_value);
                    if(_notify)
                    {
                        _data->async_emit(sight::data::signals::MODIFIED);
                    }
                }).get();
                             };
            const auto data_is = [&](std::int64_t _gain, double _level, sight::data::ivec2::array_t _count)
                                 {
                                     return worker->post_task<bool>(
                                         [&]
                {
                    return gain->value() == _gain && level->value() == _level && count->value() == _count;
                }).get();
                                 };

            // A value set alone outside the bounds is brought back to the nearest bound, written and notified
            set(gain, std::int64_t {80});
            set(level, 0.8);
            set(count, sight::data::ivec2::array_t {80, 20});
            SIGHT_TEST_FAIL_WAIT(
                (label("gain") == "50" && label("level") == "0.50" && spin("count") == 50 && spin("count/1") == 20
                 && data_is(50, 0.5, {50, 20}) && notifications == 6)
            );

            // Bounds and value written together, then notified in any order: the widget reads the three, nothing is
            // corrected
            using written_t   = std::array<sight::data::object::sptr, 9>;
            const auto notify = [&](const written_t& _written)
                                {
                                    worker->post_task<void>(
                                        [&]
                {
                    for(const auto& data : _written)
                    {
                        data->async_emit(sight::data::signals::MODIFIED);
                    }
                }).get();
                                };
            set(gain_min, 200., false);
            set(gain_max, 300., false);
            set(gain, std::int64_t {250}, false);
            set(level_min, 2., false);
            set(level_max, 3., false);
            set(level, 2.5, false);
            set(count_min, 200., false);
            set(count_max, 300., false);
            set(count, sight::data::ivec2::array_t {250, 220}, false);
            notify({gain, gain_min, gain_max, level, level_min, level_max, count, count_min, count_max});
            SIGHT_TEST_FAIL_WAIT(
                (label("gain") == "250" && label("level") == "2.50" && spin("count") == 250 && spin("count/1") == 220
                 && data_is(250, 2.5, {250, 220}))
            );

            set(gain_min, 60., false);
            set(gain_max, 100., false);
            set(gain, std::int64_t {80}, false);
            set(level_min, 0.6, false);
            set(level_max, 1., false);
            set(level, 0.8, false);
            set(count_min, 60., false);
            set(count_max, 100., false);
            set(count, sight::data::ivec2::array_t {80, 70}, false);
            notify({gain_min, gain_max, gain, level_min, level_max, level, count_min, count_max, count});
            SIGHT_TEST_FAIL_WAIT(
                (label("gain") == "80" && label("level") == "0.80" && spin("count") == 80 && spin("count/1") == 70
                 && data_is(80, 0.8, {80, 70}))
            );

            // New bounds alone, away from the value: it is brought back within them, written and notified
            set(gain_max, 70.);
            set(level_max, 0.7);
            set(count_max, 70.);
            SIGHT_TEST_FAIL_WAIT(
                (label("gain") == "70" && label("level") == "0.70" && spin("count") == 70 && spin("count/1") == 70
                 && data_is(70, 0.7, {70, 70}))
            );
            worker->post_task<void>(
                [&]
            {
                // The values set by the test, and one correction each time a value was outside its bounds
                CHECK(notifications == 15);
                gain_connection.disconnect();
                level_connection.disconnect();
                count_connection.disconnect();
                _service->stop().get();
            }).get();
        });
    }

    TEST_CASE_FIXTURE(sight::ui::test::gui_fixture, "refuses_decimals_a_widget_cannot_show")
    {
        test_service(
            "sight::module::ui::qt::settings",
            [](const sight::service::base::sptr& _service)
        {
            const auto value = std::make_shared<sight::data::real>(0.5);
            _service->set_inout(value, "item.data", true, false, 0);
            const auto configure = [&_service](const std::string& _widget, int _decimals)
                                   {
                                       sight::service::config_t config;
                                       sight::module::ui::qt::ut::add_item(config, "length", "real");
                                       config.put("item.<xmlattr>.widget", _widget);
                                       config.put("item.<xmlattr>.decimals", _decimals);
                                       sight::core::thread::get_default_worker()->post_task<void>(
                                           [_service, config]{_service->configure(config);}).get();
                                   };

            CHECK_THROWS_WITH(configure("slider", -1), doctest::Contains("must be between 0 and 9, not -1"));
            CHECK_THROWS_WITH(configure("slider", 10), doctest::Contains("must be between 0 and 9, not 10"));
            CHECK_THROWS_WITH(configure("spin", -1), doctest::Contains("not -1"));
            CHECK_NOTHROW(configure("slider", 9));
            CHECK_NOTHROW(configure("spin", 10));
        });
    }

    TEST_CASE_FIXTURE(sight::ui::test::gui_fixture, "a_real_slider_too_fine_for_its_range_moves_by_larger_steps")
    {
        test_service(
            "sight::module::ui::qt::settings",
            [](const sight::service::base::sptr& _service)
        {
            auto value = std::make_shared<sight::data::real>(500.);
            sight::service::config_t config;
            sight::module::ui::qt::ut::add_item(config, "length", "real");
            config.put("item.<xmlattr>.widget", "slider");
            config.put("item.<xmlattr>.min", 0.);
            config.put("item.<xmlattr>.max", 1000.);
            config.put("item.<xmlattr>.decimals", 9);
            _service->set_inout(value, "item.data", true, false, 0);
            sight::core::thread::get_default_worker()->post_task<void>(
                [&]{_service->configure(config); _service->start().get();}).get();

            const auto slider = find_widget<QSlider>(sight::module::ui::qt::ut::name(_service, "length"));
            REQUIRE_FALSE(slider.isNull());
            sight::core::thread::get_default_worker()->post_task<void>(
                [slider]
            {
                // 10^9 steps per unit over 1000 units are more than an int counts: the slider keeps its whole range.
                CHECK(slider->maximum() == std::numeric_limits<int>::max());
                CHECK(slider->value() > 0);
            }).get();
        });
    }

    TEST_CASE_FIXTURE(sight::ui::test::gui_fixture, "widgets_left_by_a_stopped_or_destroyed_service_are_ignored")
    {
        // The settings live in a view of the test, so that the test holds their only reference.
        test_service(
            "sight::module::ui::view",
            [](const sight::service::base::sptr& _view)
        {
            const auto worker = sight::core::thread::get_default_worker();
            const auto value  = std::make_shared<sight::data::string>("alpha");
            std::string uid   = sight::core::tools::uuid::generate();
            std::erase(uid, '-');

            sight::service::config_t view_config;
            view_config.put("gui.layout.<xmlattr>.type", "sight::ui::layout::line");
            view_config.put("gui.layout.orientation.<xmlattr>.value", "vertical");
            view_config.put("gui.layout.view.<xmlattr>.proportion", "0");
            view_config.put("registry.view.<xmlattr>.sid", uid);

            auto settings = sight::service::add("sight::module::ui::qt::settings", uid);
            REQUIRE(settings);
            sight::service::config_t config;
            sight::module::ui::qt::ut::add_item(config, "mode", "combobox");
            settings->set_inout(value, "item.data", true, false, 0);
            worker->post_task<void>(
                [&]
            {
                _view->configure(view_config);
                _view->start().get();
                settings->configure(config);
                settings->start().get();
            }).get();

            const auto combo = find_widget<QComboBox>(sight::module::ui::qt::ut::name(settings, "mode"));
            REQUIRE_FALSE(combo.isNull());

            // Stopping deletes the widgets later, from the event loop: until then, they must no longer reach the data,
            // even once the service is destroyed. Everything runs in one task, so that the event loop never runs.
            worker->post_task<void>(
                [&]
            {
                CHECK(combo->currentData().toString() == "alpha");
                settings->stop().get();
                REQUIRE_FALSE(combo.isNull());
                combo->setCurrentIndex(2);
                CHECK(value->value() == "alpha");

                const std::weak_ptr<sight::service::base> weak_settings = settings;
                sight::service::remove(settings);
                settings.reset();
                REQUIRE(weak_settings.expired());
                REQUIRE_FALSE(combo.isNull());
                combo->setCurrentIndex(1);
                CHECK(value->value() == "alpha");
            }).get();
        });
    }

    TEST_CASE_FIXTURE(sight::ui::test::gui_fixture, "item_without_key_is_named_by_the_xml_uid_of_its_object")
    {
        test_service(
            "sight::module::ui::qt::settings",
            [](const sight::service::base::sptr& _service)
        {
            // A configuration launched with an instance number prefixes the uid of its objects
            auto mode    = std::make_shared<sight::data::string>("a");
            auto session = std::make_shared<sight::data::string>("b");
            mode->set_id("activity-0-mode");
            session->set_id("app::home-12-session");
            auto worker = sight::core::thread::get_default_worker();
            sight::service::config_t config;
            for(const auto& key : {"mode", "session"})
            {
                sight::service::config_t bar;
                bar.put("<xmlattr>.name", key);
                bar.put("<xmlattr>.data", key);
                bar.put("<xmlattr>.widget", "buttonBar");
                sight::service::config_t button;
                button.put("<xmlattr>.value", key == std::string("mode") ? "a" : "b");
                button.put("<xmlattr>.icon", "sight::module::ui::icons/hand.svg");
                bar.add_child("item", button);
                config.add_child("item", bar);
            }

            _service->set_inout(mode, "item.data", true, false, 0);
            _service->set_inout(session, "item.data", true, false, 1);
            worker->post_task<void>([&]{_service->configure(config); _service->start().get();}).get();
            CHECK(
                query_widget<QToolButton>(
                    sight::module::ui::qt::ut::name(_service, "mode/a"),
                    [](auto* _w){return _w->isChecked();}) == true
            );
            CHECK(
                query_widget<QToolButton>(
                    sight::module::ui::qt::ut::name(_service, "session/b"),
                    [](auto* _w){return _w->isChecked();}) == true
            );
            worker->post_task<void>([&]{_service->stop().get();}).get();
        });
    }
}
