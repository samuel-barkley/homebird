# Plan: "Out of the Way" chrome for Homebird

Status: **draft**. Every question is answered (see [section 8](#8-decisions-and-open-questions)).

## 1. Goal

By default, the window shows almost only the page.

- **Layout:** tabs in a rail on the left, the address bar in a toolbar across the top. Upstream calls this
  "Tab Layout → Down the Left Side" with the sidebar collapsed.
- **Slim rail:** the rail is only as wide as a favicon. A tab's title shows only when that tab is hovered or
  focused, and it pops out of the rail over the page. The sidebar never expands.
- **No sidebar toggle:** the show/hide sidebar button, its menu item and its shortcut go away.
- **Hidden by default:** the rail and the toolbar are hidden. While the user holds **Option** (macOS) or **Alt**
  (Linux and Windows), the toolbar slides and fades in from the top and the rail from the left. When the key is
  released, they slide and fade out again.

## 2. What already exists (code map)

All browser chrome is in the Qt UI (`UI/Qt`). There is no separate AppKit UI, so macOS and Linux use the same
code.

| Concern | Where | Notes |
|---|---|---|
| Tab layout enum | `UI/Qt/TabBar.h:78` `TabLayout { Horizontal, VerticalCollapsed, VerticalExpanded }` | `VerticalCollapsed` is the look we want. |
| Tab settings and defaults | `Libraries/LibWebView/Settings.h:110` `TabSettings` | `vertical_tabs_enabled=false`, `vertical_tabs_expanded=true`, `everything_in_sidebar=false`, `vertical_tabs_expand_on_hover=false` |
| Show sidebar button setting | `Libraries/LibWebView/Settings.h:71` `Appearance::show_sidebar_button` | Read into `TabWidget::m_show_sidebar_button` (`TabBar.cpp:3318`) |
| Settings UI | `Base/res/ladybird/about-pages/settings/{tabs,appearance}.js` | Shows tab layout, expand on hover and the sidebar button |
| Welcome page forcing the sidebar open | `Libraries/LibWebView/WebUI/SettingsUI.cpp:487` | Sets `vertical_tabs_expanded = true` |
| Applying settings to a window | `UI/Qt/BrowserWindow.cpp:738` `update_tabs_display()`, `:759` `toggle_sidebar()` | |
| Toggle sidebar action and shortcut | `UI/Qt/ApplicationActions.cpp:347` (Ctrl+Alt+S on macOS, Ctrl+Shift+S elsewhere), also reserved in `WebContentView.cpp:776` | |
| Rail width | `UI/Qt/ChromeLayout.h:49` `collapsed_sidebar_width = 52`. Margins and insets are `TabBar.cpp:128-160`, for example `VERTICAL_TABS_COLLAPSED_SIDE_MARGIN = 6` and `COLLAPSED_VERTICAL_TAB_CARD_INSET = 2` | |
| Building the rail and toolbar layout | `TabWidget::rebuild_layout_for_vertical_tabs()` `TabBar.cpp:5172`, `rebuild_page_column()` `:5342`, `place_toolbar_over_page_column()` `:5394` | The toolbar sits over a placeholder at the top of the page column. When collapsed, it spans the whole window. |
| Rail placed as an overlay | `update_vertical_tabs_overlay_geometry()` `:5728`, `vertical_tabs_chrome_rect()` `:5547` | The rail is already positioned with `setGeometry`, not by the layout. |
| Hover-expand overlay over the page | `set_vertical_tabs_hover_expanded()` `:5744`, `update_vertical_tabs_content_overlay()` `:5773`, `WebContentView::set_vertical_tab_overlay_insets()` `WebContentView.cpp:2126` | The Vulkan/Wayland page surface clears ("punches") strips that chrome covers. Shows how chrome can overlay the page without reflowing it. |
| Bookmarks bar shown over the page | `m_bookmarks_bar_overlay_height`, `WebContentViewLinux.cpp:996` | Same approach for the top edge. |
| Slide-in reveal on pointer approach | `UI/Qt/WindowControlsReveal.{h,cpp}` | **Main template.** It is a native child widget (`WA_NativeWindow`) so it stacks above the page surface, animated with `QVariantAnimation` and `Motion::*`, and respects reduced motion. |
| "Page steps aside" so Qt paints it | `WebContentView::is_page_covered_by_overlay()` `WebContentView.cpp:2015`, `FieldPanel` comment `WindowToolbar.cpp:740` | Needed for any translucent fade over the page (see section 5). |
| Tab title painting and tooltip | `TabBar::paintEvent` `:1184` (titles at about `:1515`), `TabBar::tooltip_at()` `:1162`, hover state `m_hovered_tab_index` | |
| Alt key handling, "tap Alt to show the menu bar" | `BrowserWindow::handle_menu_bar_event()` `BrowserWindow.cpp:1748`, called from `BrowserWindow::eventFilter` `:2180` | Conflicts with holding Alt on Linux and Windows (see section 4.5). |
| Chrome hidden in page fullscreen | `BrowserWindow::enter_fullscreen()` `:2099` uses `TabWidget::set_tab_bar_visible(false)` | |
| Motion tokens | `UI/Qt/Motion.h` (`FAST`=100, `BASE`=160, `SLOW`=220, `EXIT`=80, enter, exit and move easings) | |
| Design rules | `Documentation/UI/QuietDesign.md` | This mode breaks "nothing animates on hover" (the title pop-out). Record that as a deliberate Homebird change. |

**Main technical constraint:** on most platforms the page is shown by a native surface (Vulkan window or Wayland
subsurface on Linux, a layer on macOS, DirectComposition on Windows). A normal Qt widget over the page is either
hidden under that surface or forces the page to "step aside" so that Qt paints it. Every new overlay (the revealed
toolbar, the rail and the title pop-out) must be one of these:

1. a native child widget, like `WindowControlsReveal` (cheap, but opaque and square-cornered),
2. a region that the page surface punches out, like `set_vertical_tab_overlay_insets`, or
3. an overlay that makes the page step aside while it is visible (works everywhere, but costs performance).

## 3. Strategy

- **Stay mergeable with upstream Ladybird.** `TabBar.cpp` is about 6k lines and changes often. Put new behaviour
  in **new files** (`ChromeReveal.{h,cpp}`, `TabTitlePopout.{h,cpp}`) and keep the hooks in existing files small.
- **Hide new behaviour behind one setting** (`TabSettings::chrome_auto_hide`, default `true`) instead of deleting
  upstream code paths. The old layouts stay available for debugging and comparison, and merges stay small.
- **Ship in phases** that each leave a working browser. Phases 1–3 are low risk. Phase 4 is the hard one.

## 4. Phases

### Phase 0: Baseline (½ day)

- Build and run on each target platform (`Documentation/BuildInstructionsLadybird.md`, `./Meta/ladybird.py run`).
- Manually switch to Tab Layout → Down the Left Side with the sidebar collapsed, and screenshot it as the reference
  for "looks like the collapsed sidebar".
- Note which page presentation path each platform uses (Vulkan window, Wayland page surface, CPU), because
  overlays behave differently on each.

**Status: done on Linux only.** macOS and Windows are not baselined yet.

**Results (Linux, Fedora, KDE Wayland session):**

- **Build:** `./Meta/ladybird.py build ladybird` works (first build about 3,500 steps, vcpkg included). A plain
  `build` also compiles the test binaries and fails at the Rust unit-test link, `Tests/rust-tests.stamp`
  (`requestserver_service` against `libssl.so`, missing `OPENSSL_3.0.x` symbols). The browser is not affected, so
  always build the `ladybird` target. Later builds are incremental.
- **Packages needed on Fedora** beyond what was installed: `autoconf-archive ccache glslang nasm ncurses-devel
  patchelf perl-FindBin perl-IPC-Cmd perl-Time-Piece pipewire-devel qt6-qtpositioning-devel qt6-qtwayland-devel
  xcb-util-wm-devel zlib-ng-compat-static`.
- **Reference look (collapsed sidebar):** the rail is `collapsed_sidebar_width = 52` px wide and holds a tab card per
  tab (favicon only) and the new tab button. The toolbar spans the whole window above it with the Ladybird menu,
  all-tabs, sidebar toggle, back, forward, reload, address bar and window buttons. Screenshots were taken on a
  1200×872 window and are kept outside the repo (`~/Documents/Projects/homebird-phase0/`, not committed). Retake them
  if the baseline is needed again.
- **Getting there:** a fresh profile opens the welcome page. Choosing "Tabs on the side" there opens the sidebar
  **expanded** (the `SettingsUI.cpp:487` forcing that phase 1 step 2 removes). The toggle button then collapses it.
- **Presentation path:** `WebContentView::create_vulkan_window()` (`WebContentViewLinux.cpp:1080`) makes a Vulkan
  window with an alpha channel, and on Wayland a swap interval of 0. radv (Mesa Vulkan on AMD) loaded on this
  machine. Not yet confirmed: whether the page really presented through Vulkan or through the fallback in either
  the Wayland or the X11 (xcb) session. Check this before the phase 4 spike.

### Phase 1: Defaults and removing the sidebar toggle (small, low risk)

1. `Settings.h`: change the defaults to `vertical_tabs_enabled = true`, `vertical_tabs_expanded = false`,
   `vertical_tabs_expand_on_hover = false`, `everything_in_sidebar = false`, `position = Left`, and
   `Appearance::show_sidebar_button = false`.
2. `SettingsUI.cpp:487`: stop the welcome page from forcing the sidebar open.
3. Hard-disable expanding the sidebar in this mode. `TabWidget::set_vertical_tabs_expanded(true)` is ignored while
   `chrome_auto_hide` is on, and `can_expand_vertical_tabs_on_hover()` returns false. Remove or hide in the settings
   pages: the expand-on-hover checkbox, the sidebar button option, and the "everything in sidebar" layout.
4. Repurpose `m_toggle_sidebar_action` (decided, D4) as **"Keep Toolbar and Tabs Shown"**. It keeps its shortcut
   (Ctrl+Shift+S, or Ctrl+Option+S on macOS) and its entry in `is_browser_reserved_shortcut()`, but toggles a
   per-window pin on the chrome instead of expanding the sidebar. Until phase 4 exists, it can just be hidden.
5. Existing profiles: a stored `verticalTabsExpanded=true` would override the new defaults. Add a one-time migration
   in `Settings.cpp` load, or ignore the key while `chrome_auto_hide` is on.

**Done when:** a fresh profile opens with the left rail collapsed and the toolbar on top, no toggle button is
visible, and nothing (menu, shortcut, hover, settings) opens the sidebar.

**Status: implemented and checked on Linux (not committed).** What was built, where it differs from the steps above:

- **New setting:** `TabSettings::chrome_auto_hide` (`"chromeAutoHide"`, default `true`). It has no settings-page
  control. It is a development switch, edited in `Settings.json`, and takes effect on restart.
- **Stored values are ignored, not migrated (step 5):** `apply_chrome_auto_hide()` in `Settings.cpp` forces
  `vertical_tabs_expanded`, `vertical_tabs_expand_on_hover` and `everything_in_sidebar` to false on load and in
  `set_tab_settings()`. A stored layout choice (`verticalTabsEnabled`, `verticalTabsPosition`) is kept, so a profile
  that chose tabs on top stays on top. Those three stored values are overwritten with false on the next save, so
  they do not come back if `chromeAutoHide` is later turned off.
- **Sidebar button (step 3):** `Appearance::show_sidebar_button` is kept as stored, and `TabWidget` ignores it while
  `chrome_auto_hide` is on (`sidebar_button_is_wanted()` in `TabBar.cpp`).
- **Toggle action (step 4):** hidden in `Application::update_vertical_tabs_action()`, and `BrowserWindow::
  toggle_sidebar()` returns early, so the shortcut and the toggle button do nothing. Its shortcut and its entry in
  `is_browser_reserved_shortcut()` are untouched.
- **UI:** the settings page hides expand-on-hover, the sidebar button and "Everything in the sidebar", the welcome
  page hides "Everything in the sidebar", and the window context menu hides "In the Sidebar".
- **Test:** `Tests/LibWebView/TestTabSettings.cpp` (5 cases) covers the defaults, ignored stored values, a kept
  layout choice, the switch off, and persistence. It passes (`ctest -R LibWebView`).
- **Checked by hand** on the virtual display with a profile that had `verticalTabsExpanded`, expand-on-hover and the
  sidebar button all stored as on: the rail opens collapsed with no toggle button, Ctrl+Shift+S and hovering do
  nothing, and picking layouts on the welcome page leaves the sidebar collapsed.
- **Lint:** `Meta/lint-ci.sh <changed files>` passes, including clang-format 22 and prettier 3. One entry still
  prints FAIL while the work is uncommitted, because that step ends in `git diff --exit-code`. It goes away once the
  changes are committed.
- **Not checked:** macOS, and a truly fresh profile on the real Wayland session.
- **Still visible by design:** the toolbar's all-tabs button, and the toolbar itself, until phase 4.

### Phase 2: Slim, favicon-wide rail

1. Add `slim_rail_width` to `BrowserChromeLayoutPolicy` (`ChromeLayout.h`). The target is the favicon (16) plus the
   selected-tab card padding, about **32–36 px**, compared with 52 now. Tune it against the phase 0 screenshot.
2. In `TabBar.cpp`, scale `VERTICAL_TABS_COLLAPSED_SIDE_MARGIN` and `COLLAPSED_VERTICAL_TAB_CARD_INSET` (or replace
   them with policy values) so that the selected tab's card, the loading ring, the audio and capture badges
   (`TabBarButton::Placement::RailBadge`, `TabCaptureIndicator`), pinned tabs and the new tab button still fit.
3. Check the rail's top edge (`m_collapsed_sidebar_top_edge`), the divider in `paint_vertical_tabs_column()`, and
   that the Ladybird and all-tabs buttons stay in the toolbar (they already do beside the collapsed rail).

**Done when:** the rail is favicon-wide, every per-tab indicator is still readable, and a drag-reordered tab still
lands where it is dropped.

**Status: implemented, only partly checked (not committed).**

- **Width:** `slim_rail_width = 34` in `BrowserChromeLayoutPolicy`. In `TabBar.cpp` the collapsed rail's width, side
  margin (3), card inset (2) and badge size (16, outset 1,1) switch to slim values at run time while
  `chrome_auto_hide` is on (`collapsed_vertical_tabs_width()` and its neighbours). With it off, the upstream
  52 px values apply. The selected tab's card is 24 px wide around the 16 px favicon.
- **Badges:** the old 18 px badges hung 2 px off the favicon's corners, which a 34 px rail would clip. The slim ones
  are 16 px and sit 1 px off the corners.
- **Checked (Linux, X11 virtual display, by looking at screenshots):** the rail is 34 px. With a pinned tile, a
  separator, two normal tabs and the new tab button, the selected card is evenly padded and nothing is clipped. The
  hover close badge sits on the favicon's top-left corner, fully visible. The lint passes.
- **Not checked yet:** a loading tab's ring, dragging a tab to reorder (an earlier note here said both were fine, but
  that rested on image descriptions that did not come back, so it is withdrawn), the audio, microphone and camera
  badges (the virtual display has no sound or camera), a tab dragged into or out of the pinned area, a window shorter
  than the tabs (scrolling), and macOS.

### Phase 3: Tab title pop-out on hover or focus

New `TabTitlePopout` (`UI/Qt/TabTitlePopout.{h,cpp}`), owned by `TabWidget`.

- It is a native child widget (same approach as `WindowControlsReveal`) placed to the right of the hovered or focused
  tab's favicon, the height of the tab row, so that it reads as the tab growing sideways over the page. It shows the
  **title only** (decided, D6), with the same font and fade-out for long titles as `TabBar::paintEvent`. It isn't
  interactive, so a click on it falls through to the tab.
- **Triggers:**
  - **Hover:** `TabBar::set_hovered_tab_index()` drives it. Show after a short delay (about 0, or `Motion::FAST`).
    Hide at once when the pointer leaves, with the same small grace period as `WindowControlsReveal`'s
    `CONCEAL_MARGIN`.
  - **Keyboard focus (decided, D7):** tabs become keyboard-focusable in the rail. See "Keyboard navigation in the
    rail" below. The focused tab shows its pop-out for as long as it has focus.
  - **Keyboard tab switch:** after Ctrl+Tab, Ctrl+1…9 or Ctrl+PageDown while the rail is revealed, the new active
    tab's title shows briefly (about 1.5 s). While the rail is hidden, nothing shows, because a lone floating title
    with no rail would look odd.
- Replace `TabBar::tooltip_at()` for the collapsed layout, so that the tooltip and the pop-out don't both show.
- Corners: a native child can't be rounded over the page on Linux (see the comment in
  `WindowControlsReveal::paintEvent`). On macOS, use `round_appkit_view_corners`. On Linux, either accept square
  corners or use a punched region (option 2 above).

