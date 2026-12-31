---
title: "How to Use Replay Buffer Pro"
description: "Set up the OBS replay buffer, save clips from the dock, hotkeys or other apps, and find your files. Includes memory limits, clip length and other tradeoffs."
headline: "How to use Replay Buffer Pro"
lead: "Turn on the OBS replay buffer, then save a clip of any length from the dock, a hotkey or another app."
schemaType: "TechArticle"
datePublished: "2026-10-06"
---

## Before you start {#before-you-start}

The OBS replay buffer must be turned on and running. Replay Buffer Pro does not capture footage. It trims what OBS saves from the buffer.

1. In OBS **Settings → Output**, tick **Enable Replay Buffer**. In **Advanced** output mode, it is on the **Replay Buffer** tab.
2. Set the buffer to the longest clip you will want, for example 10 minutes. *A clip cannot be longer than the buffer.*
3. If the same page shows **Maximum Memory**, [raise it to fit that length](https://replaybufferpro.joshuapotter.net/usage/#maximum-memory).
4. Click **Start Replay Buffer** in OBS's **Controls** dock.

> [!TIP]
> To start the buffer with every stream, turn on **Settings → General → Automatically start replay buffer when streaming**.

If the option or the button is missing, see [OBS has no Start Replay Buffer button](https://replaybufferpro.joshuapotter.net/troubleshooting/#no-start-button).

## Ways to save a clip {#ways-to-save}

The dock, hotkeys and obs-websocket all save a clip trimmed to the length you choose. Saves that come from outside the plugin *stay at full length*.

| Way to save | Best for | Trimmed |
| --- | --- | --- |
| [Dock buttons](https://replaybufferpro.joshuapotter.net/usage/#dock) | Saving while OBS is in front | Yes |
| [Hotkeys](https://replaybufferpro.joshuapotter.net/usage/#hotkeys) | Saving from inside a game | Yes |
| [obs-websocket](https://replaybufferpro.joshuapotter.net/obs-websocket/) | Stream Deck plugins, scripts and other apps | Yes |
| **Save Replay Buffer** button | Keeping the whole buffer | No |
| OBS's own Save Replay hotkey, tray menu or `SaveReplayBuffer` request | Saving without the plugin | No |

> [!NOTE]
> You can't save while recording is paused. OBS drops replay saves then, so the plugin refuses the save and logs `encoder-paused`.

### Dock {#dock}

Open **Docks → Replay Buffer Pro** in OBS Studio.

- **Maximum Replay Buffer Length** sets the buffer from 1 second to 6 hours. It is the same setting as in OBS **Settings → Output**, and is locked while the buffer is running. It does not change OBS's [**Maximum Memory**](https://replaybufferpro.joshuapotter.net/usage/#maximum-memory).
- **Save Clips** has a button for each length. A button is disabled when the buffer is shorter than its duration.
- **Save Replay Buffer** saves the whole buffer without trimming.
- **The gear button** opens **Replay Buffer Pro Properties**. So does **Tools → Replay Buffer Pro Properties**.

### Hotkeys {#hotkeys}

Each save button has its own hotkey.

1. Click the gear button at the bottom of the dock to open **Replay Buffer Pro Properties**.
2. On the **Save Buttons** page, click a button's **Hotkey** field.
3. Press a key, a combination or a mouse side button. **Clear** removes it.
4. Click **Apply**, then close the window. Hotkeys are paused while it is open.

The same hotkeys are in OBS **Settings → Hotkeys**, listed as **Replay Buffer Pro: Save 30 Seconds** or with your label. Add a second key for a button there.

The **Save Replay Buffer hotkey** on the same page is OBS's own **Save Replay** hotkey. It saves the *whole buffer untrimmed*. OBS keeps it per profile, so changing it in either place changes both.

> [!WARNING]
> On macOS, OBS needs the **Accessibility** permission to see hotkeys while a game is in front. On Linux with Wayland, hotkeys generally don't reach OBS from another window. See [hotkeys don't work in a game](https://replaybufferpro.joshuapotter.net/troubleshooting/#hotkeys-in-games).

### obs-websocket {#obs-websocket}

Send a `CallVendorRequest` with vendor `replay-buffer-pro`, request `SaveClip` and data such as `{"duration": "2:00"}`. It works from any obs-websocket v5 client, with Replay Buffer Pro 1.8.0 or later. See [save clips over obs-websocket](https://replaybufferpro.joshuapotter.net/obs-websocket/) for examples, responses and errors.

#### Duration formats {#duration-formats}

`duration` takes seconds (`120`), clock times (`"5:22"`, `"1:05:00"`) or units (`"90s"`, `"1h30m"`), from 1 second to 6 hours. See [every accepted form](https://replaybufferpro.joshuapotter.net/obs-websocket/#duration-formats).

### Stream Deck and other tools {#can-i-use-a-stream-deck-or-other-tools}

A Stream Deck can save trimmed clips in two ways:

- **obs-websocket.** Use a tool that sends `SaveClip`, such as the [community Stream Deck plugin](https://replaybufferpro.joshuapotter.net/integrations/). It needs no hotkeys.
- **Hotkeys.** Have the Stream Deck send the key you set for a save button.

The official Stream Deck OBS Studio plugin's **Save Replay Buffer** action saves the full buffer without trimming, because it does not go through Replay Buffer Pro.

## Change the save buttons {#save-buttons}

The dock starts with 15 seconds, 30 seconds, 1 minute, 5 minutes, 15 minutes and 30 minutes. To change them:

1. Click the gear button at the bottom of the dock and open the **Save Buttons** page.
2. Set **Number of buttons**, from 1 to 12.
3. Set each button's **Duration**, from 1 second to 6 hours.
4. Add a **Label** if you want one. It replaces **Last …** on the button and in the hotkey's name.
5. Click **Apply**.

The buttons are the same in every scene collection and profile. Removed buttons keep their hotkeys if you add them back.

## Where clips go {#where-clips-go}

Clips are saved in the same folder as OBS's replays, which is your recording folder in OBS **Settings → Output**. Each one is named after the replay with `_trimmed` added:

```text
Replay 2026-08-14 21-04-33_trimmed.mkv
```

- **The `_trimmed` file is complete as soon as it appears.** It is written under a temporary `.rbp-partial` name first, then renamed.
- **The full-length original is deleted** once the clip is in place. If the trim fails, the original is kept.
- **Repeated names are numbered** `_trimmed_2`, `_trimmed_3` and so on.
- **Save Replay Buffer and saves from outside the plugin** keep OBS's name and full length.

### Custom filenames {#custom-filenames}

With Replay Buffer Pro 1.12.0 or later, you can name clips after the game, the scene and the time. Turn on **Custom filenames** on the **Filenames** page of **Replay Buffer Pro Properties**. In 1.12.0 and earlier, this is on the **Experimental** page. Window titles work on Windows only. See [custom clip filenames](https://replaybufferpro.joshuapotter.net/custom-filenames/) for setup, every token and how it works with other tools.

### Load clips into a media source {#media-source}

With Replay Buffer Pro 1.13.0 or later, each finished clip can load into an OBS media source, ready for an instant replay. It is off by default. To set it up:

1. Add a **Media Source** or **VLC Video Source** to your replay scene. Leave its file or playlist empty.
2. Open **Replay Buffer Pro Properties** and go to the **Instant Replay** page.
3. Choose that source under **Load finished clips into**, then click **Apply**.
4. Save a clip, then switch to the replay scene when you want to show it.

It works like OBS's own Instant Replay script, without a separate hotkey. Only the source's file changes. The plugin doesn't switch scenes, and playback follows the source's own settings.

- **Each new clip replaces the last one at once**, even while the source is live. If a replay is on air, wait until it ends before you save the next clip.
- **Saving the full replay buffer won't load it into the source.** Only the save buttons, their hotkeys and `SaveClip` do that.
- **The source has to be in the current scene collection.** Another collection's media source works too if it has the same name.
- **Tools that move or rename clips break the link.** The source keeps pointing at the path where the clip was saved.
- **On Windows, a clip in a Media Source is locked.** You can't move, rename or delete it until the next clip replaces it. A VLC Video Source doesn't lock it.

## Why a clip is shorter or longer {#length}

A clip is shorter than its button when the buffer held less footage than that. It is slightly longer when the nearest keyframe came before the point you asked for.

### Shorter than the button {#maximum-memory}

There are two usual reasons:

- **The buffer has not filled yet.** One minute after you start it, it holds one minute.
- **OBS reached its memory limit.** With a quality-based recording setting, OBS also limits the buffer by size. The limit is **Maximum Memory** in **Settings → Output**, 512 MB by default. OBS drops the oldest footage once it is reached, whatever length you set.

At 40 Mbps, 512 MB holds a little under 2 minutes, so **Last 5 Minutes** saves a clip of under 2 minutes. The plugin reports it as saved, because it kept everything the buffer had.

Set **Maximum Memory** to at least the size your longest clip needs:

| Bitrate | 1 minute | 5 minutes | 10 minutes | 15 minutes |
| --- | --- | --- | --- | --- |
| 10 Mbps | 75 MB | 375 MB | 750 MB | 1,125 MB |
| 20 Mbps | 150 MB | 750 MB | 1,500 MB | 2,250 MB |
| 40 Mbps | 300 MB | 1,500 MB | 3,000 MB | 4,500 MB |

For other values, multiply the bitrate in Mbps by the seconds you want and divide by 8. The buffer is held in RAM, so leave room for your game.

> [!NOTE]
> Quality-based settings are **High Quality** and similar in Simple mode, or a rate control other than CBR, ABR or VBR in Advanced mode. If **Settings → Output** shows no **Maximum Memory** field, OBS limits the buffer by length only.

### Longer than the button {#clip-length}

A clip starts on the last keyframe at or before the point you asked for, because it is cut without re-encoding. It can run longer by up to one keyframe interval, and never ends later than the moment you pressed save.

For closer cuts, set the **Keyframe Interval** in OBS's encoder settings to 1 or 2 seconds.

## Write clips straight from memory {#in-memory-clips}

This experimental option writes only the clip to disk, with Replay Buffer Pro 1.10.0 or later. By default, OBS writes the whole buffer, then the plugin writes the clip and deletes the full file. A 15-minute buffer at 40 Mbps is about 4.5 GB per save.

1. Open **Replay Buffer Pro Properties** and go to the **Save Method** page.
2. Choose **Straight from memory (experimental)**.
3. Click **Apply**.

In 1.12.0 and earlier, this is **Write clips straight from memory (experimental)** on the **Experimental** page.

File names stay the same.

> [!WARNING]
> *Keep **Through OBS** if you can't afford to lose a clip*, or if another tool moves or processes your replays when OBS reports a save.

### Tradeoffs {#in-memory-tradeoffs}

- **No fallback file.** If a clip from memory fails, there is no full-length file to recover it from. A failed trim keeps one.
- **Other tools may miss the clip.** OBS does not see these saves, so it sends no replay-saved event, including obs-websocket's `ReplayBufferSaved`.
- **Quitting OBS can lose clips.** Clips still waiting to be written when OBS closes are not saved.
- **No automatic remux.** OBS's **Automatically remux to mp4** setting skips these clips.
- **A crash affects OBS.** The clip is written inside OBS, so a crash while writing it closes OBS too. OBS writes its own replays in a separate process, where a crash loses only that save.

### Supported formats {#in-memory-formats}

| Supported | Formats |
| --- | --- |
| Container | MKV, MP4, MOV |
| Video | H.264, HEVC, AV1 |
| Audio | AAC, Opus |
| Color | SDR, and HDR in Rec. 2100 PQ or HLG (1.12.0 or later) |

These still save through OBS:

- Other formats.
- **Save Replay Buffer**.
- A clip longer than the footage held in memory, for example right after you start the buffer or turn the option on.

## While a clip is saving {#while-saving}

You can save again right away, but *wait for the status bar message before you quit OBS*.

### Saving twice {#save-twice}

A save pressed while OBS is still writing an earlier clip waits for that write to finish. It is then trimmed so it ends at the moment you pressed it. Time with recording paused does not count.

If the buffer no longer holds anything from before your press, the trim fails and the full-length file is kept.

Clips written from memory don't wait for each other. Each press saves its own clip, ending at the moment you pressed it.

### Quitting OBS {#quit}

Wait for the message in OBS's status bar, such as **Replay Buffer Pro: saved last 30 Seconds**. When OBS closes, the plugin finishes the clip it is writing and drops the ones still waiting:

- **Waiting to be trimmed.** The clip stays on disk at full length.
- **Waiting to be [written from memory](https://replaybufferpro.joshuapotter.net/usage/#in-memory-clips).** The clip is lost.

## Update the plugin {#update}

How you update depends on the version you have now. If the plugin's properties window has an **Updates** page, you have 1.14.0 or newer. Your buttons, hotkeys and other settings are kept either way.

### From 1.14.0 or newer {#update-in-obs}

The plugin updates itself on Windows and macOS. On Linux it gives you a command to run.

1. Click the gear button at the bottom of the dock and open the **Updates** page.
2. Click **Check for updates**.
3. If there is a new version, read what changed and click its **Update** button. On Linux, copy the command and run it in a terminal.
4. Restart OBS when it suits you. You keep the current version until then.

If an update can't be installed, the current version stays in place and the page links to the download.

- **A plugin installed another way**, such as inside OBS's own program folder, gets a download link.
- **A release that needs a newer OBS** isn't installed. The page says which OBS version it needs.

### Check when OBS starts {#update-check-at-startup}

The plugin checks for updates only when you click **Check for updates**, unless you turn on the startup check. It needs 1.15.0 or newer and is off by default.

1. On the **Updates** page, turn on **Check for updates when OBS starts**.
2. Click **OK**.

The plugin then asks GitHub for the latest version once each time OBS starts. When there is a new one, a dialog shows what changed, with the same **Update** button. It never installs anything by itself, and it waits until you are done streaming or recording.

- **Not now** hides the dialog until the next time OBS starts.
- **Hide until next version** hides it until a newer version is out. You can still get the hidden one from the **Updates** page.

The [privacy page](https://replaybufferpro.joshuapotter.net/privacy/#plugin) lists what GitHub receives.

### From 1.13.0 or older {#update-by-hand}

These versions can't update themselves, so install the new release by hand once.

1. Download the file for your platform from the [latest release](https://github.com/JoshuaPotter/replay-buffer-pro/releases/latest).
2. Quit OBS completely.
3. Install the file over the old version, as shown for your platform below.
4. Restart OBS.

- **Windows.** Extract the `.zip` and replace the old `replay-buffer-pro` folder in `%ALLUSERSPROFILE%\obs-studio\plugins\`. From 1.4.0 or older, also delete `replay-buffer-pro.dll` from `C:\Program Files\obs-studio\obs-plugins\64bit\`.
- **macOS.** Open the `.pkg` and follow the installer.
- **Linux, with OBS from Flathub.** In the folder you downloaded the `.flatpak` to, run `flatpak install --user ./replay-buffer-pro-*-x86_64.flatpak`.
- **Ubuntu, with OBS from its PPA.** Download the `.deb` for your Ubuntu version. In its folder, run `sudo apt install ./replay-buffer-pro-*-x86_64-ubuntu24.04-linux-gnu.deb` (or `-ubuntu26.04-linux-gnu.deb`).

## Get help {#help}

See [troubleshooting](https://replaybufferpro.joshuapotter.net/troubleshooting/) for missing docks, disabled buttons, untrimmed clips and what each log message means.
