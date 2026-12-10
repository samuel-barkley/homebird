/*
 * Copyright (c) 2026-present, the Ladybird developers.
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#include <AK/LexicalPath.h>
#include <LibCore/StandardPaths.h>
#include <LibCore/System.h>
#include <LibFileSystem/FileSystem.h>
#include <LibTest/TestCase.h>
#include <LibWebView/Settings.h>

static WebView::TabSettings parse(StringView json)
{
    return WebView::Settings::parse_tab_settings(MUST(JsonValue::from_string(json)));
}

TEST_CASE(tab_settings_default_to_a_collapsed_left_rail_that_hides_itself)
{
    for (auto input : { "{}"sv, "null"sv, "[]"sv }) {
        auto tab_settings = parse(input);
        EXPECT(tab_settings.chrome_auto_hide);
        EXPECT(tab_settings.vertical_tabs_enabled);
        EXPECT(!tab_settings.vertical_tabs_expanded);
        EXPECT(!tab_settings.vertical_tabs_expand_on_hover);
        EXPECT(!tab_settings.everything_in_sidebar);
        EXPECT(tab_settings.vertical_tabs_position == WebView::VerticalTabsPosition::Left);
    }
    EXPECT(!WebView::Appearance {}.show_sidebar_button);
}

TEST_CASE(chrome_auto_hide_ignores_stored_sidebar_state)
{
    auto tab_settings = parse(R"({"verticalTabsExpanded":true,"verticalTabsExpandOnHover":true,"everythingInSidebar":true})"sv);
    EXPECT(tab_settings.chrome_auto_hide);
    EXPECT(!tab_settings.vertical_tabs_expanded);
    EXPECT(!tab_settings.vertical_tabs_expand_on_hover);
    EXPECT(!tab_settings.everything_in_sidebar);
}

TEST_CASE(a_stored_layout_choice_survives_chrome_auto_hide)
{
    auto tab_settings = parse(R"({"verticalTabsEnabled":false})"sv);
    EXPECT(!tab_settings.vertical_tabs_enabled);

    tab_settings = parse(R"({"verticalTabsPosition":"right"})"sv);
    EXPECT(tab_settings.vertical_tabs_enabled);
    EXPECT(tab_settings.vertical_tabs_position == WebView::VerticalTabsPosition::Right);
}

TEST_CASE(without_chrome_auto_hide_the_sidebar_settings_apply)
{
    auto tab_settings = parse(R"({"chromeAutoHide":false,"verticalTabsExpanded":true,"verticalTabsExpandOnHover":true,"everythingInSidebar":true})"sv);
    EXPECT(!tab_settings.chrome_auto_hide);
    EXPECT(tab_settings.vertical_tabs_expanded);
    EXPECT(tab_settings.vertical_tabs_expand_on_hover);
    EXPECT(tab_settings.everything_in_sidebar);
}

TEST_CASE(chrome_auto_hide_persists_and_set_tab_settings_keeps_the_sidebar_collapsed)
{
    auto path = LexicalPath::join(Core::StandardPaths::tempfile_directory(), ByteString::formatted("test-tab-settings-{}.json", Core::System::getpid())).string();
    if (FileSystem::exists(path))
        MUST(FileSystem::remove(path, FileSystem::RecursionMode::Disallowed));
    {
        auto settings = WebView::Settings::create(path);
        EXPECT(settings.tab_settings().chrome_auto_hide);

        auto tab_settings = settings.tab_settings();
        tab_settings.vertical_tabs_expanded = true;
        tab_settings.vertical_tabs_expand_on_hover = true;
        tab_settings.everything_in_sidebar = true;
        settings.set_tab_settings(tab_settings);
        EXPECT(!settings.tab_settings().vertical_tabs_expanded);
        EXPECT(!settings.tab_settings().vertical_tabs_expand_on_hover);
        EXPECT(!settings.tab_settings().everything_in_sidebar);

        tab_settings.chrome_auto_hide = false;
        settings.set_tab_settings(tab_settings);
    }
    {
        auto settings = WebView::Settings::create(path);
        EXPECT(!settings.tab_settings().chrome_auto_hide);
        EXPECT(settings.tab_settings().everything_in_sidebar);

        auto tab_settings = settings.tab_settings();
        tab_settings.chrome_auto_hide = true;
        settings.set_tab_settings(tab_settings);
    }
    auto settings = WebView::Settings::create(path);
    EXPECT(settings.tab_settings().chrome_auto_hide);
    EXPECT(!settings.tab_settings().everything_in_sidebar);
    MUST(FileSystem::remove(path, FileSystem::RecursionMode::Disallowed));
}

TEST_CASE(chrome_fades_by_default_and_the_setting_persists)
{
    EXPECT(WebView::Appearance {}.fade_chrome);

    for (auto input : { "{}"sv, "null"sv, "[]"sv, R"({"fadeChrome":"no"})"sv, R"({"fadeChrome":1})"sv })
        EXPECT(WebView::Settings::parse_appearance(MUST(JsonValue::from_string(input))).fade_chrome);

    EXPECT(!WebView::Settings::parse_appearance(MUST(JsonValue::from_string(R"({"fadeChrome":false})"sv))).fade_chrome);
    EXPECT(WebView::Settings::parse_appearance(MUST(JsonValue::from_string(R"({"fadeChrome":true})"sv))).fade_chrome);
}