#### Keyboard navigation in the rail

Tabs have `Qt::NoFocus` today (`TabBar.cpp:778`), so this is new.

- **Getting into the rail:** F6 already cycles focus between the page and the chrome
  (`is_browser_reserved_shortcut`). Add the rail to that cycle (page → address field → rail → page). With
  `chrome_auto_hide`, focusing the rail reveals the chrome and holds it (phase 4.4).
- **In the rail:** the TabBar gets `Qt::StrongFocus` and a "focused index" that is separate from the selected tab.
  - Up and Down move the focus (Home and End go to the first and last tab), and the pop-out follows it.
  - Enter or Space selects the focused tab.
  - Escape returns focus to the page.
  - Ctrl/Cmd+W closes the focused tab (optional).
- Paint the focus ring with the accent color, following `QuietDesign.md` ("Accent means you are here").
- Accessibility: expose the focused tab through `AccessibilityInterface` so that screen readers announce it.
- Keep this behind `chrome_auto_hide`, or upstream-friendly enough to be harmless in the other layouts.

**Done when:** hovering any favicon shows its title next to it without the page reflowing or flickering, and F6 moves
focus into the rail, where the arrow keys move between tabs and the focused tab shows its title.

**Status: implemented and checked on the Linux X11 virtual display, uncommitted.**

