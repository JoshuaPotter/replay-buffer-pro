---
title: "How to Use Replay Buffer Pro"
description: "Every way to save a clip with Replay Buffer Pro: the OBS dock, per-duration hotkeys, the Save Replay Buffer button, and the obs-websocket SaveClip request."
headline: "How to use Replay Buffer Pro"
lead: "Every way to save a clip, and what each one does."
schemaType: "TechArticle"
datePublished: "2026-10-06"
---

## Ways to save a clip

Replay Buffer Pro trims clips three ways: dock buttons, hotkeys, and an obs-websocket request. All three use the same save-and-trim path. Saves that come from outside the plugin are left at full length.

| Interface | Best for | Trimmed to your duration | Needs |
| --- | --- | --- | --- |
| Dock save buttons | Clicking a length while OBS is in front | Yes | Replay buffer running |
| Hotkeys | Clipping mid-game without leaving it | Yes | A hotkey for each save button, set in **Replay Buffer Pro Properties** or OBS **Settings → Hotkeys** |
| obs-websocket `SaveClip` | Scripts, Stream Deck plugins, and other apps | Yes, any length from 1 second to 6 hours | obs-websocket server turned on |
| Save Replay Buffer button | Keeping the whole buffer | No, saved at full buffer length | Replay buffer running |
| OBS's own Save Replay (hotkey, tray menu, `SaveReplayBuffer` request) | Nothing in this plugin; it is OBS's save | No, logged as `skipped reason=no-pending-request` | Replay buffer running |

## What do I need before I save?

The OBS replay buffer must be turned on and running. Replay Buffer Pro does not capture footage; it trims what OBS saves from the buffer.

