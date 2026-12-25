---
title: "How to Use Replay Buffer Pro"
description: "Set up the OBS replay buffer, save clips from the dock, hotkeys or other apps, and find your files. Includes memory limits, clip length and other tradeoffs."
headline: "How to use Replay Buffer Pro"
lead: "Turn on the OBS replay buffer, then save a clip of any length from the dock, a hotkey or another app."
schemaType: "TechArticle"
datePublished: "2026-10-06"
---

## What do I need before I save? {#before-you-start}

The OBS replay buffer must be turned on and running. Replay Buffer Pro does not capture footage; it trims what OBS saves from the buffer.

1. In OBS **Settings → Output**, tick **Enable Replay Buffer**. In **Advanced** output mode it is on the **Replay Buffer** tab. OBS shows no **Start Replay Buffer** button until this is on. OBS does not offer it with **Lossless Quality** in Simple mode, or with a recording type of **Custom Output (FFmpeg)**.
2. Set the buffer to the longest clip you will want, for example 10 minutes. A clip cannot be longer than the buffer.
3. If the same page shows **Maximum Memory**, raise it to fit that length. See [why a clip can be shorter than its button](https://joshuapotter.github.io/replay-buffer-pro/usage/#maximum-memory).
4. Click **Start Replay Buffer** in OBS's **Controls** dock. To start it with every stream, turn on **Settings → General → Automatically start replay buffer when streaming**.

Recording must not be paused when you save. OBS drops replay saves while recording is paused, so the plugin refuses the save up front and logs `encoder-paused`.

## Ways to save a clip {#ways-to-save}

The dock, hotkeys and obs-websocket all save a clip trimmed to the length you choose. Saves that come from outside the plugin stay at full length.

| Way to save | Best for | Trimmed |
| --- | --- | --- |
| [Dock buttons](https://joshuapotter.github.io/replay-buffer-pro/usage/#dock) | Saving while OBS is in front | Yes |
| [Hotkeys](https://joshuapotter.github.io/replay-buffer-pro/usage/#hotkeys) | Saving from inside a game | Yes |
| [obs-websocket](https://joshuapotter.github.io/replay-buffer-pro/obs-websocket/) | Stream Deck plugins, scripts and other apps | Yes |
| **Save Replay Buffer** button | Keeping the whole buffer | No |
| OBS's own Save Replay hotkey, tray menu or `SaveReplayBuffer` request | Saving without the plugin | No |

## How do I use the dock? {#dock}

Open **Docks → Replay Buffer Pro** in OBS Studio.

- **Maximum Replay Buffer Length** sets the buffer from 1 second to 6 hours. It is the same setting as in OBS **Settings → Output**, and is locked while the buffer is running. It does not change OBS's [**Maximum Memory**](https://joshuapotter.github.io/replay-buffer-pro/usage/#maximum-memory).
- **Save Clips** has a button for each length. A button is disabled when the buffer is shorter than its duration.
- **Save Replay Buffer** saves the whole buffer without trimming.
- **The gear button** opens **Replay Buffer Pro Properties**. **Tools → Replay Buffer Pro Properties** opens the same window.

## How do I change the save buttons? {#save-buttons}

Click the gear button at the bottom of the dock and use the **Save Buttons** page. The dock starts with 15 seconds, 30 seconds, 1 minute, 5 minutes, 15 minutes and 30 minutes.

1. Set **Number of buttons**, from 1 to 12.
2. Set each button's **Duration**, from 1 second to 6 hours.
3. Add a **Label** if you want one. It replaces **Last …** on the button and in the hotkey's name.
4. Click **Apply**.

The buttons are the same in every scene collection and profile. Removed buttons keep their hotkeys if you add them back.

## How do I save with hotkeys? {#hotkeys}

Each save button has its own hotkey.

1. Open **Replay Buffer Pro Properties** with the gear button at the bottom of the dock.
2. On the **Save Buttons** page, click a button's **Hotkey** field.
3. Press a key, a combination or a mouse side button. **Clear** removes it.
4. Click **Apply**, then close the window. Hotkeys are paused while it is open.

The same hotkeys are listed in OBS **Settings → Hotkeys** as **Replay Buffer Pro: Save 30 Seconds**, or with your label. Add a second key for a button there.

The **Save Replay Buffer hotkey** on the same page is OBS's own **Save Replay** hotkey. It saves the whole buffer untrimmed. OBS keeps it per profile, so changing it in either place changes both.

If a hotkey works in OBS but not in your game, the key press is not reaching OBS:

- **macOS.** OBS needs the **Accessibility** permission to see keys while another app is in front. Open **OBS Studio → Review App Permissions** and grant it. See [OBS's permissions guide](https://obsproject.com/kb/macos-permissions-guide).
- **Linux with Wayland.** Apps generally can't read keys while another window has focus, and that includes OBS. Use an X11 session, or send [`SaveClip` over obs-websocket](https://joshuapotter.github.io/replay-buffer-pro/obs-websocket/) from a tool that can.

## How do I save clips over obs-websocket? {#obs-websocket}

Send a `CallVendorRequest` with vendor `replay-buffer-pro`, request `SaveClip` and data such as `{"duration": "2:00"}`. It works from any obs-websocket v5 client, with Replay Buffer Pro 1.8.0 or later. See [save clips over obs-websocket](https://joshuapotter.github.io/replay-buffer-pro/obs-websocket/) for examples, responses and errors.

### Duration formats {#duration-formats}

`duration` takes seconds (`120`), clock times (`"5:22"`, `"1:05:00"`) or units (`"90s"`, `"1h30m"`), from 1 second to 6 hours. See [every accepted form](https://joshuapotter.github.io/replay-buffer-pro/obs-websocket/#duration-formats).

## Can I use a Stream Deck or other tools?

Yes, in two ways:

- **obs-websocket.** Use a tool that sends `SaveClip`, such as the [community Stream Deck plugin](https://joshuapotter.github.io/replay-buffer-pro/integrations/). It needs no hotkeys.
- **Hotkeys.** Have the Stream Deck send the key you set for a save button.

The official Stream Deck OBS Studio plugin's **Save Replay Buffer** action saves the full buffer without trimming, because it does not go through Replay Buffer Pro.

## Where do the clips go? {#where-clips-go}

Clips are saved in the same folder as OBS's replays, which is your recording folder in OBS **Settings → Output**. Each one is named after the replay with `_trimmed` added, such as `Replay 2026-08-14 21-04-33_trimmed.mkv`.

- **The `_trimmed` file is complete as soon as it appears.** It is written under a temporary `.rbp-partial` name first, then renamed.
- **The full-length original is deleted** once the clip is in place. If the trim fails, the original is kept.
- **Repeated names are numbered** `_trimmed_2`, `_trimmed_3` and so on.
- **Save Replay Buffer and saves from outside the plugin** keep OBS's name and full length.

## Can I choose how clips are named? {#custom-filenames}

Yes, with Replay Buffer Pro 1.12.0 or later. Turn on **Custom filenames** on the **Experimental** page of **Replay Buffer Pro Properties**, and set a format such as `%TITLE %CCYY-%MM-%DD %hh-%mm-%ss`. Window titles work on Windows only. See [custom clip filenames](https://joshuapotter.github.io/replay-buffer-pro/custom-filenames/) for every token and how it works with other tools.

## Why is my clip shorter than the button says? {#maximum-memory}

The buffer did not hold that much footage. There are two usual reasons:

- **The buffer has not filled yet.** One minute after you start it, it holds one minute.
- **OBS reached its memory limit.** With a quality-based recording setting, such as **High Quality** in Simple mode or a rate control other than CBR, ABR or VBR in Advanced mode, OBS also limits the buffer by size. The limit is **Maximum Memory** in **Settings → Output**, 512 MB by default. OBS drops the oldest footage once it is reached, whatever length you set.

At 40 Mbps, 512 MB holds a little under 2 minutes, so **Last 5 Minutes** saves a clip of under 2 minutes. The plugin reports it as saved, because it kept everything the buffer had. To estimate the memory you need in MB, multiply the bitrate in Mbps by the seconds you want and divide by 8. Ten minutes at 40 Mbps is about 3,000 MB. The buffer is held in RAM, so leave room for your game.

If **Settings → Output** shows no **Maximum Memory** field, OBS limits the buffer by length only.

## Why is my clip a little longer than the button says? {#clip-length}

A clip starts on the last keyframe at or before the point you asked for, because it is cut without re-encoding. It can run longer by up to one keyframe interval. For closer cuts, set the **Keyframe Interval** in OBS's encoder settings to 1 or 2 seconds. It never ends later than the moment you pressed save.

## Can I skip writing the whole buffer to disk? {#in-memory-clips}

Yes, as an experiment, with Replay Buffer Pro 1.10.0 or later. By default, OBS writes the whole buffer to disk, then the plugin writes the clip and deletes the full file. A 15-minute buffer at 40 Mbps is about 4.5 GB per save.

To write only the clip, turn on **Write clips straight from memory (experimental)** on the **Experimental** page of **Replay Buffer Pro Properties**. File names stay the same.

| Supported | Formats |
| --- | --- |
| Container | MKV, MP4, MOV |
| Video | H.264, HEVC, AV1 |
| Audio | AAC, Opus |
| Color | SDR, and HDR in Rec. 2100 PQ or HLG (1.12.0 or later) |

Other formats, and **Save Replay Buffer**, still save through OBS. So does a clip longer than the footage held in memory, for example right after you start the buffer or turn the option on.

The option is off by default because it has tradeoffs:

- **No fallback file.** If a clip from memory fails, there is no full-length file to recover it from. A failed trim keeps one.
- **Other tools may miss the clip.** OBS does not see these saves, so scripts and apps that react to OBS's replay-saved event are not told about them. That includes obs-websocket's `ReplayBufferSaved` event.
- **Quitting OBS can lose clips.** Clips still waiting to be written when OBS closes are not saved. Wait for the status bar message before you quit.
- **No automatic remux.** OBS's **Automatically remux to mp4** setting skips these clips.
- **A crash affects OBS.** OBS writes its own replays in a separate process, so a crash there loses only that save. A clip from memory is written inside OBS, so a crash while writing it closes OBS too.

Leave it off if you can't afford to lose a clip, or if another tool moves or processes your replays when OBS reports a save.

## What happens if I press save twice? {#save-twice}

A save pressed while OBS is still writing an earlier clip waits for that write to finish, then is trimmed so it ends at the moment you pressed it. Time with recording paused does not count. If the buffer no longer holds anything from before your press, the trim fails and the full-length file is kept.

Clips written from memory don't wait for each other. Each press saves its own clip, ending at the moment you pressed it.

## Can I quit OBS right after saving? {#quit}

Wait for the message in OBS's status bar first, such as **Replay Buffer Pro: saved last 30 Seconds**. When OBS closes, the plugin finishes the clip it is writing and drops the ones still waiting. A clip waiting to be trimmed stays on disk at full length. A clip waiting to be [written from memory](https://joshuapotter.github.io/replay-buffer-pro/usage/#in-memory-clips) is lost.

## Something isn't working {#help}

See [troubleshooting](https://joshuapotter.github.io/replay-buffer-pro/troubleshooting/) for missing docks, disabled buttons, untrimmed clips and what each log message means.
