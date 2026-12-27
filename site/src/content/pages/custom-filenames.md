---
title: "Name OBS Replay Clips after the Game or Scene | Replay Buffer Pro"
description: "Name OBS replay clips with the game's title, the scene, and the date and time. Setup, every filename token, and what works on Windows, macOS and Linux."
headline: "Custom clip filenames"
lead: "Replay Buffer Pro can name each clip with a format of your own, such as the game's title and the date, instead of adding _trimmed to OBS's name."
schemaType: "TechArticle"
datePublished: "2026-12-25"
---

## Turn on custom filenames {#setup}

Custom filenames need Replay Buffer Pro 1.12.0 or later and are off by default.

1. Open **Replay Buffer Pro Properties** with the gear button at the bottom of the dock, or from the **Tools** menu.
2. On the **Filenames** page, turn on **Custom filenames**.
3. Edit **Filename format**, then click **Apply**.

In 1.12.0 and earlier, this is on the **Experimental** page.

With 1.13.0 or later, the page previews the name a clip saved now would get, and its **Insert** buttons add tokens to the format. **Reset** brings the default format back, and so does clearing the field.

> [!WARNING]
> If another tool moves or renames your clips, read [other tools](https://joshuapotter.github.io/replay-buffer-pro/custom-filenames/#other-tools) first. It may stop finding them.

## Example formats {#examples}

The first format is the default.

| Format | Clip name |
| --- | --- |
| `%TITLE %CCYY-%MM-%DD %hh-%mm-%ss` | `Hades II 2026-08-14 21-04-33.mkv` |
| `%SCENE %CCYY-%MM-%DD %hh-%mm-%ss` | `Ranked 2026-08-14 21-04-33.mkv` |
| `%CCYY-%MM-%DD %hh-%mm-%ss %TITLE` | `2026-08-14 21-04-33 Hades II.mkv` |

## Filename tokens {#tokens}

| Token | Becomes |
|---|---|
| `%TITLE` or `%WINDOW_TITLE` | Window title of the game or window being captured |
| `%EXECUTABLE` | Its program file, such as `game.exe` |
| `%CAPTURE_SOURCE` | Name of the OBS source that captures the game, window or display |
| `%SCENE` | Name of the active scene in OBS |
| `%CCYY` `%MM` `%DD` | Year, month and day |
| `%hh` `%mm` `%ss` | Hour, minute and second |

- **OBS's own patterns work too.** Use any from OBS's **Filename Formatting** setting, such as `%A` for the weekday, `%CRES` for the canvas resolution and `%FPS`.
- **Case matters.** Write `%SCENE`, not `%scene`.
- **Write `%%` for a percent sign.**
- **A token with nothing to show** becomes `Unknown`.

## What %TITLE becomes on each system {#title}

On Windows, `%TITLE` is the title of the game or window you capture. Everywhere else, it is the **Default title**, a setting below the format.

| Captured in OBS | `%TITLE` on Windows | `%TITLE` on macOS and Linux |
| --- | --- | --- |
| Game or window | The window's title | The **Default title** |
| Display | The **Default title** | The **Default title** |

**Default title** starts as `%CAPTURE_SOURCE`, so a clip of a display capture is named after the source, such as `Display Capture 2026-08-14 21-04-33.mkv`.

> [!TIP]
> On macOS and Linux, set **Default title** to the name of your game, or to `%SCENE`. With a scene for each game, `%SCENE` names every clip after the right one.

`%EXECUTABLE` also works only for a game or window on Windows. `%SCENE` and `%CAPTURE_SOURCE` work on every system.

## Which source names the clip {#which-source}

`%TITLE`, `%EXECUTABLE` and `%CAPTURE_SOURCE` come from one source, picked from the live scene when you press save:

1. **Game Capture.** If one is capturing a game, it names the clip, wherever it is in the source list.
2. **Window Capture.** If not, the lowest one in the source list does, so a chat window on top of your main window does not name the clip. Reorder the sources to change that.
3. **Display capture.** If there is neither, the lowest display capture does.

A few details:

- **Hidden sources don't count.** Neither do sources in a scene that isn't live. Webcams, browser sources and other kinds are skipped.
- **Some screen captures count as displays.** That is **macOS Screen Capture** and **Screen Capture (PipeWire)**, even when they show a single window.
- **A closed window can still count,** with a **Window Capture** on macOS or a **Window Capture (PipeWire)**.
- **`%SCENE` is the live scene,** not the preview in studio mode.

## Limits {#limits}

- **Long names are shortened.** The title is cut first. If that is not enough, for example next to a long scene name, the end of the name is cut, which can remove the date or a `_trimmed` ending.
- **Some characters change.** Characters that file names can't contain become underscores.
- **Repeated names are numbered** `_2`, `_3` and so on.
- **Full-length replays keep OBS's name.** That covers **Save Replay Buffer** and saves from outside the plugin.

### Out-of-date game titles {#game-titles}

A Game Capture's title can be older than your clip. When OBS reads it depends on the source:

| Source and mode | When the title is read |
| --- | --- |
| Window Capture | When you press save |
| Game Capture, **Capture any fullscreen application** | When the capture starts |
| Game Capture, **Capture foreground window with hotkey** | When you press that hotkey |
| Game Capture, **Capture specific window** | When you pick the window in the source's settings |

### Formats that match OBS's own {#same-name}

Keep the time in a format that matches OBS's own, because OBS overwrites files that have the name it picks for a new replay.

If your format gives exactly the name OBS gave the replay, prefix included, the clip replaces the full-length file. If that file can't be replaced, the clip is numbered.

## Use custom names with other tools {#other-tools}

`_trimmed` is *not added* while custom filenames are on, so a tool that waits for `_trimmed` files stops finding your clips.

- **If the tool accepts any file ending in `_trimmed`,** end your format with it, for example `%TITLE %CCYY-%MM-%DD %hh-%mm-%ss_trimmed`. Repeated names become `_trimmed_2`, `_trimmed_3` and so on. The **Add _trimmed** button on the **Filenames** page adds the ending for you.
- **If the tool looks for OBS's name plus `_trimmed`,** leave the option off. Smart Replay Mover works this way. [Smart Replay Mover issue #44](https://github.com/SlonickLab/Smart-Replay-Mover/issues/44) tracks support for custom names.