1. In OBS **Settings → Output**, tick **Enable Replay Buffer**. In **Advanced** output mode it is on the **Replay Buffer** tab. OBS shows no **Start Replay Buffer** button until this is on. OBS does not offer it with **Lossless Quality** in Simple mode, or with a recording type of **Custom Output (FFmpeg)**.
2. Set the buffer to the longest clip you will want, for example 10 minutes. A clip cannot be longer than the buffer.
3. If the same page shows **Maximum Memory**, raise it to fit that length. See [why a clip can be shorter than its button](https://joshuapotter.github.io/replay-buffer-pro/usage/#maximum-memory).
4. Click **Start Replay Buffer** in OBS's **Controls** dock. To start it with every stream, turn on **Settings → General → Automatically start replay buffer when streaming**.

Recording must not be paused when you save. OBS drops replay saves while recording is paused, so the plugin refuses the save up front and logs `encoder-paused`.

## Why is my clip shorter than the button says? {#maximum-memory}

The buffer did not hold that much footage. There are two usual reasons:

- **The buffer has not filled yet.** One minute after you start it, it holds one minute.
- **OBS reached its memory limit.** With a quality-based recording setting, such as **High Quality** in Simple mode or a rate control other than CBR, ABR or VBR in Advanced mode, OBS also limits the buffer by size. The limit is **Maximum Memory** in **Settings → Output**, 512 MB by default. OBS drops the oldest footage once it is reached, whatever length you set.

At 40 Mbps, 512 MB holds a little under 2 minutes, so **Last 5 Minutes** saves a clip of under 2 minutes. The plugin reports it as saved, because it kept everything the buffer had. To estimate the memory you need in MB, multiply the bitrate in Mbps by the seconds you want and divide by 8. Ten minutes at 40 Mbps is about 3,000 MB. The buffer is held in RAM, so leave room for your game.

If **Settings → Output** shows no **Maximum Memory** field, OBS limits the buffer by length only.

## Why is my clip a little longer than the button says? {#clip-length}

A clip starts on the last keyframe at or before the point you asked for, because it is cut without re-encoding. It can run longer by up to one keyframe interval. For closer cuts, set the **Keyframe Interval** in OBS's encoder settings to 1 or 2 seconds. It never ends later than the moment you pressed save.

## How do I use the dock?

Open **Docks → Replay Buffer Pro** in OBS Studio. The dock has four parts.

- **Maximum Replay Buffer Length.** A numeric field from 1 second to 6 hours. It writes the same OBS profile setting as **Settings → Output**. It is disabled while the replay buffer is running, so stop the buffer to change it. It does not change OBS's [**Maximum Memory**](https://joshuapotter.github.io/replay-buffer-pro/usage/#maximum-memory).
- **Save Clips.** Six buttons by default, **Last 15 Seconds**, **Last 30 Seconds**, **Last 1 Minute**, **Last 5 Minutes**, **Last 15 Minutes** and **Last 30 Minutes**, and up to 12. A button is disabled when the buffer is shorter than its duration.
- **Save Replay Buffer.** Saves the whole buffer without trimming.
- **Properties (gear) button.** At the bottom of the dock. Opens **Replay Buffer Pro Properties** on its **Save Buttons** page. **Number of buttons** sets how many the dock shows, from 1 to 12. Each button can be any whole number of seconds from 1 to 21600, and can have a hotkey and a label. A label replaces the **Last …** text on the button and in its hotkey name; leave it empty to keep the duration. The buttons are shared across scene collections and profiles, and the hotkey names follow them. The **About** page shows the plugin version and links to this guide and the issue tracker. **Check for updates** asks GitHub for the latest release and says whether you have it, with a **Download** link when a newer version is out. **Tools → Replay Buffer Pro Properties** opens the same window.

## How do I save with hotkeys? {#hotkeys}

Each save button has its own hotkey. Set them on the **Save Buttons** page of **Replay Buffer Pro Properties** (the gear button at the bottom of the dock, or **Tools → Replay Buffer Pro Properties**): click a button's **Hotkey** field, press the key, combination or mouse side button, and click **Apply**. **Clear** removes it. Hotkeys are paused while the window is open, so pressing a key that is already bound does not save a clip.

The same hotkeys are in OBS **Settings → Hotkeys**, named after their durations, such as **Replay Buffer Pro: Save 30 Seconds**, or after their labels, such as **Replay Buffer Pro: Clip**. Lowering the button count removes the extra hotkeys from that list; raising it again brings them back with their keys. Both places change the same bindings. The properties window sets one key per button; add more for a button in OBS's Hotkeys page, and they stay unless you change that button's hotkey in the properties window. Bindings are stored in `hotkey_bindings.json` in the plugin's config folder.

The **Save Replay Buffer hotkey** on the same page is OBS's own **Save Replay** hotkey in **Settings → Hotkeys** (listed under Replay Buffer before OBS 33). Setting it in either place sets the same key. It saves the whole buffer untrimmed, like the dock's Save Replay Buffer button. OBS keeps it per profile.

If a hotkey works in OBS but not in your game, the key press is not reaching OBS:

- **macOS.** OBS needs the **Accessibility** permission to see keys while another app is in front. Open **OBS Studio → Review App Permissions** and grant it. See [OBS's permissions guide](https://obsproject.com/kb/macos-permissions-guide).
- **Linux with Wayland.** Apps generally can't read keys while another window has focus, and that includes OBS. Use an X11 session, or send [`SaveClip` over obs-websocket](https://joshuapotter.github.io/replay-buffer-pro/usage/#obs-websocket) from a tool that can.

## How do I save clips over obs-websocket? {#obs-websocket}

Turn on the server under **Tools → WebSocket Server Settings**, connect with any obs-websocket v5 client, and send a `CallVendorRequest` with vendor `replay-buffer-pro` and request `SaveClip`. It uses the same save-and-trim path as the dock buttons.

```json title="Request"
{
  "op": 6,
  "d": {
    "requestType": "CallVendorRequest",
    "requestId": "save-clip-1",
    "requestData": {
      "vendorName": "replay-buffer-pro",
      "requestType": "SaveClip",
      "requestData": { "duration": "2:00" }
    }
  }
}
```

With [obs-websocket-js](https://github.com/obs-websocket-community-projects/obs-websocket-js), the same call looks like this. The plugin's reply is the `responseData` field of the result.

```ts title="TypeScript"
import OBSWebSocket from 'obs-websocket-js';

const obs = new OBSWebSocket();
await obs.connect('ws://127.0.0.1:4455', 'your-password');

const { responseData: clip } = await obs.call('CallVendorRequest', {
  vendorName: 'replay-buffer-pro',
  requestType: 'SaveClip',
  requestData: { duration: '2:00' },
});

console.log(clip); // { accepted: true, durationSeconds: 120, requestedSeconds: 120, clamped: false }
```

## How do I write the duration? {#duration-formats}

Send `duration` as a number of seconds or as text in any of these forms. Case and surrounding spaces do not matter, and fractions are rounded to the nearest second.

| Form | Examples | Seconds |
| --- | --- | --- |
| Seconds | `120`, `"120"`, `"120.6"` | 120, 120, 121 |
| Minutes and seconds (`m:ss`) | `"5:22"`, `"5:22.6"`, `"90:00"` | 322, 323, 5400 |
| Hours, minutes and seconds (`h:mm:ss`) | `"1:05:00"` | 3900 |
| Units, largest first | `"90s"`, `"5m"`, `"1.5h"`, `"1h30m"`, `"5m 22s"`, `"2 min"` | 90, 300, 5400, 5400, 322, 120 |

- A time with one colon is always minutes and seconds, and one with two colons is hours, minutes and seconds. The parts after the first colon are two digits from `00` to `59`, so `5:2` is rejected rather than guessed.
- Units are `s`, `sec`, `secs`, `second`, `seconds`, `m`, `min`, `mins`, `minute`, `minutes`, `h`, `hr`, `hrs`, `hour` and `hours`. Each unit appears at most once.
- After rounding, the duration must be from 1 to 21600 seconds (6 hours), so `"0.4"` is rejected and `"0.5"` saves 1 second.
- Negative numbers, decimal commas (`5,5`), mixed forms (`1:30m`) and ISO 8601 durations (`PT5M`) are rejected.

The older `durationSeconds` field still works and accepts only a whole JSON number of seconds. Send `duration` or `durationSeconds`, not both.

The plugin answers with one of these results. Because it is an application-level result, the obs-websocket request itself still succeeds when `accepted` is `false`.

| Result | Meaning |
| --- | --- |
| `{"accepted": true, ...}` | The save started. `durationSeconds` is the length being saved and `requestedSeconds` is how the plugin read your duration. `clamped` is `true` when the buffer was shorter than requested. |
| `{"accepted": false, "error": "invalid-duration"}` | Neither or both duration fields were sent, the duration is not in a form above, or it is outside 1 to 21600 seconds. |
| `{"accepted": false, "error": "buffer-inactive"}` | The replay buffer is not running. |
| `{"accepted": false, "error": "save-refused"}` | OBS would drop the save, for example because recording is paused. |
| `{"accepted": false, "error": "unavailable"}` | OBS is shutting down. |
| `{"accepted": false, "error": "timeout"}` | OBS was busy and did not start the save within 2 seconds. Nothing was saved. |

A request longer than the buffer saves the whole buffer instead of failing, and the result has `"clamped": true`. The dock buttons refuse in that case instead.

Accepted means the save started, not that the file exists. The request returns without waiting for the file, and trimming runs in the background once OBS has written the replay. Wait for the `_trimmed` file described below. With [custom filenames](https://joshuapotter.github.io/replay-buffer-pro/usage/#custom-filenames) on, `_trimmed` is not added. If your tool takes any new file ending in `_trimmed`, end your filename format with it. If it needs OBS's name before `_trimmed`, leave the option off. If obs-websocket is not available, the plugin logs a warning at load and the dock and hotkeys work as usual.

## Can I use a Stream Deck or other tools?

Yes, in two ways. Bind a **Replay Buffer Pro: Save …** hotkey and have the tool send that key combination, or have it send `SaveClip` over obs-websocket, which needs Replay Buffer Pro 1.8.0 or later (1.9.0 for the `duration` field) and no OBS hotkeys.

The official Stream Deck OBS Studio plugin's Save Replay Buffer action saves the full buffer without trimming, because the save comes from outside Replay Buffer Pro. See [community integrations](https://joshuapotter.github.io/replay-buffer-pro/integrations/) for tools built for this plugin.

## Where do the clips go?

Each trimmed clip is saved as `<name>_trimmed.<ext>` next to the replay OBS wrote, in your Replay Buffer save directory. It is written to a `.rbp-partial.<ext>` file first and renamed into place, so the `_trimmed` file is complete the moment it exists. Then the original full-length file is deleted. If that name is already taken, for example by two clips saved in the same second, the new one is numbered `_trimmed_2`, `_trimmed_3` and so on. To use names of your own, turn on [custom filenames](https://joshuapotter.github.io/replay-buffer-pro/usage/#custom-filenames).

A failed trim keeps the original. With [clips written from memory](https://joshuapotter.github.io/replay-buffer-pro/usage/#in-memory-clips) there is no original to keep. Replays saved outside the plugin, and Save Replay Buffer clicks, stay full length with no `_trimmed` file. Every save writes one `TRIM VERDICT` line to the OBS log that says what happened. The [troubleshooting section](https://joshuapotter.github.io/replay-buffer-pro/#troubleshooting) lists the reasons.

## Can I choose how clips are named? {#custom-filenames}

Yes, with Replay Buffer Pro 1.12.0 or later. Turn on **Custom filenames** on the **Experimental** page of **Replay Buffer Pro Properties** and edit the **Filename format** below it. Clips are then named with the format, and `_trimmed` is not added. The default format is `%TITLE %CCYY-%MM-%DD %hh-%mm-%ss`, which gives names like `Hades II 2026-08-14 21-04-33.mkv`.

| Token | Becomes |
|---|---|
| `%TITLE` or `%WINDOW_TITLE` | Window title of the game or window being captured |
| `%EXECUTABLE` | Its program file, such as `game.exe` |
| `%CAPTURE_SOURCE` | Name of the OBS source that captures the game, window or display |
| `%SCENE` | Name of the active scene in OBS |
| `%CCYY` `%MM` `%DD` | Year, month and day |
| `%hh` `%mm` `%ss` | Hour, minute and second |

The other patterns from OBS's own **Filename Formatting** setting work too, such as `%A` for the weekday, `%CRES` for the canvas resolution and `%FPS`. Write `%%` for a percent sign. Tokens and patterns are case-sensitive: write `%SCENE`, not `%scene`.

`%TITLE`, `%EXECUTABLE` and `%CAPTURE_SOURCE` come from what is on screen in OBS when you press save:

1. If a Game Capture is capturing a game, it names the clip, wherever it is in the source list.
2. If not, the lowest Window Capture in the source list does, so a chat window on top of your main window does not name the clip. Reorder the sources to change that.
3. If there is neither, the lowest display capture does. A **macOS Screen Capture** or **Screen Capture (PipeWire)** source counts as a display capture, even when it shows a single window.

Sources that are switched off, or in a scene that isn't live, don't count. Other kinds, such as webcams and browser sources, are skipped. A **Window Capture** on macOS, or a **Window Capture (PipeWire)**, still counts after its window is closed.

`%CAPTURE_SOURCE` works on every system. `%TITLE` and `%EXECUTABLE` only work for a game or window on Windows. Replay Buffer Pro gets neither for display captures, or on macOS and Linux.

A Window Capture's title is read when you press save. A Game Capture's title can be older, and depends on its mode. With **Capture any fullscreen application**, OBS reads it when the capture starts. With **Capture foreground window with hotkey**, OBS reads it when you press that hotkey. With **Capture specific window**, OBS keeps the title saved in the source's settings.

Without a window title, `%TITLE` becomes the text in **Default title**. That is `%CAPTURE_SOURCE` to begin with, so clips of a display capture are named after the source, such as `Display Capture 2026-08-14 21-04-33.mkv`. On macOS and Linux, set it to choose what `%TITLE` says: type the name of your game, or use `%SCENE` to name clips after the scene. With a scene for each game, `%SCENE` names every clip after the right one. Any token with nothing to show becomes `Unknown`.

`%SCENE` works on every system. It is the scene that is live when you press save, not the preview in studio mode.

Characters that file names can't contain become underscores. If a name is too long, the title is shortened. When the title is too short to make up the difference, for example next to a long scene name, the end of the name is cut off instead, which can remove the date or a `_trimmed` ending. A name that is already taken is numbered `_2`, `_3` and so on. The one exception is a format that gives exactly the name OBS gave the replay, prefix included: the clip replaces the full-length file, or is numbered if that file can't be replaced. Keep the time in such a format, because OBS overwrites files that have the name it picks for a replay. An empty field goes back to its default. The date and time are when you press save.

If another tool looks for files ending in `_trimmed`, end your format with it, for example `%TITLE %CCYY-%MM-%DD %hh-%mm-%ss_trimmed`. Repeated names are then numbered `_trimmed_2`, `_trimmed_3` and so on. This is not enough for Smart Replay Mover, which looks for OBS's name plus `_trimmed`, so leave the option off if you rely on that tool. [Smart Replay Mover issue #44](https://github.com/SlonickLab/Smart-Replay-Mover/issues/44) tracks support for custom names.

The option is off by default. Replays saved with **Save Replay Buffer** or outside the plugin keep the name OBS gives them.

## Can I skip writing the whole buffer to disk? {#in-memory-clips}

Yes, as an experiment, with Replay Buffer Pro 1.10.0 or later. Turn on **Write clips straight from memory (experimental)** on the **Experimental** page of **Replay Buffer Pro Properties** (the gear button at the bottom of the dock, or **Tools → Replay Buffer Pro Properties**). Each clip is then written straight from the replay buffer's memory, so only the clip reaches the disk instead of the whole buffer followed by a trimmed copy. The file name is the same as without the option.

It works with MKV, MP4 and MOV recordings using H.264, HEVC or AV1 video and AAC or Opus audio, in SDR or HDR (Rec. 2100 PQ and HLG). HDR needs 1.12.0 or later. Other formats, and **Save Replay Buffer**, still save through OBS as usual. A save also goes through OBS when memory does not hold the full clip length yet, which happens right after you start the buffer or turn the option on. A 30-second clip needs about 30 seconds of footage first.

The option is off by default because it has tradeoffs:

- **No fallback file.** If a clip from memory fails, there is no full-length file to recover it from. A failed trim keeps one.
- **Other tools may miss the clip.** OBS does not see these saves, so scripts and apps that react to OBS's replay-saved event are not told about them. That includes obs-websocket's `ReplayBufferSaved` event.
- **Quitting OBS can lose clips.** Clips still waiting to be written when OBS closes are not saved. Wait for the status bar message before you quit.
- **No automatic remux.** OBS's **Automatically remux to mp4** setting skips these clips.
- **A crash affects OBS.** OBS writes its own replays in a separate process, so a crash there loses only that save. A clip from memory is written inside OBS, so a crash while writing it closes OBS too.

Leave it off if you can't afford to lose a clip, or if another tool moves or processes your replays when OBS reports a save. The `TRIM VERDICT` line for clips from memory has `mode=memory`.

## What happens if I press save twice?

A save pressed while OBS is still writing an earlier clip waits for that write to finish, then is trimmed so it ends at the moment you pressed it. Time with recording paused does not count. If the buffer no longer holds anything from before your press, the trim fails with `window-not-in-buffer` and the full-length file is kept.

Clips written from memory don't wait for each other. Each press saves its own clip, ending at the moment you pressed it.

## Can I quit OBS right after saving?

Wait for the message in OBS's status bar first, such as **Replay Buffer Pro: saved last 30 Seconds**. When OBS closes, the plugin finishes the clip it is writing and drops the ones still waiting. A clip waiting to be trimmed stays on disk at full length. A clip waiting to be [written from memory](https://joshuapotter.github.io/replay-buffer-pro/usage/#in-memory-clips) is lost.
