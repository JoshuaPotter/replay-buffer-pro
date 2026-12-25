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
2. On the **Experimental** page, turn on **Custom filenames**.
3. Edit **Filename format**, then click **Apply**.

The default format is `%TITLE %CCYY-%MM-%DD %hh-%mm-%ss`, which gives names like `Hades II 2026-08-14 21-04-33.mkv`. Clearing the field brings the default back.

If another tool moves or renames your clips, read [other tools](https://joshuapotter.github.io/replay-buffer-pro/custom-filenames/#other-tools) first.

## Filename tokens {#tokens}

| Token | Becomes |
|---|---|
| `%TITLE` or `%WINDOW_TITLE` | Window title of the game or window being captured |
| `%EXECUTABLE` | Its program file, such as `game.exe` |
| `%CAPTURE_SOURCE` | Name of the OBS source that captures the game, window or display |
| `%SCENE` | Name of the active scene in OBS |
| `%CCYY` `%MM` `%DD` | Year, month and day |
| `%hh` `%mm` `%ss` | Hour, minute and second |

The other patterns from OBS's own **Filename Formatting** setting work too, such as `%A` for the weekday, `%CRES` for the canvas resolution and `%FPS`. Write `%%` for a percent sign. Tokens and patterns are case-sensitive: write `%SCENE`, not `%scene`.

## What %TITLE becomes on each system {#title}

| Captured in OBS | `%TITLE` on Windows | `%TITLE` on macOS and Linux |
| --- | --- | --- |
| Game or window | The window's title | The **Default title** |
| Display | The **Default title** | The **Default title** |

**Default title** is a setting below the format. It starts as `%CAPTURE_SOURCE`, so a clip of a display capture is named after the source, such as `Display Capture 2026-08-14 21-04-33.mkv`. On macOS and Linux, set it to the name of your game, or to `%SCENE`. With a scene for each game, `%SCENE` names every clip after the right one.

`%EXECUTABLE` has the same limits as `%TITLE`: it works only for a game or window on Windows. `%SCENE` and `%CAPTURE_SOURCE` work on every system. A token with nothing to show becomes `Unknown`.

## Which source names the clip {#which-source}

`%TITLE`, `%EXECUTABLE` and `%CAPTURE_SOURCE` come from one source, picked from the live scene when you press save:

1. If a Game Capture is capturing a game, it names the clip, wherever it is in the source list.
2. If not, the lowest Window Capture in the source list does, so a chat window on top of your main window does not name the clip. Reorder the sources to change that.
3. If there is neither, the lowest display capture does. A **macOS Screen Capture** or **Screen Capture (PipeWire)** source counts as a display capture, even when it shows a single window.

Sources that are switched off, or in a scene that isn't live, don't count. Other kinds, such as webcams and browser sources, are skipped. A **Window Capture** on macOS, or a **Window Capture (PipeWire)**, still counts after its window is closed.

`%SCENE` is the live scene, not the preview in studio mode.

## Limits {#limits}

- **A Game Capture's title can be out of date.** With **Capture any fullscreen application**, OBS reads the title when the capture starts. With **Capture foreground window with hotkey**, OBS reads it when you press that hotkey. With **Capture specific window**, OBS keeps the title saved in the source's settings. A Window Capture's title is read when you press save.
- **Long names are shortened.** The title is cut first. If that is not enough, for example next to a long scene name, the end of the name is cut, which can remove the date or a `_trimmed` ending.
- **Some characters change.** Characters that file names can't contain become underscores.
- **Repeated names are numbered** `_2`, `_3` and so on.
- **Keep the time in a format that matches OBS's own.** If your format gives exactly the name OBS gave the replay, prefix included, the clip replaces the full-length file, or is numbered if that file can't be replaced. OBS overwrites files that have the name it picks for a new replay.
- **Full-length replays keep OBS's name.** That covers **Save Replay Buffer** and saves from outside the plugin.

## Use custom names with other tools {#other-tools}

`_trimmed` is not added while custom filenames are on, so a tool that waits for `_trimmed` files stops finding your clips.

- **If the tool accepts any file ending in `_trimmed`,** end your format with it, for example `%TITLE %CCYY-%MM-%DD %hh-%mm-%ss_trimmed`. Repeated names become `_trimmed_2`, `_trimmed_3` and so on.
- **If the tool looks for OBS's name plus `_trimmed`,** leave the option off. Smart Replay Mover works this way. [Smart Replay Mover issue #44](https://github.com/SlonickLab/Smart-Replay-Mover/issues/44) tracks support for custom names.