- **New:** `UI/Qt/TabTitlePopout.{h,cpp}`, a native child of `TabWidget` (as `WindowControlsReveal` is). It starts at
  the tab card's right edge, is as tall as the card, and shows the title only, in the chrome title font. The fill is
  the selected card's, or the hover fill laid over the rail's color (a native surface is opaque). It has square
  corners and a 1 px outline. A title too long for it (320 px at most) fades out at its end. It is transparent to the
  mouse.
- **Hooks (all behind `chrome_auto_hide`):** `TabBar::set_hovered_tab_index()` and the keyboard focus call
  `TabWidget::update_tab_title_popout()`. `TabBar::tooltip_at()` returns nothing in the slim rail, so there is no
  tooltip as well. The pop-out goes 60 ms after the pointer leaves, so crossing from one tab to the next doesn't flash.
  It is not shown while a tab is being dragged.
- **Keyboard:** the `TabBar` takes focus by Tab key or F6 (not by a click). F6 now goes page, address field, rail,
  page (`BrowserWindow::move_focus_between_chrome_and_page()`). In the rail, Up, Down, Home and End move a focus ring
  and the title follows it, Enter or Space selects the focused tab (which gives focus to its page), and Escape gives
  focus back to the page (`TabWidget::on_focus_page_requested`). Moving the focus does not select a tab.
