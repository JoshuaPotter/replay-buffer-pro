# Utilities and Shared Infrastructure

This document covers shared utilities used across the plugin.

## OBS data RAII
- `OBSDataRAII` wraps `obs_data_t` and releases it in the destructor.
- It is a simple ownership wrapper used by settings and hotkey persistence.
- Copying is disabled to avoid double-free; move semantics are not implemented.

## Logging
- `Logger` provides `info`, `warning`, and `error` helpers.
- Each helper writes to OBS logs using `blog(...)` with the `[ReplayBufferPro]` prefix.
- Buffer size is fixed to 4096 chars per log call.

## Duration formatting
- `duration-format` formats localized duration labels (seconds/minutes/hours).
- Used for save button labels and hotkey descriptions.

## Update check
- `UpdateChecker` (`src/utils/update-checker.*`) fetches `https://api.github.com/repos/JoshuaPotter/replay-buffer-pro/releases/latest` on a worker thread, reads `tag_name`, and compares it with `PLUGIN_VERSION`. It runs only when `check()` is called (the Updates page's button, or the [startup check](#update-check-at-startup)) and emits `finished(...)` on the owner's thread.
- `compareVersions(...)` (`src/utils/version-compare.*`) compares dotted versions part by part, ignoring a leading `v`. It is pure C++ with unit tests in `tests/version-compare-test.cpp`. A build newer than the latest release counts as up to date.
- When there is an update, `Installation::detect()` (`src/utils/update-package.*`) works out how the plugin was installed from the path OBS loaded it from, and `UpdatePackage::find(...)` picks that installation's file from the release's `assets` by the end of its name. A file without GitHub's `sha256` digest is never used.
- For in-place updates it also reads the release's OBS version from `buildspec.json` at its tag (`raw.githubusercontent.com`). OBS refuses a plugin built for a later major.minor version, so such a release is reported as needing that OBS and not installed.
- What's new comes from `site/src/content/changelog.md` at the release's tag. `changelogBetween(...)` (`src/utils/changelog.*`, pure C++, tests in `tests/changelog-test.cpp`) picks the releases newer than this one by their `## X.Y.Z (YYYY-MM-DD)` headings. If it can't be read, the update is offered without it.
- Destroying the checker (closing the window, or OBS exiting during a startup check) aborts a request in flight through curl's progress callback and joins the thread, so the module never unloads with the worker still running.
- Logged `UPDATE CHECK: current=... latest=... update=yes|no`, or `UPDATE CHECK: failed reason=...`.
- `httpGet(...)` (`src/utils/http-get.*`) makes the requests, HTTPS only, redirects included. libcurl is the one OBS itself links: the system library on macOS, the obs-deps build on Windows. OBS ships Qt Network but no Qt TLS backend, so `QNetworkAccessManager` can't make HTTPS requests inside OBS.

## Update check at startup
`StartupUpdateCheck` (`src/plugin/startup-update-check.*`) makes one check per OBS start, after `OBS_FRONTEND_EVENT_FINISHED_LOADING`, and only with `check_updates_at_startup` on. It is off by default, and turning it on takes effect at the next start.
- A new version opens `UpdateDialog` (`src/ui/update-dialog.*`), which shows the same `NewVersionSection` as the Updates page, so it can install the update, or give the Linux command or download link, by itself.
- The dialog isn't modal. While a modal window is open, or OBS is streaming or recording, it waits and tries again every 5 seconds.
- **Not now**, Escape and the window's close button hide it until the next OBS start. **Hide until next version** stores the version in `hidden_update`, and the dialog stays away until the latest release is a different one. The Updates page ignores that.
- During an install the button says **Cancel**, because closing the dialog stops it.
- A failed check is only logged. A hidden version logs `UPDATE CHECK: not shown reason=hidden version=...`.
- `stop()` closes the dialog and ends the check on `OBS_FRONTEND_EVENT_EXIT`, before OBS starts to close.

## Update install
`UpdateInstaller` (`src/utils/update-installer.*`) installs an update on a worker thread, only when `install(...)` is called:
1. Downloads the package and compares it with GitHub's SHA-256. This catches a damaged or swapped file. It doesn't protect against someone who controls the GitHub repository.
2. Unpacks it into a temporary folder in the plugin's config folder, with the system's own `tar.exe` (Windows) or `pkgutil --expand-full` (macOS). Neither needs admin rights.
3. Puts the new files in place with `swapFiles(...)` (`src/utils/file-swap.*`), which only renames. Windows doesn't let a loaded DLL be overwritten or deleted, but lets it be renamed. On Windows each file is staged beside its target as `.rbp-new` and the current one becomes `.rbp-old`, the DLL last. On macOS the whole bundle is swapped, and the old one moves to `replaced.plugin` in the config folder.
4. If any rename fails, the ones already made are undone. `swapFiles(...)` is pure C++ with unit tests in `tests/file-swap-test.cpp`.

The new version loads when OBS restarts; the plugin never closes OBS. `pendingVersion()` remembers it until then. `removeLeftovers()` runs when the plugin loads and deletes the old files. Destroying the installer cancels anything before the swap. The startup dialog and the Updates page each have an installer, and only one can run at a time.

| Installation | Found by | Update |
| --- | --- | --- |
| Windows plugin folder | `replay-buffer-pro/bin/64bit/replay-buffer-pro.dll` | In place, from the `-windows-x64.zip` |
| macOS bundle | `replay-buffer-pro.plugin/Contents/MacOS/` | In place, from the `-macos-universal.pkg` |
| Ubuntu `.deb` | `/usr/lib/` on Ubuntu | A `wget` and `apt install` command to copy |
| Flatpak | `/.flatpak-info` | A `curl` and `flatpak install` command to copy |
| Anything else, or a symlinked plugin folder | | A link to the release page |

Released plugins depend on the names of the release files, `dependencies.obs-studio.version` in `buildspec.json`, and the folder layout inside the packages. Changing any of them breaks updating from the versions already out. Moving the changelog or changing its headings only drops What's new.

## Status bar messages
- `StatusReporter::showMessage(text, timeoutMs)` posts transient text to the OBS main window status bar.
- It reaches the bar through `obs_frontend_get_main_window()` and marshals onto the Qt main thread, so it is safe to call from the trim worker thread.
- It calls the bar's `showMessage` slot by name. OBS's `OBSBasicStatusBar` hides the non-virtual `QStatusBar::showMessage` with a slot that writes the label OBS displays; calling the base method through a `QStatusBar*` puts the text under OBS's status widget, where it never shows.
- It does nothing when the main window is unavailable, which is the case during shutdown.

## Video trimming (FFmpeg libavformat)
`VideoTrimmer::trimToWindow(...)` trims a saved replay file down to the N seconds ending a given offset before its end, using stream copy (no re-encoding). An offset of 0 keeps the last N seconds; a held save passes how much recorded time it was held, so its clip ends at the key press. It follows this sequence:
1. Open the input file, retrying with backoff while another process still holds it, and find stream info.
2. Determine total duration from container or stream durations.
3. Calculate the window: end at `totalDuration - endOffsetSeconds` and start at `max(0, end - durationSeconds)`. An end at or before 0 means the window is not in the file, and the trim fails with `window-not-in-buffer`.
4. Create output format context and mirror input streams.
5. Seek backwards to the start time and take the first key video packet as the cut point.
6. Copy packets from the cut point to the window's end. With an offset, each stream stops at its first packet past the end (DTS follows decode order, so the cut stays decodable), and reading stops once every stream has.
7. Rescale timestamps per stream so output starts at 0.
8. Write trailer and close contexts.

It returns a `TrimResult` carrying the source duration, requested start, actual cut point, window end (`endAt`) and packet count, which the caller uses both to verify the output and to build its log verdict.

### Cut point selection
- `AVSEEK_FLAG_BACKWARD` already lands on the closest keyframe at or before the target, so the first key packet after the seek is the cut point. If seeking is unavailable, the scan falls back to tracking the last keyframe at or before the target.
- Timestamps are compared as **DTS**, which is monotonic. Comparing PTS lets a reordered B-frame end the search early and move the cut back by a whole GOP.
- Because the cut only ever lands at or before the request, output is never shorter than asked and can be up to one GOP longer. Drift past `Config::TRIM_KEYFRAME_TOLERANCE_SECONDS` is logged as a warning.

### Timestamp handling
- All streams are rebased by the same offset so they stay in sync.
- Filtering on DTS keeps the shifted timestamps non-negative, since `DTS <= PTS` holds for every valid packet.
- A packet missing only one timestamp is passed through; the muxer infers the rest. Substituting PTS for a missing DTS reorders B-frames badly enough to fail the write.
- A packet missing both timestamps is stepped on from the previous packet in that stream rather than dropped, which would otherwise punch a hole in the clip.

### Stream setup details
- `setupOutputStreams(...)` copies codec parameters and metadata.
- Stream time bases are preserved.
- `codec_tag` is cleared to avoid container mismatch issues.

### Error handling
- Failures return a `TrimResult` with `success == false` and a short stable `reason` token, plus the libav error text in `detail`.
- If any step fails, the input and output contexts are closed and the partial output is left for the caller to delete.
- Copying zero packets is treated as a failure (`no-packets-written`) rather than writing a valid but empty file, which would otherwise cost the caller the original.

## Related code
- `src/utils/obs-utils.hpp`
- `src/utils/obs-utils.cpp`
- `src/utils/duration-format.hpp`
- `src/utils/duration-format.cpp`
- `src/utils/filename-format.hpp` (custom clip names, see [replay buffer flow](replay-buffer-flow.md#custom-filenames); `checkFilenameFormat(...)` picks the first warning for the Filenames page, wrong case before a token with nothing to show)
- `src/utils/filename-format.cpp`
- `src/utils/logger.hpp`
- `src/utils/status-reporter.hpp`
- `src/utils/status-reporter.cpp`
- `src/utils/video-trimmer.hpp`
- `src/utils/video-trimmer.cpp`
- `src/utils/libav-utils.hpp` (`avErrorString`, `closeOutput`, shared with `ClipWriter`)
