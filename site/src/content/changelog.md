# Replay Buffer Pro changelog

What changed in each release of Replay Buffer Pro. Full release notes and downloads: https://github.com/JoshuaPotter/replay-buffer-pro/releases

## 1.14.0 (2026-12-30)

Update the plugin from its settings on Windows and macOS.

- **Update without leaving OBS.** The new Updates page downloads and installs a new release when you click Update, and it loads the next time OBS starts. On Linux it gives you the command to run. It never checks on its own. 1.13.0 and older can't update themselves, so install 1.14.0 by hand this once.
- **See what changed first.** The Updates page lists the changes in each release since yours.
- **Faster saves.** Clips are ready slightly sooner after you save, most noticeably in MKV.
- **Cleaner settings.** Messages are plain text under each setting instead of boxes, and gray text is easier to read in every OBS theme.
- **Simpler About page.** It now has links to the usage guide, issue reports and GitHub.
- **`Add _trimmed` button removed.** To keep that ending on custom filenames, type `_trimmed` at the end of the format.

## 1.13.0 (2026-12-26)

Load each clip into a media source for instant replays, and an overhauled settings panel.

- **Instant replays.** Pick a Media Source or VLC Video Source on the new Instant Replay page of the properties window, and each finished clip loads into it, whatever its length. You switch to the replay scene yourself. A new clip replaces the last one at once, even if it is on air. Saving the full replay buffer doesn't load it. Off by default.
- **Overhauled settings panel.** The properties window now has Save Buttons, Save Method, Filenames, Instant Replay and About pages. Custom filenames and writing clips straight from memory moved there from the Experimental page. Your current settings carry over.
- **See a clip's name before you save it.** The Filenames page previews the name a clip saved now would get. Buttons insert tokens into the format, and a warning appears when a token is in the wrong case or has nothing to show.
- **In-memory clip check.** The Save Method page tells you if your recording format supports in-memory clips.

## 1.12.0 (2026-12-24)

Name clips with your own filename format, and write HDR clips straight from memory.

- **Custom filenames.** A new option on the Experimental page of the properties window names clips with a format instead of adding `_trimmed`, such as `%TITLE %CCYY-%MM-%DD %hh-%mm-%ss`. Tokens cover the window title and program (Windows only), the capture source, the scene, and the date and time. Off by default. If another tool looks for `_trimmed` files, leave it off.
- **HDR clips from memory.** Write clips straight from memory now works with Rec. 2100 PQ and HLG. Before, HDR saves wrote the whole buffer to disk and trimmed it.

## 1.11.0 (2026-11-14)

Linux builds for Ubuntu and Flatpak OBS, and a move to OBS Studio 33.

- **Fixed the Save Replay Buffer hotkey row on OBS 33.** On OBS 33, the Save Replay Buffer row in the properties window showed no key, and a key set there went to a setting OBS 33 no longer reads. The row now shows and changes OBS 33's Save Replay hotkey.
- **Linux packages for Ubuntu.** Each release includes a `.deb` for Ubuntu 24.04 and one for Ubuntu 26.04 (x86_64), for OBS Studio installed from `ppa:obsproject/obs-studio`.
- **Flatpak bundle for Flatpak OBS.** A `.flatpak` bundle installs the plugin into the Flatpak version of OBS Studio from Flathub on any x86_64 Linux. When Flatpak OBS moves to a new runtime, install the latest release's bundle again.
- **New minimum OBS version: 33.0.1.** The Windows and macOS builds do not load on older OBS Studio versions. The Ubuntu 24.04 package needs OBS 32.2 or later. Stay on 1.10.0 if you are not ready to update OBS.

## 1.10.0 (2026-10-27)

An experimental option to write clips straight from memory, and up to 12 save buttons.

- **Write clips straight from memory (experimental).** With this option on, each clip is written from the replay buffer's memory, so only the clip reaches the disk instead of the whole buffer followed by a trimmed copy. It works with MKV, MP4 and MOV recordings using H.264, HEVC or AV1 video and AAC or Opus audio, in SDR. Other formats still save through OBS and are trimmed as before. Off by default.
- **Up to 12 save buttons.** The dock can show up to 12 save buttons, up from 6. Set each button's duration, an optional label and its hotkey in the new properties window. Your current buttons carry over.
- **Properties window.** A window for managing the plugin, opened from the gear button at the bottom of the dock or Tools → Replay Buffer Pro Properties. It replaces the dock's Customize button.
- **Check for updates.** The About page of the properties window asks GitHub for the latest release when you click the button. It is the plugin's only network request.
- **Fixed status messages not appearing in OBS's status bar.** The message shown after each save now correctly appears in OBS's status bar.

## 1.9.0 (2026-10-20)

Write clip durations the way your tools show them.