- **Page redraw:** when the pop-out leaves a part of the page, `WebContentView::present_current_frame_again()` (a new
  public one-liner around `schedule_repaint()`) presents the page's last frame again so no picture of the title stays
  behind. It does not re-render the page.
- **Checked** by pointer and key input on the virtual display, reading the X server's window state and pixels, and
  looking at screenshots: hover on the pinned tile and on normal tabs shows the right title beside the right tab, in
  an unbroken run of 8 pointer moves among tabs and the page. F6 twice puts the ring and title on the selected tab,
  Up and Home move them, Enter selects the pinned tab, and Escape hides the title and returns focus to the page.
  The pop-out window is unmapped afterward, and the page's pixels are clear. The lint passes.
- **Known:** on this display the title's picture can stay up to about 0.5 s after the pointer leaves, until the page
  presents its next frame. Once, in an earlier run, two stale titles stayed for seconds. I could not repeat it in 16
  more tries. The `computer_use` screenshot tool also returned stale images several times, so check state with
  `xwininfo -id` (Map State) and `import -window`.
- **Not done yet (in the spec above):** the title shown for about 1.5 s after Ctrl+Tab or Ctrl+1…9 (it needs the
  chrome revealed, so it waits for phase 4), the accent-colored focus ring (it uses the theme's focus ring now), the
  `AccessibilityInterface` entry for the focused tab, the optional Ctrl+W on the focused tab, rounded corners on
  macOS, and keeping the rail's focus ring and title in step when a tab closes under the focus.
- **Not checked yet:** the Wayland session (the pop-out is a native child there too, but the page is a Vulkan
  subsurface, so a stale picture could look different), macOS, long titles that fade, a rail scrolled with many
  tabs, and the focus ring's contrast (it is faint on the dark rail).

### Phase 4: Auto-hiding chrome revealed by holding Option or Alt (the main work)

**Build order.** Each slice leaves a working browser and is committed on its own.

- **4a. Slide only (implemented, checked on Linux X11):** 4.1 layout, the `ChromeReveal` controller
  without a fade, and Option/Alt hold detection with its delay, release, and the safety resets. The rail and toolbar
  are the overlays, shown through the page surface's inset strips. See "Status of 4a" below.
- **4b. Holds and conflicts (implemented, checked on Linux X11):** the holds of 4.4 (address field, menus and
  popovers, drag, pointer over the chrome, the pin), popovers from the chrome revealing it, page fullscreen, the
  reveal delay as a config variable. See "Status of 4b" below.
- **4c. Fade (implemented with approach A, checked on Linux X11):** the `fade_chrome` setting, its settings-page
  checkbox, and the fade. See "Status of 4c" below.
- **4d. macOS (written, not yet built or run):** traffic lights, native alpha, and the Option key. See "Status of 4d" below.
- **4e. Title after Ctrl+Tab and the loose ends from phase 3.**

**Status of 4a.**

- **Built:** `UI/Qt/ChromeReveal.{h,cpp}` (new) holds the state (`Hidden`, `Revealing`, `Shown`, `Concealing`), the
  progress from 0 to 1, and the holds (`ChromeHold::Key`, `ChromeHold::Focus`). Reveal takes `Motion::SLOW` and
  conceal `Motion::BASE`, scaled by how far there is left to go, and with reduced motion they jump. `TabWidget`
  places everything by its progress in `place_auto_hiding_chrome()`: the toolbar's `y`, the rail's `x` (below the
  toolbar's bottom edge), and the page's insets. `chrome_auto_hides()` is the one test for the mode.
- **Layout:** `vertical_tabs_layout_width()` returns 0, and the toolbar is no longer added to the main layout, so the
  page fills the window. The page's top inset is new: `WebContentView::set_chrome_overlay_top()`, taken with the
  bookmarks bar's (`top_overlay_height()` is the larger). The rail's left inset adds the shown part of the rail to the
  hover-expand one.
- **Only where it can work:** `chrome_auto_hides()` is true only with the Vulkan page window
  (`LADYBIRD_QT_USE_VULKAN_WINDOW`), which can leave strips to Qt, and since 4d with the macOS page layer
  (`LADYBIRD_QT_USE_IOSURFACE_LAYER`). Windows keeps its always-shown chrome. With tabs on top (`verticalTabsEnabled` false), the chrome is also always shown. **Assumption to confirm:**
  auto-hide is only for the left rail.
- **Input:** `BrowserWindow::handle_chrome_reveal_event()`. Option/Alt down alone for 130 ms (a constant,
  `KEY_HOLD_DELAY_MS`; the config variable is in 4b) reveals, release conceals, another key or a mouse press before
  the delay cancels it, and the window deactivating or hiding resets it. Tapping Alt no longer shows the temporary
  menu bar while this mode is on.
- **Focus hold:** the chrome stays while the address field or the rail has the keyboard focus. The address field is not
  in the toolbar (it lies over the page in its own panel), so it is tested by type.
- **Checked** on a virtual X display (Xvfb with xfwm4, not the Wayland session), by reading pixels of the window
  against the page's own color, and by a page that counts `resize` events:
  - at start nothing is shown, and the page reaches the top-left corner;
  - Alt held 600 ms shows both, release hides both; a 60 ms tap, and Alt+E 40 ms apart, show nothing; Alt held and
    then E pressed stays shown until release;
  - Ctrl+L shows and holds while typing, Escape (twice: the first closes the suggestions) and a click on the page
    hide it; Enter on a URL hides it; Ctrl+T shows it and Enter hides it;
  - F6 goes page, address field, rail, page, and the chrome stays while either has focus;
  - the page logged 0 `resize` events throughout;
  - with `chromeAutoHide` off, the old always-shown layout and open sidebar are unchanged (the page is 948 px wide).
- **Measured:** the toolbar is 41 px high and the rail 34 px wide with a 1 px edge line, and the rail starts at the
  toolbar's bottom edge.
- **Not checked yet:** the Wayland session (the mask works there only with alpha blending), moving the pointer onto
  the chrome and clicking a tab while the key is down (an X window manager takes Alt+click to move the window),
  the look while it slides (only the end states were read), several windows, private windows, and page fullscreen.
- **Known gaps (4b onward):** the toolbar and the rail have no edge line against the page where they meet it (the
  separators are off in this mode), and (done in 4b) the pointer, menus, popovers, permission prompts and drags
  holding it. The window controls and the drag area go with the toolbar.

**Status of 4b.**

- **Holds** (`ChromeHold` in `ChromeReveal.h`): `Key`, `Focus`, and now `Pointer`, `Popup`, `Drag`, `Pin`. The chrome is
  shown while any of them holds.
  - **Pointer (D2):** when the last other hold goes while the pointer is over the toolbar or the tabs (with 16 px of
    room), the chrome stays until the pointer has been away for 300 ms. It never reveals the chrome by itself:
    hovering where the hidden rail is does nothing. The cursor's live position (`QCursor::pos()`) must agree with
    the last mouse move, and is checked every 100 ms while the pointer is what holds the chrome, so a missed move
    (during a drag or a menu) cannot leave it stuck.
  - **Popup:** any menu or popover that belongs to the window. A menu opened while the chrome is hidden, such as
    the page's context menu, does not reveal it. A popover that hangs from the toolbar or the tabs does: `move_popover_below()`
    and `move_popover_above()` show the chrome at once (no slide) before placing it, so that it is placed by where
    the toolbar is. This covers permission prompts that no one asked for.
  - **Drag:** set and cleared where `s_active_tab_drag_source` is, for all three ways of dragging a tab.
  - **Pin (D4):** the old sidebar shortcut (Ctrl+Shift+S, Ctrl+Option+S on macOS) is "Keep Toolbar and Tabs
    Shown", a checkable per-window item in the View menu. While pinned, Alt does nothing and the page still does not
    resize (the chrome covers its edges).
- **Page fullscreen:** resets every hold, the pin included. Leaving it restores the pin.
- **Reveal delay:** `ui.chrome.reveal_delay_ms` (`ConfigVariableID::ChromeRevealDelay`), 130 by default, 0 shows
  at once. It is read at each press, so it applies to the next one. It is listed with the other config variables
  on the settings page.
- **A bug that this found, in 4a:** the reveal animation could end up recorded as hidden while the chrome was fully
  shown, so that nothing hid it again. Placing the chrome as it moves can move the keyboard focus out of it, which
  changed the holds and turned the animation around from inside its own last update. `ChromeReveal` now defers
  that change to right after, and sets its state by where the chrome is when an animation ends.
- **Checked** on a virtual X display (Xvfb with xfwm4, not the Wayland session), by reading pixels of the window:
  - the key released over the rail or the toolbar keeps the chrome, and it hides about a second after the pointer
    goes to the page; released over the page it hides; hovering the hidden rail edge does nothing; Alt+E shows
    nothing;
  - Ctrl+L, then Escape twice; Ctrl+D shows the bookmark popover with the chrome, which holds while the pointer is
    away and hides when the popover closes; an unprompted notification request (from a page on a new origin) shows the
    chrome with the prompt under the address field, and answering hides it; the page's context menu does not
    reveal it;
  - the pin shows the chrome, Alt does nothing, a click on the page keeps it, unpinning with the pointer on the
    page hides it; with the page full screen nothing is shown, and leaving it brings the pinned chrome back;
  - a tab dragged in the rail, pinned or not, and then the pointer to the page: hides;
  - two Ctrl+T, Escape and a click on the page, three times (the case that found the animation bug); 8 quick
    Alt presses and 6 quick Ctrl+L/Escape pairs end hidden;
  - reveal delay 1000 ms: nothing at 600 ms, shown at 1.5 s; 0 ms: shown at 120 ms and Alt+E still shows nothing.
    (This was set by editing `Settings.json` and restarting; a change while running was not checked.)
  - `TestLibWebView` passes.
- **Not checked yet:** the Wayland session, macOS and Windows; the look of the slide; the settings page entry for
  the delay (only that the setting is read); menus from the toolbar buttons other than the bookmark popover (the
  Ladybird menu, downloads, site settings, the tab context menu) — they use the same popup path but were not each
  opened; find in page (it lies over the page and is not held); several windows and private windows; a drag of a
  tab out into a window of its own; keyboard-only use of a menu opened from the revealed chrome.
- **Known gaps (4d onward):** no edge line between the chrome and the page where they meet; the Alt menu bar of
  4.5 is still turned off in this mode and nothing else reaches the app menu except the Ladybird button.

**Status of 4c.**

- **Setting:** `Appearance::fade_chrome` (`"fadeChrome"`, default true), shown on the settings page under Appearance as
  "Fade toolbar and tabs in and out", only where there are vertical tabs. The name in the plan was `fade_chrome` too.
- **Approach A, in `TabWidget::update_chrome_fade()`:** while the chrome is moving (`Revealing` or `Concealing`, progress
  strictly between 0 and 1), the toolbar, the tabs and the address field's panel get a `QGraphicsOpacityEffect` set to
  the progress, and are added as floating surfaces of the current tab's view (`add_floating_surface()`), so that Qt
  paints the page under them, as under a hover card. When the motion ends, the effects are removed and so are the
  floating surfaces, which gives the page back to its native presentation. The setting is read when a motion starts, so
  a change applies to the next one. Reduced motion jumps, so there is no motion to fade.
- **Approach B (native alpha) is not used on Linux:** the chrome here is Qt widgets and not native views, so there is
  nothing to give alpha to. macOS uses it (4d).
- **Checked** on a virtual X display (Xvfb with xfwm4, not the Wayland session), from a 60 frames per second recording of
  the window (`ffmpeg -f x11grab`), over a light page:
  - fade on: the toolbar and the tabs go from the page's color to their own over 11 to 12 frames (about 190 ms) when
    revealed and 8 to 9 frames (about 140 ms) when concealed, in steps that only go one way; the page outside the
    chrome did not change in any of the 192 frames (no flash, no black frame);
  - fade off (`fadeChrome` false in the settings file): the toolbar's pixel goes from the page's color to its own in
    one frame, with nothing between, so it only slides;
  - the switch on the settings page, clicked while the browser ran, changed the file and the next Alt hold faded, without
    a restart;
  - 10 quick Alt presses of uneven length, and 5 quick Ctrl+L/Escape pairs, end hidden; the chrome is fully opaque once
    shown, with the pointer holding it, and with a popover open;
  - `TestLibWebView` passes, with a test for the default, a missing or wrong value, and a stored false.
- **Not checked yet:**
  - **Wayland.** The page there is presented by a subsurface. Whether the switch to Qt painting and back at the start
    and end of a motion shows a frame of the wrong picture is unseen. In this X11 run, I could not tell which of the
    page's two presentations (the native Vulkan window or Qt) was in use, because Vulkan reports no DRI3 here. So the
    switch itself was not exercised, and the clean frames above do not show it is clean.
  - Reduced motion, a page that is a video or animation while the chrome fades, a high-DPI screen, and the CPU cost of
    the frames where Qt paints the page.
  - The fade while the address field's panel is expanded with suggestions (it casts a shadow in a native view of its
    own, which does not fade).

**Status of 4d (macOS).** Written on a Mac, **not built and not run**: `brew` does not work on this macOS, there is no Qt
or vcpkg tree here, and the disk has about 37 GB free. Nothing below has been seen on screen, so read it as the plan
for the first run, and expect to fix things.

- **Why macOS showed none of the chrome work before:** `TabWidget::chrome_auto_hides()` was true only with
  `LADYBIRD_QT_USE_VULKAN_WINDOW`, which `WebContentView.h` defines for Linux only. On macOS it was always false, so
  the toolbar and the rail were always shown, there was no reveal, and the address field never became a card
  (`set_address_card_mode(chrome_auto_hides())`). The slim rail, the title beside the favicon and the missing sidebar
  button (phases 1 to 3) did not depend on it and were already in the macOS release.
- **The test is now true for the macOS page layer too** (`LADYBIRD_QT_USE_IOSURFACE_LAYER`). Everything else that
  keys off it (the reveal, the holds, the card, the capture badge, the pin) follows.
- **Stacking over the page needs no punched strips.** The page is a `CALayer` of its own view. The rail, the title
  pop-out, the capture badge and the address panel were already native children, which stack above it, as the
  hover-expanded sidebar does. The toolbar was the one that was not, so `WindowToolbar` is now a native child too on
  macOS (while `chromeAutoHide` is on, as it is by default). `set_vertical_tab_overlay_insets()` and
  `set_chrome_overlay_top()` stay empty there.
- **Fade is approach B.** The Qt effect and the floating surfaces are not used on macOS. The toolbar, the rail and the
  address panel (and its shadow) fade by `set_appkit_view_opacity()` and `set_floating_window_opacity()`, and are put
  back to 1 when the motion ends. The setting `fadeChrome` and reduced motion work as on Linux.
- **Traffic lights (D3).** New `set_appkit_window_controls_opacity()` in `MacWindow.{h,mm}` sets the alpha of the
  window's close, minimize and zoom buttons, and hides them at 0, as a see-through view still takes clicks.
  `TabWidget::update_native_window_controls_visibility()` follows the chrome's progress, and `BrowserWindow::event()`
  calls it as the window is shown, gets its surface, changes title or changes state (AppKit can put the buttons back,
  most likely for full screen). Without the fade setting, they appear as soon as the chrome starts to move, as they
  cannot slide with it.
- **Option.** Nothing new was written. Qt maps Option to `Qt::Key_Alt` with `Qt::AltModifier`, and its Cocoa plugin
  sends modifier changes as key events, which `BrowserWindow::handle_chrome_reveal_event()` already reads. **This is
  the first thing to check.** If the chrome doesn't show on Option, add an `NSEvent` local monitor for
  `NSEventMaskFlagsChanged` in `MacWindow.mm`, as the plan said.
- **To check on a Mac:**
  1. Holding Option (about 130 ms) shows the toolbar and the rail, and releasing hides them. Option+E types é and shows
     nothing.
  2. The traffic lights come and go with the toolbar, and are back after the green button's full screen and out of it.
  3. Cmd+L, Cmd+T and F6 open the address card with the chrome staying hidden. Escape and a click outside close it.
  4. The fade is smooth, and the page is not repainted by Qt (no flicker in a video while it moves).
  5. Popovers from the revealed chrome (Ladybird menu, downloads, site settings, tab menu) keep it shown.
  6. A page that uses the camera or the location shows the badge while the chrome is hidden.
  7. Dragging a tab out, and several windows (and a private one).
  8. The title pop-out and the capture badge are square, as on Linux. Rounding them is left to 4e.
- **Known risks.** `place_auto_hiding_chrome()` raises the toolbar on every frame. As far as I remember Qt, `QWidget::raise()`
  returns early for the topmost child, which would keep the view from being re-added to the window each frame. That
  was not checked, and it is the first suspect if the chrome flickers or loses hover. The toolbar being a native
  view could change how `WINDOW_DRAG_REGION_PROPERTY` drags work, and where popovers are attached.

#### 4.1 Layout: the page takes the whole window

While `chrome_auto_hide` is on:

- `vertical_tabs_layout_width()` returns 0 and `m_vertical_tabs_reserved_space` is 0 wide, so the page reaches the
  left edge.
- `rebuild_page_column()` doesn't add `m_toolbar_placeholder` (the same branch as `toolbar_is_in_sidebar()`), so
  the page reaches the top edge.
- The toolbar and the rail are always positioned as **overlays** over the page, like the hover-expanded rail. The
  page is never resized when the chrome shows or hides. Resizing would reflow the page on every key press.

#### 4.2 New `ChromeReveal` controller (`UI/Qt/ChromeReveal.{h,cpp}`)

It generalises `WindowControlsReveal` to two edges.

- State: `Hidden → Revealing → Shown → Concealing`, plus **`Held`** (kept shown, see 4.4). A single
  `QVariantAnimation` drives `progress` from 0 to 1. Reveal uses `Motion::SLOW` (220 ms) with `enter_easing()`, and
  conceal uses `Motion::BASE` (160 ms) with `exit_easing()`. With reduced motion, progress jumps to 0 or 1.
- `place()`: the toolbar's `y = -(1 - p) * toolbar_height`, and the rail's `x = -(1 - p) * rail_width`. The rail
  starts below the toolbar, as in the collapsed layout. With "slide only", nothing else is needed. Opacity is
  covered in 4.3.
- It updates the page surface's overlay insets (`set_vertical_tab_overlay_insets`, the toolbar equivalent of
  `m_bookmarks_bar_overlay_height`) every frame, or uses native children (see 4.3).
