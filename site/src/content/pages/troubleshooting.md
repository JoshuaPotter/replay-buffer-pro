---
title: "Replay Buffer Pro Troubleshooting: Untrimmed, Short or Missing Clips"
description: "Fix Replay Buffer Pro problems in OBS Studio: the dock is missing, clips are not trimmed or too short, hotkeys fail in games, and what each log reason means."
headline: "Troubleshooting"
lead: "Find your symptom below. For a problem with one clip, start with its TRIM VERDICT line in the OBS log."
schemaType: "TechArticle"
datePublished: "2026-12-25"
---

## Replay Buffer Pro is missing from the Docks menu {#not-loading}

OBS did not load the plugin. First, check that it is installed where OBS looks for it, then restart OBS.

| System | What to check |
| --- | --- |
| Windows | `replay-buffer-pro.dll` is in `C:\ProgramData\obs-studio\plugins\replay-buffer-pro\bin\64bit\` |
| macOS | `~/Library/Application Support/obs-studio/plugins/replay-buffer-pro.plugin` exists |
| Linux, Flatpak OBS | `flatpak info com.obsproject.Studio.Plugin.ReplayBufferPro` finds the plugin |
| Ubuntu, `.deb` | `/usr/lib/x86_64-linux-gnu/obs-plugins/replay-buffer-pro.so` exists, and OBS came from apt, not Flathub |

If it is there, check these next:

- **OBS is too old.** The plugin needs OBS Studio 33.0.1 or later, or 32.2 or later on Ubuntu 24.04. Check **Help → About**.
- **Flatpak OBS was updated.** Install the latest release's `.flatpak` again. Each one is built for the Flatpak OBS of its release.
- **None of these.** Search the OBS log for `replay-buffer-pro` to see why it failed to load.

## OBS has no Start Replay Buffer button {#no-start-button}

Tick **Enable Replay Buffer** in OBS **Settings → Output**. OBS hides the button until the replay buffer is enabled.

If you can't tick it, change the recording settings. OBS does not offer the replay buffer with **Lossless Quality** in Simple mode, or with a recording type of **Custom Output (FFmpeg)**.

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

- **macOS.** Grant OBS the **Accessibility** permission under **OBS Studio → Review App Permissions**. OBS needs it to see keys while another app is in front. See [OBS's permissions guide](https://obsproject.com/kb/macos-permissions-guide).
- **Linux with Wayland.** Apps generally can't read keys while another window has focus, and that includes OBS. Use an X11 session, or [save over obs-websocket](https://joshuapotter.github.io/replay-buffer-pro/obs-websocket/).
- **A Stream Deck that sends the hotkey.** Check that it sends the same keys you set in **Replay Buffer Pro Properties**.

## A clip wasn't trimmed or wasn't saved {#trim-verdict}

Every save writes one `TRIM VERDICT` line to the OBS log, with the reason a clip wasn't trimmed or saved.

1. In OBS, open **Help → Log Files → Show Log Files** and open the newest log.
2. Search for `TRIM VERDICT` and find the line for your clip.
3. Look up its `reason` below.

*A failed trim keeps the full-length file.* A line with `mode=memory` is a clip [written from memory](https://joshuapotter.github.io/replay-buffer-pro/usage/#in-memory-clips), which has no full-length file to fall back on. `end_offset=` shows how long a save waited behind an earlier one.

### The log says skipped {#skipped}

The plugin did not try to trim this save.

| Reason | What happened | What to do |
| --- | --- | --- |
| `reason=no-pending-request` | The save came from outside the plugin, such as OBS's Save Replay hotkey, the tray menu, or the official Stream Deck plugin. The full buffer was saved. | Use the plugin's own buttons, hotkeys or `SaveClip` requests. |
| `reason=save-full-buffer` | You clicked **Save Replay Buffer**, which is never trimmed. | Nothing. |
| `reason=encoder-paused` | Recording was paused, so nothing was saved. | Resume recording and save again. |
| `reason=replay-buffer-stopped` | The buffer stopped before OBS started writing the clip. | Start the buffer. Wait for a save to finish before you stop it. |

### The log says failed {#failed}

The plugin tried to write the clip and could not.

| Reason | What happened | What to do |
| --- | --- | --- |
| `reason=window-not-in-buffer` | The save waited for an earlier one. By then the buffer held nothing from before your press. | Use a longer buffer or faster storage. |
| `reason=output-too-long` | The encoder's keyframes are too far apart for that clip length. | Set **Keyframe Interval** in OBS's encoder settings to 2 seconds. |
| `reason=open-input-failed` | Another program had the file open. | Turn off **Settings → Advanced → Automatically remux to mp4**. Exclude the folder from antivirus scans and cloud sync. |
| Any other reason | The clip could not be written. | Check free disk space and write permission for the folder. |

## Clips are missing after quitting OBS {#quit}

OBS closed before the plugin reached them.

- **Waiting to be trimmed.** The clip stays on disk at full length.
- **Waiting to be written from memory.** The clip is lost.

[Wait for the status bar message](https://joshuapotter.github.io/replay-buffer-pro/usage/#quit) before you quit.

## Report a problem {#report}

[Open an issue on GitHub](https://github.com/JoshuaPotter/replay-buffer-pro/issues) and include:

- Your operating system, OBS version and plugin version.
- The clip's `TRIM VERDICT` line.
- Your OBS log, from **Help → Log Files → Upload Current Log File**.
