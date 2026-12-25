# Replay Buffer Pro Documentation

This folder documents the Replay Buffer Pro OBS Studio plugin. The plugin adds a dockable UI panel that controls the built-in OBS replay buffer, and trims saved files to a selected duration using FFmpeg libraries.

End-user behavior (dock, hotkeys, obs-websocket `SaveClip`) is documented on the website: the [usage guide](https://joshuapotter.github.io/replay-buffer-pro/usage/), [obs-websocket](https://joshuapotter.github.io/replay-buffer-pro/obs-websocket/), [custom filenames](https://joshuapotter.github.io/replay-buffer-pro/custom-filenames/) and [troubleshooting](https://joshuapotter.github.io/replay-buffer-pro/troubleshooting/) pages, whose sources are in `site/src/content/pages/`. The pages below cover internals.

## Architecture map
If you are new to the plugin, read in order:
1. Module entry + OBS integration: `docs/architecture/module-and-obs-integration.md`
2. UI layer (dock + widgets): `docs/architecture/ui-layer.md`
3. Replay buffer flow (save + trim): `docs/architecture/replay-buffer-flow.md`
4. Settings + hotkeys: `docs/architecture/settings-and-hotkeys.md`
5. Utilities + shared helpers: `docs/architecture/utilities.md`
6. Build + localization: `docs/architecture/build-and-localization.md`

## Runtime overview
1. OBS loads the module and registers the dock widget.
2. The dock creates UI controls (buffer length spinbox, save buttons).
3. Buffer length changes update OBS profile config and replay output settings.
4. Save actions trigger OBS replay buffer save.
5. When OBS emits the saved event, the plugin trims the saved file in a background thread.

## Key components and state
- `ReplayBufferPro::Plugin` is the dock widget; it owns managers, UI, and timers.
- `ReplayBufferManager` stores a pending save duration to decide if trimming is needed.
- `SettingsManager` reads/writes OBS profile config (`RecRBTime`).
- `PluginProperties` loads/saves the properties window's values (save buttons, in-memory clips, window size) in `properties.json`, reading the older `save_button_settings.json` when it doesn't exist yet.
- `HotkeyManager` registers per-button hotkeys and persists bindings to JSON.