- `TabWidget` calls into it from `update_tab_chrome_visibility()` and `place_toolbar_over_page_column()`. It is the
  only place that decides whether the toolbar and the rail are visible.

#### 4.3 Fading in over the page

The chrome **slides and fades** by default. A setting turns the fade off and leaves only the slide (decided, D8).
The setting is decided by the user, not detected by the browser.

- New setting `Appearance::fade_chrome` (`"fadeChrome"` in the settings JSON, default `true`), shown on the
  settings page as "Fade toolbar and tabs in and out". `ChromeReveal` reads it when an animation starts, so changing
  it takes effect at the next reveal, without a restart.
- When it is off, `place()` only moves the geometry. No opacity is applied and the page never steps aside.
- Reduced motion overrides both: no slide and no fade, and the chrome appears at once.

Sliding is easy, because only the geometry changes. A true **fade** (opacity) over the page needs one of these:

- **A. Let the page step aside during the animation only.** Mark the chrome as an overlay for the 220 ms
  animation (`is_page_covered_by_overlay()` → Qt paints the page). Fade with `QGraphicsOpacityEffect` or painter
  opacity, then go back to native presentation once the chrome is fully shown or hidden. This works on every
  platform. It costs CPU for those frames, and there may be a one-frame glitch when the page switches between being
  drawn natively and by Qt.
