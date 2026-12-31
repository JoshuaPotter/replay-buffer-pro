# UI Layer (Dock + Widgets)

This document describes the dockable UI panel and the widget components that control replay buffer behavior.

## Dock panel responsibilities
- Host the replay buffer controls inside an OBS dock (`ReplayBufferPro::Plugin`).
- Wire UI events to settings and replay save actions.
- Observe OBS frontend events and update UI state.
- Periodically reload buffer length from OBS settings.

## UI composition
The dock content is wrapped in a padded `QFrame` (`replayBufferProFrame`, `NoFrame` shape), mirroring the `controlsFrame`/`scenesFrame` pattern native OBS docks use to get a consistent gutter between the dock's border and its content. Inside it, the dock assembles a vertical layout that includes:
- Subtitle label (`WidgetTitle`).
- Buffer length header with a label and a seconds spinbox (`QSpinBox`, with its up/down step buttons enabled).
- Save clip section title and a grid of save buttons.
- A footer `QToolBar` (`UIComponents::createFooter(...)`) spanning the frame edge to edge, with a properties (gear) button on the right. Built like OBS's Audio Mixer footer: inside a dock the theme's `OBSDock QToolBar` rules give it the top border and button styling, and the `icon-gear` class on the action's widget gives the theme's gear icon, with OBS's `:/settings/images/settings/general.svg` as the fallback.

## UI controls and behavior
### Buffer length controls
- A single `QSpinBox` is the buffer length control (no separate slider or tick-label row).
- A debounce timer (`Config::BUFFER_LENGTH_DEBOUNCE_INTERVAL`) prevents frequent OBS config updates while the value is being stepped/typed.
- When the replay buffer is active, the spinbox is disabled.
- Clicking or typing into the disabled spinbox triggers a warning dialog via an event filter.

### Save buttons
- Save buttons are generated from the current customizable duration settings.
- Buttons are arranged in a grid, 3 per row.
- 1 to 12 buttons (`PluginProperties`); `UIComponents::setSaveButtons(...)` deletes and rebuilds them in the grid when the count, durations or labels change.
- A button shows its custom label, or "Last <duration>" when it has none (`formatButtonLabel(...)` in `src/utils/duration-format.*`); a labelled button gets the duration as its tooltip.
- A full buffer save button spans the final row.
- Buttons are enabled only when the current buffer length is at least the duration they save.

