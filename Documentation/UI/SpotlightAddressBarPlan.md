# Plan: Spotlight-style address bar for Homebird

Status: **implemented, committed, checked on Linux X11 only** (see "Status" below). Builds on `OutOfTheWayChromePlan.md` (section 2 has the code map).

## 1. Goal

The address field appears as a floating card, like Spotlight:

- centered horizontally in the page area, its top edge about 1/3 of the window height from the top;
- opens with Ctrl+L (Cmd+L on macOS), Ctrl+T (new tab) and F6, and on a click on the hidden-chrome URL cue if one is added later;
- the suggestions list drops down below the field, inside the same card;
- Enter navigates, Escape or a click outside closes it, and the page keeps its place and focus afterwards;
- **the toolbar has no address field any more (decided, S4).** The card is the only place the address is shown or typed.

It stays inside the window. Placing it above the window was dropped (Wayland can't tell a client where its window is).

## 2. What already exists

| Piece | Where | Use |
|---|---|---|
| `FieldPanel` | `WindowToolbar.cpp:~740` | A card over the page that holds the `LocationEdit` and grows to hold the suggestions. It already has a shadow, rounded corners and "page steps aside" handling per platform (native child on macOS, layer on Windows, Qt-painted page elsewhere). **This is the card.** |
| `WindowToolbar::update_field_panel()` | `WindowToolbar.cpp:1577` | Sets the panel's geometry from the field's slot in the toolbar. Expanded width is `FIELD_PANEL_WIDTH` (600) in the sidebar arrangement. **This is the one place that decides where the card goes.** |
| `Tab::focus_location_editor()` | `Tab.cpp:1171` | Focuses the field and opens the suggestions. Ctrl+L goes through it (`BrowserWindow.cpp:2110`). |
| `WebContentView::set_suggestions_over_page` / `is_page_covered_by_overlay` | `WebContentView.cpp:2006` | Makes the page step aside so Qt can paint the card. |
| `TabWidget::update_chrome_focus_hold()` | `TabBar.cpp:~5980` | Today, field focus holds the whole chrome shown. This must stop in Spotlight mode. |

The `LocationEdit` is owned by the `Tab`, and the `FieldPanel` by the `WindowToolbar`. Both stay as they are. Only the panel's rectangle changes.

## 3. Approach

Reuse the existing panel. Add a "floating" placement to `update_field_panel()` that ignores the toolbar slot:

```
width  = min(SPOTLIGHT_WIDTH (640), page_width - 2 * FIELD_PANEL_WINDOW_MARGIN)
x      = page_rect.x + (page_rect.width - width) / 2
y      = page_rect.y + page_rect.height / 3      // the field's top edge
```

The panel is tall only as far as the field plus the suggestions (the existing `sizeHint()`), so the top edge stays put as the list grows. Clamp the bottom to the window.

Everything else (autocomplete, favicon and site icons, focus ring, bookmark star) is the same `LocationEdit`, so nothing is duplicated.

### Gate

Behind a new `TabSettings::chrome_auto_hide`-style setting (suggested name `Appearance::spotlight_address_bar`, default on when `chrome_auto_hide` is on). Upstream's toolbar placement stays as the off path, which keeps merges small.

## 4. Slices (each leaves a working browser, each its own commit)

1. **Placement, and the toolbar field goes.** While the setting is on, `WindowToolbar` does not show `m_field_slot`, so the toolbar keeps only its buttons. `update_field_panel()` has a branch that hides the panel unless the field is being edited, and then uses the rectangle above instead of the slot's. The `LocationEdit` stays alive and parented in the panel while hidden, so tab switching and `park_editing_session` keep working. Check on Linux: card position, resize of the window while open, tiny windows (width below 640, height below the card), multiple windows.
2. **No chrome reveal.** In `update_chrome_focus_hold()` and `is_in_chrome()`, do not count the field as chrome, so Ctrl+L does not slide the toolbar in. Make `BrowserWindow.cpp:2110` open the card even while the toolbar is hidden. Check that `ChromeHold::Focus` still works for the toolbar's other widgets.
3. **Open and close.** Ctrl+L, Ctrl+T and F6 open it. Escape, Enter and an outside click close it and give focus back to the page (`focus_return_requested`). A click in the page must not also navigate or click a link: the existing outside-click filter at `WindowToolbar.cpp:1638` should swallow it. Tab switch, window deactivation and page fullscreen close the card (`park_editing_session` already exists for tab changes, so check what it does here).
4. **Look.** A bigger field (about 44 px high, 16 px text), a larger corner radius (about 14), the existing popover shadow, a faint dim of the page (about 12 %) behind it if the page can be painted under Qt. Follow `QuietDesign.md` (neutral colour, accent only for focus). Show the favicon or a search glyph at the left.
5. **Motion.** A fade and a 6 px rise from below over `Motion::BASE` (160 ms) with `enter_easing()`, and `Motion::EXIT` (80 ms) out. Use `QGraphicsOpacityEffect` with `add_floating_surface()` as in `update_chrome_fade()`, only for the duration of the motion. Reduced motion: no animation.
6. **Popovers via the card (S6).** Ctrl+D and the site settings and translate popovers open the card, then anchor to its buttons through `move_popover_below`. The card stays open while one is shown, and closes with it.
7. **Indicators outside the toolbar (S5).** Camera, microphone and location chips on the tab and rail while the chrome is hidden. Check that a hidden rail still shows them (it may need a small always-visible dot at the window edge).
8. **Polish and docs.** Settings page toggle, a menu entry (so the path is discoverable), the checklist below, and a status block here and in the chrome plan.

## 5. Risks

- **Translucency over the page.** The dim and the fade need Qt to paint the page (CPU cost, only while the card is open or moving). The card itself is cheap. Spike the dim in slice 4 before promising it.
- **Wayland stacking.** The panel is a child widget, so the page's Wayland subsurface may stack above it. `FieldPanel` already handles this for the expanded field, but it was only tested in the toolbar's place. Check slice 1 on KDE Wayland first.
- **Focus.** The card must take keyboard focus without the page's Alt/Ctrl shortcut handling swallowing Ctrl+L again. `is_browser_reserved_shortcut()` in `WebContentView.cpp` should already cover it.
- **Autocomplete host.** `set_suggestions_host()` lists suggestions inside the panel. Make sure the list's height clamp uses the window, not the old toolbar slot.
- **Mergeability.** Keep the new code in small helpers in `WindowToolbar.cpp` or a new `SpotlightPlacement.h`. Do not rewrite `update_field_panel()`.

## 6. Testing (manual)

Linux (Wayland and X11 via Xvfb) and macOS if available: open with each key, type and pick a suggestion, Escape, click away, resize while open, a small window, two windows, fullscreen page, reduced motion, dark and light theme, a private window, switching tabs while open. Take a screenshot per state, and say which were not checked.

## 7. What losing the toolbar field takes with it

`LocationEdit` also holds the site settings button, bookmark star, zoom level, translate button and the location, microphone and camera "in use" chips. Popovers for these are anchored to it (`Tab.cpp:1635-1757`, `move_popover_below(popover, *m_location_edit)`). With no field in the toolbar:

- **In-use chips.** The camera, microphone and location chips are a privacy signal. The tab rail already has tab indicators (`TabBar.cpp:479`), but the rail is hidden too. Needs an answer (see open question O1).
- **Popovers.** Ctrl+D (bookmark), the site settings and the translate menu must anchor to something that exists when the card is closed. Default: open the card first, then anchor to its buttons; the card stays open while the popover is. Alternative: anchor to the window's top center.
- **Current URL.** It is only visible by opening the card. The card opens with the full URL selected, as Ctrl+L does today.
- **Window drag region.** The slot had `WINDOW_DRAG_REGION_PROPERTY`. Check that the toolbar still has a draggable gap.
- **Toolbar width.** The toolbar's other buttons no longer have a field to share the row with. Check that the layout does not stretch strangely (`WindowToolbar.cpp:1548`).

## 8. Decisions

- **S1.** The card appears only on Ctrl+L, Ctrl+T and F6 (and a menu entry). Nothing in the toolbar opens it.
- **S2.** No dim behind the card at first. Add it in slice 4 only if the spike is cheap.
- **S3.** Width is a fixed 640 px, and shrinks in small windows.
- **S4.** The toolbar's address field is removed while the setting is on. The card replaces it, not adds to it.

- **S5 (was O1).** While the card is closed, the camera, microphone and location indicators show as small chips on the tab and the rail (the existing tab indicators, `TabBar.cpp:479`, which the tab already has for speaker, microphone and camera; add location if missing), and in the card when it opens. They must stay visible when the rest of the chrome is hidden, so they are a slice of their own (slice 7 below).
- **S6 (was O2).** Ctrl+D, the site settings and the translate popovers open the card first, then anchor to its buttons. The card stays open while the popover is.

## 9. Open

None.

## 10. Status

Built in eight commits after the plan. What was checked, on a private Xvfb display with xfwm4 and the `xcb` platform (not Wayland, not macOS, not Windows). Key and click input was sent with XTEST, and the results were read from screenshots.

| Slice | State |
|---|---|
| 1. Placement, toolbar field gone | Done. The card is at most 640 px wide, centered, with its top edge at 1/3 of the window height. Checked at 1200x900 and 500x300, and after a resize while open. |
| 2. No chrome reveal | Done. Ctrl+L, Ctrl+T and F6 open the card with the toolbar and rail staying hidden. Holding Alt still shows them. |
| 3. Open and close | Done. Esc, Enter, a click outside, a tab switch and the window losing focus close the card, and the page gets the focus. Page full screen closes it, in code only. |
| 4. Look | Done. The field is 44 px tall with 16 px text and 14 px corners. |
| 5. Motion | Done. It rises 6 px and fades in over 160 ms, and fades out over 80 ms. Rapid open and close, and open then new tab, ended in the right state. The fade needs the fade-chrome setting, and reduced motion skips it. Only the fade was seen, in frame samples. |
| 6. Popovers | Done. Ctrl+D opens the card with the popover hanging from it, and Esc closes both. The site settings, zoom, translate and permission popovers use the same code and were not run. |
| 7. Capture badge | Written, builds and starts. **Not seen in use**: the test display has no camera, microphone or location source, and no prompt came up. |
| 8. Docs | This section. |

### Where it differs from the plan

- **No new setting.** The card is on exactly when `chrome_auto_hides()` is: the existing "chrome auto-hide" setting (`chromeAutoHide`, default on) in the tab settings, and only for the Vulkan window build (and, since the macOS work, the macOS build) with the collapsed rail. With it off, the field stays in the toolbar as before. A second toggle would only duplicate it.
- **No new menu entry.** File > Open Location… already exists, and opens the card too, as it calls the same path as Ctrl+L.
- **A click outside is not swallowed.** The click that closes the card also reaches the page, so a click on a link closes the card and follows the link. Slice 3 planned to swallow it.
- **Closing does not park the editing session.** A card that is closed by a tab switch does not come back with what was typed, as the field in the toolbar does.
- **The badge is square.** It is a native child, which is opaque, so it has no rounded corners. It shows in the top right corner while the chrome is hidden and any tab of the window uses the camera, the microphone or the location. The tab bar's own camera and microphone chips stay as they are.

### Known gaps

- After Alt-Tab away from the window and back, no card is shown, as intended, but typed text is lost.
- Wayland and macOS were not run. On Wayland the card is a child widget of the window, so stacking over the page's subsurface is the thing to check first.
- **macOS (written, not built or run).** The card was off there because `chrome_auto_hides()` was false for the macOS page (see "Status of 4d" in `OutOfTheWayChromePlan.md`). It is on now. The panel was already a native view, so it stacks over the page without the page stepping aside. The card fades by the panel's and its shadow's own opacity, and `register_address_card_surface()` does nothing there.
- The badge, and the site settings, zoom, translate and permission popovers from the card, still need a run with a real camera or location.