- **B. Native child plus per-platform alpha:** `NSView.alphaValue` on macOS (a small `.mm` helper next to
  `MacWindow.mm`), and a translucent ARGB buffer on Wayland. This is close to free and smooth, but differs per
  platform.

Do a time-boxed spike (one day) of A and B on Linux and on macOS. Use B where it works and A elsewhere. The
`fade_chrome` toggle is what lets the user compare the two on their own machines.

#### 4.4 Input: what "holding Option" means

- **Detection:** in `BrowserWindow::eventFilter` (already installed app-wide), watch *spontaneous*
  `KeyPress`/`KeyRelease` events for `Qt::Key_Alt`. On macOS, Qt maps Option to `Key_Alt` and reports
  modifier-only changes as key events. Check this, and if needed add an `NSEvent` local monitor for
  `NSEventMaskFlagsChanged`.
- **Hold, not tap or chord:** start a timer (about 120–150 ms, configurable through a `ConfigVariableID` like the
  hover-expand ones) when Option or Alt goes down **alone**. Reveal only if no other key or mouse button was
  pressed before it fires. This stops Option+E (é), Alt+F and similar shortcuts from flashing the chrome.
- **Release** starts the conceal, unless the chrome is **held** (kept shown). It is held while:
  - the address field has focus. This is triggered by Ctrl/Cmd+L, Ctrl/Cmd+T, F6, or a click in it while revealed.
    Enter, Escape or focus leaving releases the hold.
  - a menu or popover from the chrome is open: the Ladybird menu, all tabs, site settings, permission prompt,
    downloads, a tab context menu.
  - a tab is being dragged.
  - the pointer is over the chrome when Option is released (decided, D2). The chrome stays until the pointer
    leaves it, with the same short grace margin and delay as `WindowControlsReveal` (`CONCEAL_MARGIN`,
    `CONCEAL_DELAY_MS`).
  - the chrome is pinned with "Keep Toolbar and Tabs Shown" (D4). While pinned, the chrome stays in place and
    Option does nothing. The page still doesn't resize, so the chrome covers its edges.
