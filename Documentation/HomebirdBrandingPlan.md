# Plan: Rebranding Ladybird as Homebird

Status: **draft**. Nothing is built yet. The decisions are in [section 8](#8-decisions-and-open-questions).

## 1. Goal

Everything a user sees or the operating system identifies says "Homebird", not "Ladybird": window titles,
dialogs, about pages, the app icon, the desktop entry, notifications and profile folders. Merging upstream
Ladybird must stay as cheap as it is today.

## 2. The rule

**Rebrand what users and the OS see. Leave what the code calls itself.**

Upstream says "Ladybird" about 8,000 times, and almost all of those are names inside the code. Renaming them
would make every upstream merge a conflict storm. So:

- New behaviour and new assets go in **new files**. New files never conflict.
- Upstream files get **one-line edits** at the places a user sees the name. When upstream edits the same line,
  the conflict is small and obvious.
- One source of truth for the name, so a later rename is one line.
- A check script finds the "Ladybird" strings that upstream adds after each merge.

## 3. What stays "Ladybird"

| What | Why |
|---|---|
| `Ladybird::` namespace, `LADYBIRD_*` CMake variables and macros, the `ladybird` CMake target and binary, `Meta/ladybird.py` | Code names. Thousands of uses, changed constantly upstream. |
| Qt object names like `LadybirdLocationEdit`, `LadybirdMenuBar` | `UI/Qt/ChromeStyle.cpp` selects on them. Invisible. |
| `resource://ladybird/`, `Base/res/ladybird/`, `ladybird.sendMessage` | Internal URL scheme and page bridge. Invisible. |
| `BROWSER_NAME` (`Libraries/LibWebCommon/Loader/UserAgent.h:65`) | Builds the user-agent string websites see, and the crash and webcompat report formats. Sites and `WebCompat.json` recognise "Ladybird" (decision D2). |
| Copyright headers, `LICENSE` | BSD-2 requires keeping the notices. |
| Internal queue and schema names (`org.ladybird.BluetoothAdvertScanner`, `org.ladybird.cpu-profiler-ready.*`) | Process-internal, never shown. |

## 4. Code map

### 4.1 The single source of truth

A new header-only file holding the product name and identity, for example:

```
#define PRODUCT_NAME "Homebird"
#define PRODUCT_APP_ID "org.homebird.Homebird"
#define PRODUCT_DIRECTORY_NAME "Homebird"
```

Macros, so they join with string literals the way `BROWSER_NAME` does. It must be includable from
`Libraries/LibWebView`, `UI/Qt` and `Services/AudioServer`. `Libraries/LibWebCommon/Branding.h` is the
candidate; check the include paths of `Services/AudioServer` when building slice 1.

### 4.2 App identity (decision D1: Homebird gets its own)

Sharing these with Ladybird would make an installed Homebird and a native Ladybird write the same profile, and
launching one could hand its URL to the other through the pid handover in `BrowserProcess.cpp`.

| Concern | Where |
|---|---|
| Qt app name | `UI/Qt/Application.cpp:1212` `setApplicationName` |
| Linux desktop ID | `UI/Qt/Application.cpp:1221` `setDesktopFileName`; `UI/Qt/ExternalURLHandler.cpp:25` `default_ladybird_desktop_id` |
| macOS bundle ID | `Meta/CMake/cmake_options.cmake:58,61` `LADYBIRD_BUNDLE_IDENTIFIER`; `UI/Qt/ExternalURLHandler.mm:89` |
| Windows app ID and single-instance mutex | `Meta/CMake/cpack_project_config.cmake:27`; `UI/CMakeLists.txt:182` |
| Single-instance pid file name | `Libraries/LibWebView/BrowserProcess.cpp:234` `process_name` |
| Profile folders | `Libraries/LibWebView/Profile.cpp:20,164-168`; `Application.cpp:845` (instance data) |
| Crash report folder | `Libraries/LibWebView/CrashReportStore.cpp:46` |
| Notifications | `Libraries/LibWebView/NotificationFreedesktopArguments.cpp:72,74,104`; `NotificationBackendMacOS.mm:63,134` |
| Audio client name (shows in the volume mixer) | `Libraries/LibWebView/AudioDaemonSocket.cpp:48`; `Services/AudioServer/PulseAudioWrappers.cpp:67` |
| Media session title (shows in the OS media controls) | `Libraries/LibWebView/MediaSessionCoordinator.cpp:99` |
| macOS quarantine agent | `Libraries/LibWebView/QuarantineMacOS.mm:21` |
| Orca screen reader scripts | `UI/Qt/Application.cpp:220` `install_orca_scripts` installs into `orca-scripts/Ladybird`; `UI/Qt/OrcaScripts/Ladybird/script.py:31` and `script_utilities.py:74` match on the toolkit name. Orca picks the script by app name, so changing the app name without these breaks screen reader support. |

Leave the database name in `Application.cpp:1951` alone: it's inside the profile folder, which is already
separate.

### 4.3 Icons (decision D3: placeholder for now)

Add Homebird icons as new files under `UI/Icons/homebird/` and point the existing references at them.

| Icon | Where it's referenced | Change |
|---|---|---|
| Window icon, normal and private | `UI/Qt/ladybird.qrc:3-4`, loaded as `:/Icons/ladybird.png` in `UI/Qt/BrowserWindow.cpp:412` | Give the new file the old name with an alias (`<file alias="Icons/ladybird.png">../Icons/homebird/homebird.png</file>`), so the C++ doesn't change. Check that the alias gives the same resource path. |
| Linux desktop entry, icon, metainfo | `Meta/CMake/freedesktop/org.ladybird.Ladybird.{desktop,svg,metainfo.xml.in}`, installed by `UI/cmake/InstallRules.cmake:327-403` | New `org.homebird.Homebird.*` files next to them. Point the install rules at the new names. |
| macOS app icon | `UI/Icons/macos/app_icon.iconset` and `AppIcon.icon` (`UI/CMakeLists.txt:76-95,159`) | New iconset and `.icon` under `UI/Icons/homebird/macos/`. Change the paths. |
| Windows icon | Built from the macOS iconset (`UI/CMakeLists.txt:159-165`) | Follows the macOS iconset change. |
| About page logo | Inline SVG in `Base/res/ladybird/about-pages/version.html:157` | Replace the SVG. |

Placeholder: a simple original mark, not a recolored Ladybird logo (the Ladybird mark is trademarked). One script,
`UI/Icons/homebird/generate_placeholder_icons.py`, draws it and renders every PNG with ImageMagick (`magick`, with
its rsvg renderer). When real artwork exists, replace the generated files and delete the script.

Overwriting `ladybird.png` in place would change no text, but every upstream icon update would then be a binary
conflict, and nothing would show which files were rebranded.

### 4.4 Visible strings

About 330 string literals in `UI/`, `Libraries/LibWebView`, `Services` and `Base/res` contain "Ladybird". Many
are object names that stay (section 3); the user-facing ones have not been counted yet. Known places:

- **Qt UI:** dialogs in `UI/Qt/Application.cpp:595-597,2053,2394`, `UI/Qt/Tab.cpp:695,757`,
  `CrashReportReviewWidget.cpp:76,339`, `PasskeyPopover.cpp:304,306`, `ProcessManagerWindow.cpp:557`,
  `WebCompatReportReview.cpp:497`, the default bookmark in `BookmarkStore.cpp:155`.
- **WebUI:** `Libraries/LibWebView/WebUI/CrashReportsUI.cpp:40`. The about page name comes from
  `UI/Qt/VersionPage.cpp:27`, which reads `BROWSER_NAME`; switch it to `PRODUCT_NAME`.
- **Pages:** `Base/res/ladybird/about-pages/` (version, welcome, settings, certificate, bookmarks, crashes,
  downloads and the settings scripts) and `Base/res/ladybird/templates/error.html:195`. Edit the text directly.
  Point the Privacy Policy and Trademark Policy links in `version.html:193-194` elsewhere or remove them.

How to edit: `tr("Ladybird is already running…")` becomes `tr("%1 is already running…").arg(PRODUCT_NAME)`.
For `sv`, `_string` and `QStringLiteral` literals, use the macro by literal concatenation where the text allows
it.

Ruled out:
- **A Qt English "translation" file:** no source edits, but only 7 of the strings use `tr()`, so it misses most
  of them, including all of the HTML.
- **A build-time find-and-replace:** it can't tell visible text from code names, and it silently stops covering
  new strings.

### 4.5 The check script

A new `Meta/check-homebird-branding.py` with an allowlist file next to it. It reports "Ladybird" in:

- string literals in `UI/`, `Libraries/LibWebView` and `Services`, skipping object names (`Ladybird[A-Z]\w*`),
  `org.ladybird.` internal names, `resource://ladybird` and comments;
- text in `Base/res/ladybird/**/*.{html,js}`, skipping `resource://ladybird` and `ladybird.sendMessage`;
- the Homebird freedesktop files.

It exits non-zero on anything not in the allowlist. Run it after every upstream merge.

## 5. Slices (one commit each, each leaves a working browser)

1. **Identity:** the branding header, then everything in section 4.2. Check: a Homebird dev build and a native
   Ladybird run side by side without handing URLs to each other, the profile is created under
   `~/.config/Homebird/`, notifications and the volume mixer say Homebird, Orca still loads its script.
2. **Placeholder icons:** section 4.3. Check: the window icon (normal and private), the installed desktop entry
   in the KDE launcher, the about page logo. macOS and Windows icons are not checkable on this machine.
3. **Visible strings:** section 4.4. Check: a screenshot of each changed dialog and page that can be reached.
4. **Check script:** section 4.5. Check: it passes on the tree, and fails when a test string is added.

**Status of slice 1 (uncommitted):** built and run. New file `Libraries/LibWebCommon/Branding.h` holds
`PRODUCT_NAME` and `PRODUCT_APP_ID`. Used in `BrowserProcess`, `Application`, `Profile`, `CrashReportStore`,
`NotificationFreedesktopArguments`, `MediaSessionCoordinator`, `AudioDaemonSocket`, `PulseAudioWrappers`,
`CrashReportsUI`, `UI/Qt/Application.cpp`, `ExternalURLHandler`, and in the CMake bundle ID, installer ID and
mutex. Differences from the steps: the Orca script resources keep their `Ladybird` folder, and only the folder
they are installed into takes the product name, since Orca matches that folder to the app name. Passkeys stay shared (O2).
Checked: a dev build ran with a throwaway `XDG_*` tree on a private X display and created
`Homebird/Profiles/developer` under config, data, cache and runtime, and `orca/orca-scripts/Homebird`.
Not checked: Orca actually loading the script, two browsers side by side, notifications, the volume mixer,
the macOS and Windows edits (they can't be built here), the Linux desktop entry and icon (slice 2; until then
notifications name an icon ID that isn't installed), `Tests/LibWebView`.

**Status of slice 2 (uncommitted):** built and run. Placeholder bird (teal on a rounded square; the private
window icon is dark) in `UI/Icons/homebird/`. Wired in: `ladybird.qrc` aliases (the C++ is unchanged;
`rcc --list-mapping` shows `:/Icons/ladybird.png` pointing at the new file), the new `org.homebird.Homebird.*`
desktop, service, metainfo and svg files, the names in `InstallRules.cmake` and `package-appimage.sh`, the macOS
iconset and Icon Composer paths in `UI/CMakeLists.txt` (the Windows icon is packed from the same iconset), and
the logo on the about page and the welcome page. Differences from the steps: the welcome page logo is also
replaced, and the Privacy and Trademark links on the about page are left for slice 3. The about page's brand
colour is now teal, but `--brand` in `ladybird.css`, which the welcome page logo uses, is still purple.
Checked: the build succeeds; screenshots from a dev build on a private X display show the new logo, complete,
on the about page and on the welcome page; the window class is `Homebird`; `check_style.py` and
`check_newlines_at_eof.py` pass.
Not checked: the window icon itself (the X property was empty on a bare X display with and without a window
manager, and the window has no title bar, so I could not tell whether that is the same for the old icon);
the KDE launcher entry and an installed build; macOS and Windows icons; Flatpak, whose manifest still names
`org.ladybird.Ladybird` and expects the installed files to match (not touched, not used here);
`check_png_sizes.sh` (`optipng` isn't installed); the Icon Composer fill colours in `icon.json`.

**Status of slice 3 (partial):** the user-visible strings in `Base/res/ladybird/` (About, Welcome,
Settings, certificate, downloads, crashes, the error template, and the default-browser row in `welcome.js` and
`settings/startup.js`), the Qt dialogs, popovers and tooltips in `Tab.cpp`, `PasskeyPopover.cpp`,
`PermissionPromptPopover.cpp`, `ProcessManagerWindow.cpp` and `WebCompatReportReview.cpp`, and the crash report
field in `CrashReportReview.cpp`. The About page name comes from `PRODUCT_NAME` (`VersionPage.cpp`). The window
title comes from `BROWSER_PRODUCT_NAME`, which `Libraries/LibCore/CMakeLists.txt` now sets to "Homebird" (it
is a CMake literal, so change it there too if the name changes). Left as "Ladybird" on purpose: the default
bookmarks (they link to Ladybird's site and repo), the passkey keyring labels (O2), the About page's Privacy and
Trademark links, and the `BROWSER_NAME` user agent. Checked: `./Meta/ladybird.py build ladybird` links, and
`Tests/LibWebView/test-webdriver-default-browser.py` passes against the new strings. Not checked: a screenshot
of the changed pages and dialogs, the window title, and the crash review field.
The macOS permission texts in `UI/Info.plist` (location, Bluetooth, camera, microphone) now say "Homebird"
(found by unpacking the ci.12 DMG; not rebuilt or run yet). The bundle folder in the build tree stays
`Ladybird.app`, as does the `ladybird` executable inside it; `Meta/Homebird/package-macos.sh` renames the bundle
to `Homebird.app` for the DMG.

Then one `Documentation:` commit for the status notes in this plan.

## 6. Merging upstream

Measured on 2026-12-10 after adding an `upstream` remote (`https://github.com/LadybirdBrowser/ladybird.git`):
Homebird is 396 upstream commits behind. A trial merge (`git merge-tree`) conflicts in 4 files, all from the
chrome work, none from branding: `Libraries/LibWebView/Settings.h`, `UI/Qt/BrowserWindow.h`, `UI/Qt/Popover.cpp`,
`UI/Qt/TabBar.cpp`. Prefer `git merge` over rebasing: a rebase replays each of the 13+ commits and can hit the same
hunk again for each, and it rewrites commits you may have pushed. Merge often, so each merge stays small.

## 7. Risks

- **The dev profile moves.** The dev build uses `~/.config/Ladybird/Profiles/developer` today. After slice 1 it
  starts fresh under `~/.config/Homebird/`. See open question O1.
- **Upstream tests** in `Tests/LibWebView` may expect "Ladybird" paths or names. Run them after slice 1.
- **Default browser registration** on Linux and macOS goes by the desktop and bundle IDs, so after slice 1
  Homebird has to be set as the default browser again.
- **Orca:** see section 4.2.
- **Merges:** every one-line edit can conflict when upstream changes that line. That's intended. The check
  script catches what merges add.

## 8. Decisions and open questions

### Decided

- **D1:** Homebird gets its own app identity: desktop ID, bundle ID, profile folders, single-instance lock.
- **D2:** The user-agent string keeps "Ladybird", for web compatibility.
- **D3:** Use a placeholder icon until there is Homebird artwork.
- **D4:** Code names stay "Ladybird" (section 3).

### Open

- **O1:** Should the existing dev profile be copied over once, by hand or by code, or should it start fresh?
  Slice 1 starts fresh and touches nothing in `~/.config/Ladybird`.
- **O2:** Passkeys are stored in the Linux secret service under `org.ladybird.Passkey` and
  `org.ladybird.PasskeyPin` (`Libraries/LibWebView/PlatformAuthenticatorBackendLinux.cpp:41,43`). Slice 1 keeps them
  shared with Ladybird, so no passkey is lost. Give Homebird its own schema later if you want them apart.