## Properties window
`PropertiesDialog` (`src/ui/properties-dialog.*`) holds every plugin option, one page per area, with a page list on the left and OK / Cancel / Apply, styled after OBS Settings. New options get a page or a row here, not a dialog of their own. OBS has no API for adding a page to its own Settings window.
- Opened by the dock's footer properties button (Save Buttons page) and by **Tools → Replay Buffer Pro Properties** (`obs_frontend_add_tools_menu_qaction(...)`), modal over the OBS main window, through `Plugin::openProperties(...)`.
- **Save Buttons:** a Number of buttons spin box (1–12), then one row per slot (all 12 are built and the count shows or hides them) with duration, label (placeholder shows the default text), a hotkey field (`HotkeyEdit`) and a Clear button, and a Save Replay Buffer row that edits OBS's own Save Replay hotkey. Hidden rows show the bindings saved for those buttons, so raising the count shows what they will get back.
- **Save Method:** radio buttons "Through OBS" (default) and "Straight from memory (experimental)" (`SaveMethodPage`). With memory chosen, a line under the option says whether the current recording settings are supported, and a "Good to know" list gives the limits. The check is `ReplayBufferManager::memorySupport()`, which can only answer while the replay buffer is running.
- **Filenames:** the "Custom filenames" checkbox and a live preview, "A clip saved now would be named", built by `ReplayBufferManager::previewName(...)`, the code that names clips, from the live scene (`FilenamesPage`). While the checkbox is on, it shows "Filename format" with Reset, "Insert" buttons for tokens (Title, Program on Windows only, Capture source, Scene, Date, Time), "Default title" with Reset (disabled when the format has no `%TITLE`), and a line under "Filename format" that says when a token needs attention. Apply and OK put the default back in either field when it is empty.
- **Instant Replay:** the "Load finished clips into" list of the scene collection's Media Sources and VLC Video Sources (`InstantReplayPage`). Three setup steps show while no source is chosen. A chosen source shows a "Good to know" list: that each clip replaces the last at once, that saving the full replay buffer loads nothing, and that the source's own file or playlist is overwritten. A chosen source that is missing from the scene collection stays listed with a warning, so Apply doesn't turn the option off.
- **Updates** (`UpdatesPage`, `src/ui/updates-page.*`): the version (`PLUGIN_VERSION`, a compile definition from `buildspec.json`) and a Check for updates button, which runs `UpdateChecker` (see [utilities](utilities.md#update-check)). The line under the version says when there is nothing newer or the check failed. A new version gets a `NewVersionSection` (`src/ui/new-version-section.*`) with the changelog of every release since this one (up to 5), each release's version and date beside its changes, and one way to get it: an "Update to X" button that runs `UpdateInstaller` (Windows and macOS), a command with a Copy button (Linux), the OBS version it needs, or a download link. A failed install can be tried again. Once installed, no button works until OBS restarts. Closing the window cancels a download. The "Check for updates when OBS starts" checkbox (off by default) turns on the [startup check](utilities.md#update-check-at-startup) and its dialog. Nothing is installed without a click.
- **About** (`AboutPage`, `src/ui/about-page.*`): name and version, and rows with buttons for the website, the usage guide, reporting an issue and starring the project.
- The window opens at 820×600, or at the size the user last left it (`PluginProperties` window size, kept within the minimum and the screen), and is resizable down to 800×360; it never resizes itself. `Plugin::openProperties(...)` saves the size after the window closes, however it was closed. Each page sits in a frameless `QScrollArea` that scrolls only when the page is taller than the window, for example with 12 save buttons.
- Apply is enabled only while something differs from what is stored. `PropertiesDialog` takes a `const PluginProperties&` and `hasChanges()` compares the widgets against it (and against the hotkeys' applied state), on every `changed()` signal from a page and every edit on Save Buttons.
- On Save Buttons, the note "Removed buttons keep their hotkeys if you add them back." appears once the count is below the stored one.
- The Save Method, Filenames, Instant Replay and Updates pages are `QWidget`s with a `changed()` signal. They share `createSettingRow(...)`, `createOption(...)`, `createRadioButton(...)` and `ThemedLabel` from `src/ui/setting-widgets.*` (OBS themes don't style radio buttons). A message about a setting, such as a warning, replaces its description or sits right under it as plain text in the theme's color (`ThemedLabel::setMessage(...)`), not in a box. Descriptions use `createMutedLabel(...)`, a `ThemedLabel`: it takes the OBS theme's muted color and, where that is below 4.5:1 on the window's background (the Classic, Rachni and Light themes), moves it toward the text color until it reaches that contrast.
- OK and Apply emit `applied()`; `Plugin::applyProperties(...)` stores the values and refreshes the dock buttons, hotkey names and bindings. Cancel discards edits made since the last Apply.
- While the window is open, OBS's background hotkeys are paused with `obs_hotkey_enable_background_press(false)`, as OBS does for its own Settings window, so pressing a bound key to rebind it does not save a clip. Closing restores OBS's rule from the "Hotkey focus behavior" setting (`HotkeyFocusType`). If the user switches away from OBS and back while the window is open, OBS reapplies that rule itself.

### Page states
Each page derives its state from its widgets in `refresh()`. No state is stored.

| Filenames state | Condition | Page shows |
| --- | --- | --- |
| Off | "Custom filenames" unchecked | Preview of the `_trimmed` name |
| On | Checked, `checkFilenameFormat(...)` finds nothing | Preview and the editor |
| On, wrong case | A token is in the wrong case (takes priority over the next row) | The line under "Filename format" turns into a warning naming the token |
| On, token with nothing to show | A token would become `Unknown` | The line under "Filename format" names the token (a warning for `%EXECUTABLE` outside Windows) |

| Instant Replay state | Condition | Page shows |
| --- | --- | --- |
| NoSources | Nothing to choose but None | Setup steps, list disabled and showing "No media sources yet" |
| Off | Sources exist, None chosen | Setup steps |
| Ready | A source is chosen | "Good to know" |
| Missing | The chosen source is not in this scene collection | A warning in place of the description, and "Good to know" |

| Save Method state | Condition | Page shows |
| --- | --- | --- |
| Through OBS | "Through OBS" chosen | The two options only |
| Memory, supported | Buffer running and `ClipWriter::describeStreams(...)` accepts its output | A green line under the option and "Good to know" |
| Memory, unsupported | Buffer running and the output is not accepted | A warning under the option and "Good to know" |
| Memory, unknown | Buffer not running | A gray line listing MKV, MP4 and MOV, and "Good to know" |

### Hotkey field
`HotkeyEdit` (`src/ui/hotkey-edit.*`) is modelled on OBS's `OBSHotkeyEdit`, which the frontend API does not export. It records one key combination with `obs_key_from_virtual_key(...)` and the same modifier mapping as OBS, plus the middle and extra mouse buttons. Each button shows its first binding; editing a row replaces all of that hotkey's bindings with one, and untouched rows keep any extra bindings set in OBS Settings → Hotkeys.

## Event and state flow
1. User steps or types a new value into the buffer length spinbox.
2. `UIComponents::updateBufferLengthValue(...)` updates the spinbox and save button enabled states.
3. Dock restarts the debounce timer and waits for input to settle.
4. On debounce timeout, `SettingsManager::updateBufferLengthSettings(...)` persists the value.
5. OBS frontend events update UI enabled/disabled state and reload buffer length when needed.

## Configuration inputs
- Spinbox range uses `Config::MIN_BUFFER_LENGTH` and `Config::MAX_BUFFER_LENGTH`.
- Debounce interval uses `Config::BUFFER_LENGTH_DEBOUNCE_INTERVAL`.
- Save buttons are generated from `PluginProperties`; `Config::MAX_SAVE_BUTTON_COUNT`, `Config::DEFAULT_SAVE_BUTTON_COUNT` and `Config::SAVE_BUTTON_DEFAULTS` (starting durations per slot) bound them.

## Key classes and functions
- `ReplayBufferPro::Plugin` (dock widget)
- `ReplayBufferPro::UIComponents::createUI()`
- `ReplayBufferPro::UIComponents::updateBufferLengthValue(...)`
- `ReplayBufferPro::UIComponents::updateBufferLengthState(...)`

## Related code
- `src/plugin/plugin.hpp`
- `src/plugin/plugin.cpp`
- `src/ui/ui-components.hpp`
- `src/ui/ui-components.cpp`
- `src/ui/properties-dialog.hpp`
- `src/ui/properties-dialog.cpp`
- `src/ui/save-method-page.hpp`
- `src/ui/save-method-page.cpp`
- `src/ui/filenames-page.hpp`
- `src/ui/filenames-page.cpp`
- `src/ui/instant-replay-page.hpp`
- `src/ui/instant-replay-page.cpp`
- `src/ui/setting-widgets.hpp`
- `src/ui/setting-widgets.cpp`
- `src/ui/hotkey-edit.hpp`
- `src/ui/hotkey-edit.cpp`