- **Safety resets:** `WindowDeactivate`, the window losing focus while Option is down, and page fullscreen all
  conceal and clear the state. This avoids a stuck-revealed state after Cmd+Tab with Option held.
- Revealing never takes focus from the page. A page also sees the Alt keydown itself, which is the current
  behaviour and is left alone.

#### 4.5 Conflicts to resolve

- **Linux and Windows:** tapping Alt alone currently reveals the temporary menu bar
  (`handle_menu_bar_event`). With `chrome_auto_hide` on, turn that off. The app menu stays reachable through the
  Ladybird button in the revealed toolbar.
- **macOS traffic lights (decided, D3):** hide them with the toolbar. They sit in the toolbar row. While the chrome
  is hidden, hide them through `MacWindow.mm` (`[[window standardWindowButton:] setHidden:]`, or `alphaValue`
  for a fade), and bring them back with the toolbar. Check that full-screen and the green button's hover menu still
  work when the window is revealed.
- **Linux client-side window controls and window dragging:** with no toolbar there is nothing to drag. Dragging
  works while the chrome is revealed (the toolbar has `WINDOW_DRAG_REGION_PROPERTY`). Keep `WindowControlsReveal`'s
  top-corner hover as a second way to reach the window controls.
- **Things anchored to the toolbar** (permission prompts, download popovers, find in page, site settings): any of
  these opening must reveal and hold the chrome. **Permission prompts appear without user action, so they must
  reveal the chrome on their own.**
