# AGENTS

This file is a concise handoff for agents working in the Replay Buffer Pro OBS plugin.

## Project summary
- Adds a dockable OBS UI for replay buffer controls.
- Lets users adjust replay buffer length and save clips of customizable durations.
- Trims saved replays to the last N seconds using FFmpeg libavformat (no re-encode).

## Architecture map (start here)
- Module entry + OBS integration: `src/main.cpp`
- Dock widget + UI orchestration: `src/plugin/plugin.hpp`, `src/plugin/plugin.cpp`
- obs-websocket `SaveClip` vendor request: `src/plugin/websocket-command.hpp`, `src/plugin/websocket-command.cpp`
- Update check at startup (opt-in): `src/plugin/startup-update-check.hpp`, `src/plugin/startup-update-check.cpp`, its dialog `src/ui/update-dialog.hpp`, `src/ui/update-dialog.cpp`
- UI components: `src/ui/ui-components.hpp`, `src/ui/ui-components.cpp`
- Properties window: `src/ui/properties-dialog.hpp`, `src/ui/properties-dialog.cpp`, hotkey field `src/ui/hotkey-edit.hpp`, `src/ui/hotkey-edit.cpp`
- Properties pages (Save Method, Filenames, Instant Replay, Updates, About) and their shared widgets: `src/ui/save-method-page.*`, `src/ui/filenames-page.*`, `src/ui/instant-replay-page.*`, `src/ui/updates-page.*` (its new version section is `src/ui/new-version-section.*`), `src/ui/about-page.*`, `src/ui/setting-widgets.*`
- Replay buffer manager: `src/managers/replay-buffer-manager.hpp`, `src/managers/replay-buffer-manager.cpp`
- Packet ring (in-memory clips): `src/managers/packet-ring.hpp`, `src/managers/packet-ring.cpp`
- Settings manager: `src/managers/settings-manager.hpp`, `src/managers/settings-manager.cpp`
- Plugin properties (`properties.json`): `src/managers/plugin-properties.hpp`, `src/managers/plugin-properties.cpp`
- Clip loader (finished clips into a media source): `src/managers/clip-loader.hpp`, `src/managers/clip-loader.cpp`
- Hotkey manager: `src/managers/hotkey-manager.hpp`, `src/managers/hotkey-manager.cpp`
- Utilities: `src/utils/obs-utils.*`, `src/utils/logger.hpp`, `src/utils/video-trimmer.*`, `src/utils/clip-writer.*`, `src/utils/packet-window.hpp`, `src/utils/status-reporter.*`, `src/utils/update-checker.*`, `src/utils/update-installer.*`, `src/utils/update-package.*`, `src/utils/file-swap.*`, `src/utils/http-get.*`, `src/utils/changelog.*`, `src/utils/version-compare.*`, `src/utils/filename-format.*`
- Config constants: `src/config/config.hpp`
- Localization: `data/locale/en-US.ini`
- Build system: `CMakeLists.txt`, `buildspec.json`, `CMakePresets.json`, `cmake/`
- CI/CD: `.github/workflows/`, `.github/actions/`, `.github/scripts/`
- Linux test desktop (Docker, noVNC; builds and runs the `.deb` on any machine): `tools/linux-desktop/`
- OBS tests (Python; use the Windows and Ubuntu packages in real OBS on GitHub's machines, for releases and on demand): `tests/obs/`, `.github/workflows/obs-test.yaml`
- Flatpak bundle (the `com.obsproject.Studio.Plugin.ReplayBufferPro` extension's manifest, metainfo, `build-bundle.sh`, Docker build and test desktop): `tools/flatpak/`
- Website (Astro, deployed to GitHub Pages): `site/`

## Core runtime flows
User-facing descriptions of the interfaces below live in `site/src/content/pages/`, one page per subject: `usage.md` (setup, dock, hotkeys, output files, limits, in-memory clips, loading clips into a media source), `obs-websocket.md` (`SaveClip`), `custom-filenames.md` and `troubleshooting.md` (symptoms and `TRIM VERDICT` reasons). Each file builds a page and its `.md` twin. Update the matching one when a flow's behavior, limits, or error strings change.

### Buffer length update
1. User steps or types a new value into the buffer length spinbox in the dock.
2. Debounce timer expires.
3. `SettingsManager::updateBufferLengthSettings(...)` writes `RecRBTime` into OBS profile config.
4. If a replay output exists, updates `max_time_sec` and calls `obs_output_update(...)`.

### Save segment
1. User clicks a duration button or hotkey.
2. `ReplayBufferManager::saveSegment(...)` validates buffer active and duration <= current length.
3. `requestSave(...)` refuses the save if OBS would drop it (buffer inactive, recording paused), otherwise arms it with `obs_frontend_replay_buffer_save()`, folds it into a not-yet-started outstanding request, or defers it behind a file being written.
4. On the replay buffer output's own `saved` signal (mux thread), the manager reads the path and posts it to `handleSaveCompleted(...)` on the Qt main thread, which queues a trim job and issues any deferred request.
5. The manager's worker thread trims to a `.rbp-partial.<ext>` file, verifies its duration, renames it to `_trimmed` (numbered `_trimmed_2`... if that name is taken or reserved by a queued clip), then deletes the original.

### Save segment from memory (experimental, off by default)
1. With "Straight from memory (experimental)" chosen (Save Method page of the properties window; "Through OBS" is the default; `in_memory_clips` in `properties.json`), `saveSegment(...)` tries `saveFromMemory(...)` first.
2. `PacketRing` holds a reference to every packet of the replay buffer output via `obs_output_add_packet_callback(...)`, purged like OBS's own buffer. `ensureSubscribed()` attaches it; buffer stop clears it, and a timeline that starts over (a video DTS not after the previous one: a restart whose stop was suppressed) drops the old packets and expires captures still waiting (`timeline-restarted`). The purge rules are `purgeBuffer(...)` in `src/utils/packet-window.hpp`, unit-tested with `findStartGroup(...)`. The callback runs on OBS's interleave thread and must never block, so the ring keeps packets in keyframe-to-keyframe groups (`PacketGroup`) and `takeCapture(...)` shares whole groups instead of referencing each packet.
3. `ClipWriter::describeStreams(...)` allows MKV/MP4/MOV, H.264/HEVC/AV1, AAC/Opus, in SDR or HDR (Rec. 2100 PQ and HLG, with the mastering display and content light metadata OBS writes). Anything else, including other color spaces (`reason=colorspace`), or a ring that holds less than asked, falls back to the OBS path (`SAVE MODE: obs reason=...`).
4. A capture ends on the first packet at or after the press (OBS's `save_ts` rule). The worker writes the packets from `findStartGroup(...)` to that end with `ClipWriter::write(...)`, a port of OBS's `ffmpeg-mux`, to a partial file, verifies it, then renames it to `<name>_trimmed.<ext>`. Nothing is written twice and OBS fires no saved event.
5. `ClipWriter` mirrors OBS 32.2's `obs-ffmpeg-mux.c` and `ffmpeg-mux.c` (unchanged in 33.0.1 for what it ports); diff it against them when `buildspec.json` moves OBS. Details in `docs/architecture/replay-buffer-flow.md`.

### Custom filenames (off by default)
1. With "Custom filenames" on (Filenames page, `custom_filenames`, `filename_template` and `title_fallback` in `properties.json`), `renamedPath(...)` replaces `<name>_trimmed` in the final path of both save paths. `Plugin` passes `ReplayBufferManager` an empty format while the option is off.
2. `customNameAtPress(...)` runs at the press. OBS's `os_generate_formatted_filename(...)` fills in the date and its other patterns there, with the plugin's tokens escaped (`escapeFilenameTokens(...)`). `expandFilenameFormat(...)` in `src/utils/filename-format.*` then expands the plugin's tokens in one pass when the clip gets its name, so a `%` in a title is never read as a token, and shortens the title when the name is too long. It is pure C++ with unit tests in `tests/`; keep the token table in `custom-filenames.md` in step with it.
3. At the press, `capturedProgram()` picks the visible capture source in the live scene that names the clip (game capture, then window capture, then display capture, lowest first within each kind) and reads its name on every platform, and its title and executable where it reports them (`get_hooked`, Windows). The frontend gives the active scene, and the resulting `CustomName` travels with the `SaveRequest` or `PendingCapture`, so nothing is tracked between saves. The title and executable can be null. With no title, `renamedPath(...)` uses the expanded `title_fallback` (`%CAPTURE_SOURCE` by default). Any token with nothing to show becomes `Unknown`.
4. A custom name can be the original's own, for example with OBS's exact format, its replay prefix included. `processTrimJob(...)` then renames the clip over the original and skips deleting it. If the original stays locked, the clip is numbered instead. Names taken by any other file are numbered.

### Load clips into a media source (off by default)
1. The worker emits `ReplayBufferManager::clipFinished(path)` once a clip has its final name, on both save paths, never for full Save Replay Buffer files.
2. `ClipLoader::load(...)` (main thread) points the Media Source or VLC Video Source chosen under "Load finished clips into" (Instant Replay page, `clip_source_uuid` and `clip_source_name` in `properties.json`) at it, changing nothing else on the source.
3. It behaves like OBS's `instant-replay.lua`: a live source switches to the new clip at once. Nothing is queued.
4. Scene switching, playback control and playlists are deliberately left to OBS and other plugins.

### Save clip over obs-websocket
1. A client sends `CallVendorRequest` with vendor `replay-buffer-pro`, request `SaveClip` and exactly one of `{"duration": ...}` or `{"durationSeconds": N}`.
2. The callback (obs-websocket thread) turns it into N seconds in 1..`MAX_BUFFER_LENGTH`. `durationSeconds` must be a whole JSON number. `duration` is a number or text (`"120"`, `"5:22.6"`, `"1:05:00"`, `"1h30m"`) parsed by `parseDurationSeconds(...)` in `src/utils/duration-parse.*`, and fractions round to the nearest second. The parser is pure C++ with unit tests in `tests/`, built with `-DENABLE_TESTS=ON`; keep `obs-websocket.md` in step with its accepted forms.
3. It posts the save to the Qt main thread and waits only until `saveSegment(...)` returns, never for file I/O. A null parent means no message boxes. N is clamped to the current buffer length, so a request longer than the buffer saves the whole buffer instead of failing (unlike the dock buttons, which refuse).
4. The response is `{"accepted": true, "durationSeconds": saved, "requestedSeconds": N, "clamped": bool}` or `{"accepted": false, "error": ...}` (`invalid-duration`, `buffer-inactive`, `save-refused`, `unavailable`, `timeout`).
5. `OBS_FRONTEND_EVENT_EXIT` and the dock destructor unregister the request and release any waiting callback, because OBS may stop servicing Qt events before it joins the WebSocket threads.
6. The wait is bounded to 2 seconds, because obs-websocket restarts its server on the main thread (settings dialog) and waits for in-flight requests. A timed-out request answers `timeout` and is abandoned, so it never saves later.

### Save full buffer
1. User clicks “Save Replay Buffer”. Its hotkey row in the properties window is OBS's own Save Replay hotkey (the frontend's `OBSBasic.SaveReplayBuffer` on OBS 33, `ReplayBuffer.Save` on the replay buffer output on OBS 32), so a press of it is OBS's save, logged `no-pending-request` and left untrimmed.
2. `ReplayBufferManager::saveFullBuffer(...)` requests a `0`-duration save, an explicit do-not-trim marker.
3. The completion carrying that marker is logged `save-full-buffer` and left untrimmed.

### Correlating saves
- OBS holds a single armed save timestamp (`save_ts`) that a later request overwrites, so it never queues requests; a FIFO of requests drifts out of step with files. See `docs/architecture/replay-buffer-flow.md` for the OBS source citations.
- The manager keeps at most one outstanding request plus one deferred request (last-write-wins). A press before OBS starts writing folds into the outstanding request; a press while a file is being written is deferred; a press while a foreign save is being written waits behind a placeholder.
- A pre-flight gate mirrors OBS's own drop conditions (output inactive, video encoder paused), so a save OBS would drop is refused before any state exists.
- Completions come from the output's `saved` signal, not `OBS_FRONTEND_EVENT_REPLAY_BUFFER_SAVED`, which OBS suppresses when the buffer stopped mid-write or during scene collection/profile switches. Do not handle both, or every file is trimmed twice.
- The subscription is level-triggered via `ensureSubscribed()`, called on `REPLAY_BUFFER_STARTED`, every save request and every watchdog tick. It only acts while the buffer is active: OBS has no output handler at module load and the frontend API dereferences it unchecked, and an active buffer guarantees it exists. It keeps listening to an old output that still owes the outstanding request a file.
- A held request (deferred or waiting-foreign) is issued late, so its file ends after the key press. When it is issued, the manager records `heldNs`: the recorded time since the press, i.e. the wall-clock wait minus time recording was paused (`obs_encoder_get_pause_offset`), because paused time is not in the file. The trim job's `endOffsetSeconds` makes `VideoTrimmer::trimToWindow` end the clip at the press. Requests issued at once have exactly 0. A press older than the whole buffer fails with `window-not-in-buffer`; Save Replay Buffer saves are never trimmed back.
- A liveness-checked watchdog only releases requests OBS never started a file for. It never bounds how long a write takes (issue #40).
- The `saved` callback runs on the mux thread and must never block; `ensureSubscribed()` must disconnect before replacing the held output.
- A saved signal with nothing outstanding came from outside the plugin (OBS's own hotkey, tray, obs-websocket) and is logged `no-pending-request` but not trimmed.

## Key components and ownership
- `ReplayBufferPro::Plugin` (dock) owns UI, managers, timers, and OBS event wiring.
- `UIComponents` builds the UI and manages enabled/disabled state.
- `PropertiesDialog` is the plugin's properties window (Save Buttons, Save Method, Filenames, Instant Replay, Updates and About pages), opened by the gear button in the dock's footer toolbar and **Tools → Replay Buffer Pro Properties** through `Plugin::openProperties(...)`; `Plugin::applyProperties(...)` stores what it holds. Put new options on the page for the task they belong to, not in a dialog of their own (OBS has no API for a page in its own Settings window); there is no Experimental page, so mark an experimental option in its own name. Apply is enabled only while `hasChanges()` finds a difference from the stored `PluginProperties`. Each task page derives what it shows from its widgets in `refresh()` and emits `changed()`. Like OBS Settings, it pauses background hotkeys while open (`obs_hotkey_enable_background_press`) and restores OBS's `HotkeyFocusType` rule on close.
- `HotkeyEdit` captures one key combination the way OBS's unexported `OBSHotkeyEdit` does.
- `ReplayBufferManager` handles save requests and trimming, and owns the replay buffer output reference and its `saved` signal subscription.
- `SettingsManager` reads/writes OBS profile config and updates output settings.
- `HotkeyManager` registers a hotkey per save button in use, re-registers them when the button count changes, persists bindings (keeping those of removed buttons), and reads/replaces them for the properties window (`getAllBindings()`, `setBinding(...)`, which replaces every binding of that hotkey). Its `FULL_BUFFER` target is OBS's own Save Replay hotkey, not one of the plugin's: on OBS 33 the frontend hotkey `OBSBasic.SaveReplayBuffer` (profile config `[Hotkeys] OBSBasic.SaveReplayBuffer`), found at runtime; on OBS 32 the replay buffer output's binding (or the profile config's `[Hotkeys] ReplayBuffer` while there is no output). It writes the live hotkey and the profile config, as OBS Settings does, because OBS saves it only when its own Settings are applied. The OBS frontend already reroutes its callbacks to the Qt main thread, but under libobs's hotkey lock, so they only post the press and the save runs once the lock is released; its destructor unregisters every hotkey.
- `VideoTrimmer` trims using libavformat stream copy.
- `UpdateChecker` fetches the latest GitHub release (`releases/latest`, `tag_name`) with libcurl on a worker thread, only when the Updates page's Check for updates button is clicked or `StartupUpdateCheck` asks, and compares it with `PLUGIN_VERSION` using `compareVersions(...)` (pure C++, unit-tested in `tests/`). Closing the window aborts the request and joins the thread. It also finds the release file for this installation (`Installation::detect()`, `UpdatePackage::find(...)`) and the OBS version the release needs (`buildspec.json` at its tag), and reads what changed since this version from `site/src/content/changelog.md` at that tag (`changelogBetween(...)`), so keep that file's path and `## X.Y.Z (YYYY-MM-DD)` headings. `httpGet(...)` uses OBS's own libcurl because OBS ships Qt Network without a TLS backend.
- `StartupUpdateCheck` runs one `UpdateChecker` after `OBS_FRONTEND_EVENT_FINISHED_LOADING`, only with "Check for updates when OBS starts" on (Updates page, off by default), and shows `UpdateDialog` for a new version. The dialog is not modal, waits for open modal windows, streaming and recording to end, and is closed on `OBS_FRONTEND_EVENT_EXIT`. "Not now" hides it until the next OBS start, "Hide until next version" stores that version in `hidden_update`. The Updates page still shows a hidden version.
- `UpdateInstaller` installs that release in place on Windows and macOS when the Update button on the Updates page or in that dialog is clicked (both are `NewVersionSection`, which owns the installer): download, GitHub SHA-256 check, unpack with the system's `tar.exe` or `pkgutil`, then `swapFiles(...)` (renames only, with rollback; pure C++, unit-tested), because a loaded DLL can be renamed but not overwritten. It loads at the next OBS start, which also deletes the old files (`removeLeftovers()`). Linux shows a command to copy, and any other installation a download link. Released versions rely on the release file names, the packages' folder layout and `buildspec.json`'s OBS version, so don't change those. Details in `docs/architecture/utilities.md`.

## Configuration and persistence
- Buffer length config key: `RecRBTime`.
- Config section is `AdvOut` for Advanced mode, otherwise `SimpleOutput`.
- Save button hotkey bindings are stored in `hotkey_bindings.json` under the module config path, written on exit and when the properties window applies a hotkey change. OBS's Save Replay hotkey, which the properties window's Save Replay Buffer row edits, stays in the profile config, per profile (`[Hotkeys] OBSBasic.SaveReplayBuffer` on OBS 33, `[Hotkeys] ReplayBuffer` on OBS 32).
- `PluginProperties` stores everything the properties window edits in `properties.json` under the module config path: save buttons (1 to 12, each `{seconds, label}`, schema version 2), the `in_memory_clips` and `custom_filenames` toggles, the media source clips load into (`clip_source_uuid`, `clip_source_name`), the `filename_template` and `title_fallback`, the `check_updates_at_startup` toggle and the version the startup dialog is hidden for (`hidden_update`), and the window size the user last left it at (`properties_window_width`/`height`, absent while it is the 820×600 default). When `properties.json` doesn't exist, it reads the old `save_button_settings.json` and leaves that file in place. Slot limits and starting durations are `Config::MAX_SAVE_BUTTON_COUNT`, `DEFAULT_SAVE_BUTTON_COUNT` and `SAVE_BUTTON_DEFAULTS`.
- The version on the Updates and About pages is the `PLUGIN_VERSION` compile definition, set in `CMakeLists.txt` from `buildspec.json`.

## Build and localization
- Build system follows the [obs-plugintemplate](https://github.com/obsproject/obs-plugintemplate) pattern.
- Plugin metadata (name, version, author) and dependency versions are in `buildspec.json`.
- `CMakePresets.json` defines `windows-x64`, `macos` (universal) and `ubuntu-x86_64` configure/build presets, each with a `-ci` variant that treats warnings as errors.
- On Windows and macOS, dependencies (OBS source, prebuilt obs-deps with FFmpeg, Qt6) are auto-downloaded into `.deps/` at configure time, and OBS (libobs + obs-frontend-api) is built from source during configure.
- On Linux, as in the template, nothing is downloaded: the build uses system packages, OBS Studio from `ppa:obsproject/obs-studio` (its libobs and obs-frontend-api CMake packages), Qt6, FFmpeg and libcurl, which `.github/scripts/utils.zsh/setup_ubuntu` installs with apt. `buildspec.json` has no Linux hashes, and the plugin is built against whatever OBS version the PPA carries. The `.deb` requires that OBS's major.minor version or later, and configure warns when the OBS is not in `buildspec.json`'s `dependencies.obs-studio.linuxSupported` list, because `ClipWriter` mirrors that version's `ffmpeg-mux`.
- FFmpeg (avformat, avcodec, avutil) comes from the prebuilt obs-deps archive on Windows and macOS, and from Ubuntu's own packages on Linux (FFmpeg 6.1 on 24.04 and 8.0 on 26.04, the build OBS from the PPA links).
- libcurl (update check and download) is the macOS SDK's on macOS, obs-deps' on Windows and the system's on Linux, the same library OBS links.
- CMake modules live in `cmake/common/` (cross-platform), `cmake/windows/` (MSVC-specific), `cmake/macos/` (Xcode/macOS-specific) and `cmake/linux/` (GCC flags, install rules, CPack; copied from the template).
- Windows DLL embeds VERSIONINFO via `cmake/windows/resources/resource.rc.in`.
- macOS builds produce a `.plugin` bundle; packaging uses `pkgbuild`/`productbuild` to produce a `.pkg` installer.
- Linux builds produce `replay-buffer-pro.so`, installed to `lib/x86_64-linux-gnu/obs-plugins/` with data in `share/obs/obs-plugins/replay-buffer-pro/`. CPack (`cmake/linux/defaults.cmake`) packages a `.deb` per Ubuntu release (24.04 and 26.04), its `-dbgsym.ddeb` and a source `.tar.xz` through `.github/scripts/package-ubuntu --package`. The `.deb` only works with OBS installed from apt; Flatpak OBS can't load it, so Flatpak OBS gets the plugin as a Flatpak extension, shipped as a `.flatpak` bundle built from that source `.tar.xz` (`tools/flatpak/`).
- Post-build rundir at `build_x64/rundir/<config>/` (Windows), `build_macos/rundir/<config>/` (macOS) or `build_x86_64/rundir/<config>/` (Linux) for quick testing.
- `prepare_release` custom CMake target creates a Windows zip package (Windows only; macOS packaging is handled by the CI `package-macos` script).
- GitHub Actions CI: builds on push/PR for Windows, macOS and Ubuntu 24.04 and 26.04 x86_64, creates draft releases on semver tag push with the Windows `.zip`, macOS `.pkg`, Ubuntu 24.04 and 26.04 `.deb`s and their `-dbgsym.ddeb`s, the `.flatpak` bundle, and the source `.tar.xz`. The Ubuntu jobs cache ccache in `.ccache/`, and the `flatpak-build` job builds the bundle from the 26.04 Ubuntu job's source `.tar.xz` artifact. Pushes and PRs that only change the website (`site/**`, `pages.yaml`, `site-check.yaml`), Markdown files, `docs/**`, `.agents/**`, `.claude/**`, `skills-lock.json`, the test desktop in `tools/linux-desktop/**` or the OBS tests (`tests/obs/**`, `obs-test.yaml`) skip the build (`paths-ignore` in `push.yaml` and `pr-pull.yaml`); tag pushes always build, because GitHub ignores path filters for tags.
- OBS tests: `obs-test.yaml` builds the Windows and Ubuntu release packages and drives them in real OBS (on Windows the version in `buildspec.json` and the newest, on Ubuntu 24.04 and 26.04 the PPA's) on pull requests from `release/` branches into `main` and on **Run workflow**. They click by the visible English names of the plugin's controls and read its log lines (`TRIM VERDICT`, `UPDATE`), so change `tests/obs/` with them. What differs per system is in `machine_windows.py` and `machine_linux.py`. No GPU there, so games and hardware encoders stay untested. See `tests/obs/README.md`.
- Releases: the `release` skill (`.agents/skills/release/`, `/release`) cuts one end to end from a develop commit: a `release/X.Y.Z` PR into `main`, a fast-forward of `main` and `develop` to its head commit (no merge commits), a tag on that commit, and notes on the draft release CI creates. Its `references/writing-style.md` is the house style for release notes and changelog entries.
- Flatpak: `tools/flatpak/build-bundle.sh` builds `replay-buffer-pro-X.Y.Z-x86_64.flatpak` from a source `.tar.xz` (never a git checkout) with flatpak-builder and `flatpak build-bundle --runtime`; users install it with `flatpak install --user`. The extension builds against Flatpak OBS's own libobs, Qt and FFmpeg (and the SDK's libcurl) with the `ubuntu-x86_64` preset and `-DCMAKE_INSTALL_LIBDIR=lib`, under `org.freedesktop.Sdk` matching Flatpak OBS's runtime (and the CI image's `freedesktop-XX.08` tag). The manifest is also ready for a later Flathub submission (`tools/flatpak/README.md`).
- macOS CI uses Xcode's built-in compilation cache (CAS), not ccache — a ccache compiler-wrapper triggers a "conflicting deployment targets" error under Xcode 26.
- Locale strings in `data/locale/en-US.ini` accessed with `obs_module_text(...)`.
- C++ source code is fully cross-platform — no platform `#ifdef` guards required; all OS interactions go through OBS APIs and FFmpeg.

### Build commands (Windows)
```bash
cmake --preset windows-x64          # Configure (downloads deps on first run)
cmake --build --preset windows-x64  # Build
cmake --install build_x64 --config RelWithDebInfo  # Install
```

### Build commands (macOS)
```bash
cmake --preset macos                 # Configure (downloads deps on first run; requires Xcode 26.5+)
cmake --build --preset macos         # Build
cmake --install build_macos --config RelWithDebInfo  # Install to ~/Library/Application Support/obs-studio/plugins/
```

### Build commands (Linux)
```bash
.github/scripts/build-ubuntu        # Install apt dependencies (sudo), configure, build, stage into release/<config>/
.github/scripts/package-ubuntu --package  # .deb, -dbgsym.ddeb and source .tar.xz in release/
cmake --preset ubuntu-x86_64        # Or configure directly once dependencies are installed
cmake --build --preset ubuntu-x86_64
sudo cmake --install build_x86_64
```
Without a Linux machine, `tools/linux-desktop/run.sh deb` builds the `.deb` in Docker and `run.sh up` runs it in OBS on an Ubuntu desktop opened in the browser (`tools/linux-desktop/README.md`); `UBUNTU=24.04` selects the 24.04 desktop. Its OBS settings, logs and recordings are in `build_linux-desktop-<release>/`.

`tools/flatpak/run.sh tarball` makes the source `.tar.xz` from `HEAD` as CI does, `run.sh build [tarball]` builds the `.flatpak` from it in Docker, and `run.sh up` installs that bundle into Flatpak OBS on a desktop in the browser (settings, logs and recordings in `build_flatpak/`). See `tools/flatpak/README.md`.

### Website build
`site/` is a separate Node project (Astro, Node 24 per `site/.nvmrc`). CMake, packaging and the plugin CI never read it; `.github/workflows/pages.yaml` builds and deploys it from `main`, and `site-check.yaml` builds it on pull requests.
```bash
cd site
npm ci              # Install pinned dependencies
npm run dev         # Dev server at http://localhost:4321/
npm run check       # Type-check .astro and .ts files
npm run build       # Static output in site/dist/
```
`overrides` in `site/package.json` hold patched versions of packages that Astro (through svgo) and vgpu still pin to vulnerable ones. Remove each one when its parent package requires a patched version itself.

## Not present
- No custom OBS sources, filters, or outputs are registered. The only external API the plugin registers is the optional obs-websocket vendor request above; without obs-websocket it logs a warning and the dock still works. The plugin uses OBS frontend replay buffer APIs to save, and connects directly to the replay buffer output's `saved` signal and `get_last_replay` proc to learn when and where each file was written. In-memory clips also register a packet callback on that output (`obs_output_add_packet_callback`, OBS 31+).
- No network access unless the user asks for it. The plugin's only requests are the update check, when the user clicks its button or, once they turn on "Check for updates when OBS starts", each time OBS starts, and the update download, only on a click. `site/src/content/pages/privacy.md` and the option's own description say so; keep them in step.

## Commits and pull requests
- Don't credit an AI agent in git: no agent `Co-Authored-By` or session-link lines in commit messages, and no "Generated with" line or session link in pull request descriptions. `.claude/settings.json` turns these off for Claude Code (`attribution`), but project cloud threads may not read that file, so follow this rule there too.

## Documentation upkeep
- Developer documentation is in `docs/`. `README.md` is a short front page that links to the website and `docs/`; don't add install, usage, version or build details to it. Its demo video is a GitHub upload, because GitHub only plays videos uploaded through its website.
- Project website source lives in `site/` and should be updated when relevant. Follow `.agents/rules/website-style.md` when adding or changing anything under it.
- The homepage is `site/src/pages/index.astro`, the changelog is `site/src/pages/changelog.astro` and the not-found page is `site/src/pages/404.astro`. The other subpages are Markdown files in `site/src/content/pages/`: `usage.md`, `obs-websocket.md`, `custom-filenames.md` and `troubleshooting.md` (the reference pages above; keep each subject's full answer on its one page and link to it from the others; anchors that a page already has must keep working; `usage.md` keeps short `#custom-filenames`, `#obs-websocket` and `#duration-formats` sections because existing links point there), `obs-replay-buffer-guide.md`, `compare.md`, `integrations.md` and `privacy.md` (website analytics and cookie consent; update it when the site adds or drops a tracking tool), rendered by `site/src/pages/[slug].astro`. Subpages use `SubpageLayout`; the six docs pages (`DOCS_GROUPS` in `site/src/data/site.ts`) get a sidebar, "On this page" and previous and next links from `DocsShell`, and the header's and footer's Docs link opens the first, `usage`. The shared head, header, closing CTA and footer live in `site/src/layouts/` and `site/src/components/`. The favicon and social image are in `site/public/`, rendered from `site/og/`. The hero's animated halftone flare is a WebGPU shader rendered with vgpu (`site/src/components/HeroField.astro`, `site/src/scripts/hero-field.ts` and `.wgsl`, `hero-dots.wgsl`, `hero-common.wgsl`); its release button is glass (`site/src/components/ReleasePill.astro`, `site/src/scripts/release-pill.ts` and `.wgsl`, `release-pill-clouds.wgsl`, `release-pill-light.wgsl`, `release-pill-shape.wgsl`), sharing the hero's GPU device (`hero-gpu.ts`) and fading in with its field (`hero-reveal.ts`); the footer's glass wordmark, over the same particles (`site/src/scripts/halftone.wgsl`), is a second one (`site/src/components/StageWordmark.astro`, `site/src/scripts/stage-wordmark.ts` and `.wgsl`, `stage-clouds.wgsl`, `stage-light.wgsl`, `stage-letters.wgsl`, `glyph-sdf.ts` and its worker), whose glass, lamp and rays (`glass.wgsl`) the release button shares. The `vgpu` skill in `.agents/skills/` covers its API. Markup primitives (`Section`, `Surface`, `Card`, `DataTable`, `ExternalLink` and others) are in `site/src/components/ui/`, icons are SVG files in `site/src/icons/`, and shared URLs and nav links are constants in `site/src/data/site.ts`. Styles are scoped to their components, with `site/src/styles/global.css` for tokens and shared classes, and client scripts are bundled `<script>` tags in their components (shared code in `site/src/scripts/`). `.agents/rules/website-style.md` covers all of this.
- Each subpage's Markdown twin is built from its source, never hand-written: `site/src/pages/[slug].md.ts` serves `site/src/content/pages/<slug>.md` as `<slug>.md`, and `site/src/content/changelog.md` is the changelog's single source, rendered into the page and served as `changelog.md`. Add a `## x.y.z (YYYY-MM-DD)` section to it with each release.
- The homepage FAQ is the `faq` array in the frontmatter of `index.astro`, which renders both the visible `#faq` list and the `FAQPage` JSON-LD (answers with tags stripped). Edit it there only. Keep it to short questions people ask before installing.
- `site/src/content/llms.txt` is a short index: a summary, the main limits, and a described link to each page's Markdown twin. Don't copy page content into it.
- A new page needs its Markdown file in `site/src/content/pages/`, a `PAGES` entry in `site/src/data/site.ts` (adds it to the mobile menu, breadcrumbs and `sitemap.xml`), its slug in `DOCS_GROUPS` there if it is documentation (docs sidebar), and a link in `site/src/content/llms.txt`.
- The build fills in the version from `buildspec.json` (homepage, `llms.txt`) and dates from git history (`sitemap.xml`, `llms.txt`). Don't hand-edit them; `llms.txt` keeps `{{RELEASE_DATE}}` and `{{VERSION}}` placeholders and CRLF line endings.
- See `.agents/rules/keep-docs-updated.md` for the rule on keeping `README.md`, `docs/`, `site/`, and this file in sync with project changes.
- Agent rules and skills live in `.agents/rules/` and `.agents/skills/` so any agent tool can read them. `.claude/rules` is a symlink to `.agents/rules` for Claude Code, and each skill in `.claude/skills/` is a symlink to its folder under `.agents/skills/` (Claude Code documents per-skill links, not a linked `skills` folder). Edit the files under `.agents/`, and add a `.claude/skills/<name>` link when you add a skill.