- **Flexible durations for `SaveClip`.** A new `duration` field accepts seconds (`120` or `"120"`), clock times (`"5:22"`, `"1:05:00"`) or units (`"90s"`, `"1.5h"`, `"1h30m"`). Fractions round to the nearest second, so timer output like `"5:22.6"` can be sent as is. `durationSeconds` works as before.
- **See how your duration was read.** Accepted responses include `requestedSeconds`, so a client can check the parsed value even when the save is clamped to the buffer.

## 1.8.1 (2026-10-06)

A fix for a rare obs-websocket deadlock.

- **No more freeze when restarting obs-websocket.** Changing obs-websocket settings while a `SaveClip` request was in flight could hang OBS. The request now waits at most 2 seconds, then answers `timeout` and is dropped without saving anything.

## 1.8.0 (2026-10-04)

Save clips from other apps through obs-websocket.

- **Save clips from other apps.** obs-websocket clients can save a clip of any whole-second length from 1 second to 6 hours with `CallVendorRequest`, using vendor `replay-buffer-pro`, request `SaveClip`, and data `{"durationSeconds": 120}`. Clips go through the same save-and-trim path as the dock buttons.
- **Longer than the buffer.** If a request asks for more than the buffer holds, the whole buffer is saved and the response includes `"clamped": true`.

## 1.7.0 (2026-09-25)

More reliable trimming on slow storage, and clips that end when you press save.

- **Reliable trimming on slow storage.** Clips are no longer left untrimmed when OBS takes longer than 30 seconds to write the file. Each save is matched to a file the way OBS produces them, with no time limit on writes.
- **Clips end when you press save.** A save pressed while OBS is still writing an earlier clip waits for that write, then is trimmed to end at the moment you pressed it. Time with recording paused is excluded.
- **Dropped saves are refused up front.** When the replay buffer is off or recording is paused, the save is refused and logged right away.
- **Saves from outside the plugin are left alone.** Files saved with OBS's own Save Replay hotkey, the tray menu, or obs-websocket are never mistaken for plugin clips.
- **Clearer logs.** New `TRIM VERDICT` reasons and `SAVE STATE` lines explain what happened to every save.

## 1.6.0 (2026-08-11)

Trimming reliability fixes and a dock that looks more like a native OBS dock.

- **Reliable replay trimming.** Saves are matched through an expiring request queue instead of a single slot, so overlapping saves or dropped requests can no longer apply the wrong trim duration or skip trimming. Fixed a keyframe cut-point bug that could collapse a trim to the full buffer length while still logging success. Trims are committed through a verified temporary file.
- **Improved trim logging.** A `TRIM VERDICT` line is logged for every save, so a bad clip can be diagnosed from the OBS log alone.
- **Dock refresh.** The dock sits in a padded, bordered frame matching built-in OBS docks, and the buffer length slider is replaced by a spinbox.
- **Smaller Windows download.** Debug symbols are no longer included in the release ZIP.

## 1.5.1 (2026-07-23)

Compatibility fix for OBS Studio 32.2.0.

- **Rebuilt against OBS Studio 32.2.0 and FFmpeg 8.** Version 1.5.0 failed to load on OBS Studio 32.2.0 because it linked against FFmpeg libraries that OBS no longer ships.
- **New minimum OBS version: 32.2.0.** This build does not load on older OBS Studio versions. Stay on 1.5.0 if you are not ready to update OBS.

## 1.5.0 (2026-06-28)

macOS support and a new Windows install location.

- **macOS support.** A universal binary for Apple Silicon and Intel, distributed as a `.pkg` installer.
- **Clearer hotkey labels.** Save-clip hotkeys are prefixed with the plugin name, for example `Replay Buffer Pro: Save 30 Seconds`.
- **Windows install path changed** to `C:\ProgramData\obs-studio\plugins\replay-buffer-pro\`. Delete the old DLL from `C:\Program Files\obs-studio\obs-plugins\64bit\` before installing, or OBS loads two copies of the plugin.

## 1.4.0 (2026-02-28)

Customizable save button durations.

- **Customizable save buttons.** Set each save button to the duration you want.

## 1.3.0 (2026-02-06)

Multi-track output support and a smaller download.

- **Multi-track output support.**
- **Smaller plugin.** The bundled FFmpeg dependency was removed.
- **Asynchronous trimming** and a fix for corrupted frames.

## 1.2.0 (2025-10-10)

Fixes a crash on OBS 32.0.x.

- **Crash fix.** Removed the deprecated `obs_frontend_add_dock` call that crashed the plugin on OBS 32.0.x.

## 1.1.0 (2025-03-17)

Interface polish.

- Added ticks under the replay buffer length slider for quickly setting precise values.
- Improved the Save Clips buttons and the buffer length input field.
- Adjusted labels.

## 1.0.0 (2025-03-06)

Initial release.

- First public release of Replay Buffer Pro.