- **Notification bars and the bookmarks bar:** leave them in the page column (they are rare and important), and
  keep the bookmarks bar default at `Never`.
- **Page fullscreen:** Option does nothing while a page is fullscreen.

### Phase 5: Polish (optional)

- A 2 px load-progress line along the top edge of the page while the chrome is hidden, because a hidden toolbar
  otherwise gives no sign that a page is loading.
- While held, Option could also show the full URL and security state in the toolbar. Hiding the URL is a phishing
  risk (see section 6).
- Settings page: a "Hide toolbar and tabs until Option/Alt is held" checkbox wired to `chrome_auto_hide`, beside the
  "Fade toolbar and tabs in and out" checkbox from 4.3.
- Record the Homebird changes in `QuietDesign.md`, or in a `HomebirdDesign.md` beside it.

## 5. Files touched (expected)

| File | Change |
|---|---|
| `Libraries/LibWebView/Settings.{h,cpp}` | New defaults, `chrome_auto_hide` and `fade_chrome` keys, migration, reveal delay config variable |
| `Libraries/LibWebView/WebUI/SettingsUI.cpp` | Welcome page doesn't force the sidebar open |
| `Base/res/ladybird/about-pages/settings/{tabs,appearance}.js` | Hide the removed options, add the auto-hide and fade toggles |
| `UI/Qt/ChromeLayout.h` | `slim_rail_width` |
| `UI/Qt/TabBar.{h,cpp}` | Small hooks: no expand, slim metrics, overlay layout, owns `ChromeReveal` and `TabTitlePopout` |
| `UI/Qt/ChromeReveal.{h,cpp}` *(new)* | Reveal state machine and animation |
| `UI/Qt/TabTitlePopout.{h,cpp}` *(new)* | Hover and focus title pop-out |
| `UI/Qt/BrowserWindow.{h,cpp}` | Option/Alt detection, no Alt-tap menu bar in this mode, resets |
| `UI/Qt/ApplicationActions.cpp`, `UI/Qt/WebContentView.cpp` | Remove or repurpose the sidebar action and its reserved shortcut |
| `UI/Qt/MacWindow.{h,mm}` | Traffic light visibility, optional flagsChanged monitor and NSView alpha |
| `UI/Qt/WebContentView*.cpp` | Top inset for the overlay toolbar, mirroring `set_vertical_tab_overlay_insets` |
| `UI/Qt/CMakeLists.txt` | Add the new sources |

## 6. Risks

| Risk | Mitigation |
|---|---|
| Fade over the native page surface stutters or flickers | Spike 4.3 early. Use native alpha (B) where it works. The user can turn the fade off with `fade_chrome`. |
| Option is a normal typing modifier on macOS (special characters) | Hold delay plus cancel on any other key (4.4) |
| Stuck-revealed or stuck-hidden after focus changes | Reset on deactivate and fullscreen. Use `QGuiApplication::queryKeyboardModifiers()` as a fallback check. |
| Upstream merge conflicts in `TabBar.cpp` | New files, small hooks, everything behind `chrome_auto_hide` |
| No visible URL or lock icon (phishing, "where am I") | Accepted trade-off for this browser. Option shows it instantly. Optional progress line. |
| Accessibility: hidden chrome is unreachable by keyboard or screen reader | F6, Ctrl/Cmd+L and Ctrl/Cmd+T reveal and hold. Hidden widgets stay in the accessibility tree, or are announced when revealed. |
| Diverges from QuietDesign "nothing animates on hover" | Deliberate. Document it. |

## 7. Testing

There are no automated tests for Qt chrome in `Tests/`, so most checks are manual. For each phase, test on Linux
(Wayland and X11 if both are used) and on macOS:

- [ ] A fresh profile opens in the new layout, and an old profile is migrated.
- [ ] Holding Option or Alt reveals both bars. Release hides them. A quick tap does nothing. Option+E types é
      without a flash.
- [ ] Cmd/Ctrl+L reveals and focuses the address field. Typing a URL and pressing Enter navigates and conceals.
- [ ] Clicking a tab while revealed switches to it. Release conceals.
- [ ] A permission prompt or download popover reveals and holds the chrome.
- [ ] Hovering a favicon shows its title. With the rail revealed, Ctrl+Tab briefly shows the new tab's title.
- [ ] F6 moves focus into the rail. Up and Down move between tabs, and the focused tab shows its title. Enter
      selects it, and Escape returns to the page.
- [ ] Pinned tabs, audio and capture badges, the loading ring and drag-reordering still work in the slim rail.
- [ ] Reduced motion: no slide or fade, the chrome just appears.
- [ ] `fade_chrome` off: the chrome slides without fading, and the page never steps aside. Toggling it takes effect
      at the next reveal.
- [ ] Page fullscreen, window fullscreen, multiple windows, private windows.
- [ ] No page reflow (check with a page that logs `resize` events) while the chrome reveals.
- [ ] Unit test in `Tests/LibWebView` for the new settings defaults, the migration and the `chrome_auto_hide`
      round trip.

## 8. Decisions and open questions

### Decided

- **D1. Key:** Option on macOS, Alt on Linux and Windows. Both are `Qt::Key_Alt` in Qt.
- **D2. Releasing the key over the chrome:** the chrome stays visible until the pointer leaves it.
- **D3. macOS traffic lights:** hidden with the toolbar, and revealed with it.
- **D4. Old sidebar shortcut:** reused as "Keep Toolbar and Tabs Shown", a per-window pin.
- **D5. Upstream:** Ladybird will keep being merged in. New behaviour goes in new files behind the
  `chrome_auto_hide` setting, and upstream code paths are guarded rather than deleted.
- **D6. Title pop-out:** title only.
- **D7. Focus:** tabs become keyboard-focusable, with arrow keys moving between them in the rail.
- **D8. Fade:** the chrome slides and fades by default. The `fade_chrome` setting (settings page and settings
  JSON) turns the fade off, leaving only the slide. There is no automatic detection.

### Open

None.

## Follow-up: Spotlight-style address bar

With the chrome hiding itself, the address field no longer sits in the toolbar. It opens as a card over the page. See `SpotlightAddressBarPlan.md`.
