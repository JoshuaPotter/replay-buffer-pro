---
title: "Replay Buffer Pro Troubleshooting: Untrimmed, Short or Missing Clips"
description: "Fix Replay Buffer Pro problems in OBS Studio: the dock is missing, clips are not trimmed or too short, hotkeys fail in games, and what each log reason means."
headline: "Troubleshooting"
lead: "Find your symptom below. For a problem with one clip, start with its TRIM VERDICT line in the OBS log."
schemaType: "TechArticle"
datePublished: "2026-12-25"
---

## Replay Buffer Pro is missing from the Docks menu {#not-loading}

OBS did not load the plugin. Check that the file is where OBS looks for it, then restart OBS.

| System | What to check |
| --- | --- |
| Windows | `replay-buffer-pro.dll` is in `C:\ProgramData\obs-studio\plugins\replay-buffer-pro\bin\64bit\` |
| macOS | `~/Library/Application Support/obs-studio/plugins/replay-buffer-pro.plugin` exists |
| Linux, Flatpak OBS | `flatpak info com.obsproject.Studio.Plugin.ReplayBufferPro` finds the plugin |
| Ubuntu, `.deb` | `/usr/lib/x86_64-linux-gnu/obs-plugins/replay-buffer-pro.so` exists, and OBS came from apt, not Flathub |

- **OBS is too old.** The plugin needs OBS Studio 33.0.1 or later, or 32.2 or later on Ubuntu 24.04. Check **Help → About**.
- **Flatpak OBS was updated.** Install the latest release's `.flatpak` again. Each one is built for the Flatpak OBS of its release.
- **None of these.** Search the OBS log for `replay-buffer-pro` to see why it failed to load.

## OBS has no Start Replay Buffer button {#no-start-button}

Tick **Enable Replay Buffer** in OBS **Settings → Output**. OBS hides the button until the replay buffer is enabled. See [before you start](https://joshuapotter.github.io/replay-buffer-pro/usage/#before-you-start).

## A save button is disabled {#disabled-button}

The buffer is shorter than that button's duration. Stop the replay buffer, raise **Maximum Replay Buffer Length** in the dock, and start it again.

## The buffer length can't be changed {#locked-length}

The replay buffer is running. Stop it in OBS's **Controls** dock, change the length, then start it again.

## A clip is shorter than its button {#short-clip}

The buffer held less footage than you asked for. Either it had not filled yet, or OBS reached **Maximum Memory**, which is 512 MB by default. [Raise the limit](https://joshuapotter.github.io/replay-buffer-pro/usage/#maximum-memory) to keep longer clips.

## A clip is longer than its button {#long-clip}

A clip starts on a keyframe, so it can run longer by up to one keyframe interval. Set the **Keyframe Interval** in OBS's encoder settings to 1 or 2 seconds. See [clip length](https://joshuapotter.github.io/replay-buffer-pro/usage/#clip-length).

## Hotkeys don't work in a game {#hotkeys-in-games}

The key press is not reaching OBS.

- **macOS.** Grant OBS the **Accessibility** permission under **OBS Studio → Review App Permissions**. OBS needs it to see keys while another app is in front.
- **Linux with Wayland.** Apps generally can't read keys while another window has focus. Use an X11 session, or [save over obs-websocket](https://joshuapotter.github.io/replay-buffer-pro/obs-websocket/).
- **A Stream Deck that sends the hotkey.** Check that it sends the same keys you set in **Replay Buffer Pro Properties**.

## A clip wasn't trimmed or wasn't saved {#trim-verdict}

Every save writes one `TRIM VERDICT` line to the OBS log. Open **Help → Log Files → Show Log Files**, search for `TRIM VERDICT`, find the line for your clip and look up its `reason`.

| Log says | What happened | What to do |
| --- | --- | --- |
| `skipped reason=no-pending-request` | The save came from outside the plugin, such as OBS's Save Replay hotkey, the tray menu, or the official Stream Deck plugin's Save Replay Buffer action. The full buffer was saved. | Use one of the plugin's own buttons, hotkeys or `SaveClip` requests. |
| `skipped reason=save-full-buffer` | You clicked **Save Replay Buffer**, which is never trimmed. | Nothing. |
| `skipped reason=encoder-paused` | Recording was paused. OBS does not save replays then, so nothing was saved. | Resume recording and save again. |
| `skipped reason=replay-buffer-stopped` | The replay buffer stopped before OBS started writing the clip. | Start the buffer. Wait for a save to finish before you stop it. |
| `failed reason=window-not-in-buffer` | The save waited for an earlier one to finish writing. By then the buffer held nothing from before your press. | Use a longer buffer or faster storage. |
| `failed reason=output-too-long` | The encoder's keyframes are too far apart for that clip length. | Set **Keyframe Interval** in OBS's encoder settings to 2 seconds. |
| `failed reason=open-input-failed` | Another program had the file open. | Turn off **Settings → Advanced → Automatically remux to mp4**. Exclude the folder from antivirus scans and cloud sync. |
| Any other `failed reason=…` | The clip could not be written. | Check free disk space and write permission for the folder. |

A failed trim keeps the full-length file. A line with `mode=memory` is a clip [written from memory](https://joshuapotter.github.io/replay-buffer-pro/usage/#in-memory-clips), which has no full-length file to fall back on. `end_offset=` shows how long a save waited behind an earlier one.

## Clips are missing after quitting OBS {#quit}

OBS closed before the plugin reached them. Clips waiting to be trimmed stay on disk at full length. Clips waiting to be written from memory are lost. [Wait for the status bar message](https://joshuapotter.github.io/replay-buffer-pro/usage/#quit) before you quit.

## Report a problem {#report}

[Open an issue on GitHub](https://github.com/JoshuaPotter/replay-buffer-pro/issues) with your operating system, OBS version, plugin version, the clip's `TRIM VERDICT` line and your OBS log (**Help → Log Files → Upload Current Log File**).
