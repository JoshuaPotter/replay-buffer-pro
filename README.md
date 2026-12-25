# Replay Buffer Pro

[![GitHub Release](https://img.shields.io/github/v/release/joshuapotter/replay-buffer-pro)
![GitHub Release Date](https://img.shields.io/github/release-date/joshuapotter/replay-buffer-pro?display_date=published_at)](https://github.com/JoshuaPotter/replay-buffer-pro/releases/latest/download/replay-buffer-pro-windows-x64.zip)
[![Ask DeepWiki](https://img.shields.io/badge/Ask-DeepWiki-6E56CF)](https://deepwiki.com/JoshuaPotter/replay-buffer-pro)

This OBS Studio plugin expands upon the built-in Replay Buffer, allowing users to save recent footage at different lengths with customizable save buttons, similar to how PlayStation/Xbox's "Save Recent Gameplay" functionality.

**Note:** Windows builds are 64-bit only, as OBS Studio 29.0.0+ dropped 32-bit support. macOS builds are universal binaries (arm64 + x86_64). Linux builds are `.deb` packages for Ubuntu 24.04 or 26.04 x86_64 with OBS Studio from the [official PPA](https://launchpad.net/~obsproject/+archive/ubuntu/obs-studio). For the Flatpak version of OBS from Flathub, on any x86_64 Linux distribution, each release also has a `.flatpak` bundle.

## How It Works
OBS keeps a rolling buffer of the last few seconds or minutes of footage in memory using the built-in replay buffer. The length of this footage is defined in settings. If the amount of footage exceeds the length in settings, old footage is overwritten as new footage is recorded.

Unlike the default Replay Buffer, which saves a fixed duration, this OBS Studio plugin allows users to save different lengths on demand. Set the replay buffer length, then clip custom lengths of footage automatically. Example: Set your replay buffer to 10 minutes. Save the last 30 seconds, 2 minutes, or 5 minutes instantly with UI buttons or hotkeys.

The project website is currently hosted via GitHub Pages.

## Usage

Full guide: [How to use Replay Buffer Pro](https://joshuapotter.github.io/replay-buffer-pro/usage/).

1. Tick **Enable Replay Buffer** in OBS **Settings → Output** (on the **Replay Buffer** tab in Advanced output mode).
2. If that page shows **Maximum Memory**, raise it to fit your longest clip. The default of 512 MB holds a little under 2 minutes at 40 Mbps, and OBS drops older footage [whatever length you set](https://joshuapotter.github.io/replay-buffer-pro/usage/#maximum-memory).
3. Click **Start Replay Buffer** in OBS's **Controls** dock.

Then save a clip any of these ways. Each one is trimmed to its duration without re-encoding, and the clip, which gets a `_trimmed` suffix unless [custom filenames](https://joshuapotter.github.io/replay-buffer-pro/usage/#custom-filenames) are on, replaces the original.

- **Dock buttons.** **Docks → Replay Buffer Pro** has six save buttons by default, up to 12. Use the properties (gear) button in the dock's footer (or **Tools → Replay Buffer Pro Properties**) to choose how many, set each to any length from 1 second to 6 hours, and give it a label if you like, and the numeric field to set the buffer length (while the buffer is stopped).
- **Hotkeys.** Bind each save button's hotkey in **Replay Buffer Pro Properties**, or bind its **Replay Buffer Pro: Save …** entry in **Settings → Hotkeys**.
- **obs-websocket.** Send `CallVendorRequest` with vendor `replay-buffer-pro`, request `SaveClip` and data `{"duration": "2:00"}`. The duration can be seconds (`120`) or text such as `"5:22"`, `"1:05:00"` or `"1h30m"`, from 1 second to 6 hours, and a request longer than the buffer saves the whole buffer. The response is `{"accepted": true, ...}` or `{"accepted": false, "error": "..."}`; the [usage guide](https://joshuapotter.github.io/replay-buffer-pro/usage/#obs-websocket) lists the errors and has examples.
- **Save Replay Buffer button.** Saves the whole buffer, untrimmed. Its hotkey in **Replay Buffer Pro Properties** is OBS's own **Save Replay** hotkey, so setting it in either place sets the same key.

Saves made with OBS's own Save Replay hotkey or tray menu are not trimmed.

An experimental option on the **Experimental** page of **Replay Buffer Pro Properties**, **Write clips straight from memory**, writes each clip straight from the buffer's memory so the full buffer never reaches the disk. It supports MKV, MP4 and MOV with H.264, HEVC or AV1 video and AAC or Opus audio, in SDR or HDR (Rec. 2100 PQ and HLG); other formats save through OBS as before. It is off by default because it has tradeoffs: a clip that fails has no full-length file to fall back on, tools that react to OBS's replay-saved event don't see these clips, OBS's automatic remux to MP4 skips them, clips still waiting to be written when OBS closes are lost, and a crash while writing one closes OBS. See the [usage guide](https://joshuapotter.github.io/replay-buffer-pro/usage/#in-memory-clips).

**Custom filenames**, on the same page and also off by default, names clips with a format such as `%TITLE %CCYY-%MM-%DD %hh-%mm-%ss` instead of adding `_trimmed`. See the [usage guide](https://joshuapotter.github.io/replay-buffer-pro/usage/#custom-filenames).

### Community integrations
Other people have built tools that work with Replay Buffer Pro, including a Stream Deck plugin and the Smart Replay Mover OBS script. These are not necessarily endorsed or tested by this project. See the [community integrations page](https://joshuapotter.github.io/replay-buffer-pro/integrations/) for the list and how Stream Deck fits in.

## Installation

### From Release

**Windows:**
1. Download the latest `.zip` release
2. Extract the ZIP file
3. Copy the `replay-buffer-pro` folder to `%ALLUSERSPROFILE%\obs-studio\plugins\` (typically `C:\ProgramData\obs-studio\plugins\`)

Final file structure should look like this:
```
obs-studio/
└── plugins/
    └── replay-buffer-pro/
        ├── bin/
        │   └── 64bit/
        │       └── replay-buffer-pro.dll
        └── data/
            └── locale/
                └── en-US.ini
```

**Note:** The `%ALLUSERSPROFILE%` environment variable typically resolves to `C:\ProgramData`. You can type this directly into File Explorer's address bar.

**macOS:**
1. Download the latest `.pkg` release (universal: arm64 + x86_64)
2. Open the downloaded `.pkg` and follow the installer
3. The installer places the plugin at `~/Library/Application Support/obs-studio/plugins/replay-buffer-pro.plugin` automatically

**Note:** If macOS blocks the installer because it's from an unidentified developer, right-click (or Control-click) the `.pkg` and choose **Open**, then confirm in the dialog.

**Linux (Ubuntu 24.04 or 26.04 x86_64):**
1. Install OBS Studio from the official PPA (`sudo add-apt-repository ppa:obsproject/obs-studio && sudo apt install obs-studio`). The Flatpak version of OBS can't load system plugins; use the Flatpak bundle below for it. The PPA has OBS 33 for Ubuntu 26.04 and OBS 32.2 for Ubuntu 24.04; download the `.deb` for your release.
2. Download the latest `.deb` release for your release (`replay-buffer-pro-<version>-x86_64-ubuntu24.04-linux-gnu.deb` or `-ubuntu26.04-linux-gnu.deb`)
3. Install it with `sudo apt install ./replay-buffer-pro-<version>-x86_64-ubuntu24.04-linux-gnu.deb` (or `-ubuntu26.04-linux-gnu.deb`)
4. The package places the plugin at `/usr/lib/x86_64-linux-gnu/obs-plugins/replay-buffer-pro.so` and its data in `/usr/share/obs/obs-plugins/replay-buffer-pro/`

**Linux (Flatpak OBS from Flathub, x86_64):**
1. Download the latest `.flatpak` release (`replay-buffer-pro-<version>-x86_64.flatpak`)
2. Close OBS and install it with `flatpak install --user ./replay-buffer-pro-<version>-x86_64.flatpak`
3. Start OBS. To update, install the next release's `.flatpak` the same way. If the dock disappears after a Flatpak OBS update, install the latest release's `.flatpak` again: each bundle is built against the Flatpak OBS of its release.

### Update

Quit OBS, then install the new release the same way. On Windows, replace the old `replay-buffer-pro` folder. Buttons and hotkeys are kept. When updating from 1.4.0 or older on Windows, also delete the old `replay-buffer-pro.dll` from `C:\Program Files\obs-studio\obs-plugins\64bit\`.

### Uninstall

1. Quit OBS Studio.
2. Delete the plugin: `%ALLUSERSPROFILE%\obs-studio\plugins\replay-buffer-pro\` on Windows, or `~/Library/Application Support/obs-studio/plugins/replay-buffer-pro.plugin` on macOS. On Linux, run `sudo apt remove replay-buffer-pro`, or `flatpak uninstall com.obsproject.Studio.Plugin.ReplayBufferPro` for the Flatpak bundle.
3. Optionally, delete its settings (hotkey bindings and button durations): `%APPDATA%\obs-studio\plugin_config\replay-buffer-pro\` on Windows, `~/Library/Application Support/obs-studio/plugin_config/replay-buffer-pro/` on macOS, or `~/.config/obs-studio/plugin_config/replay-buffer-pro/` on Linux (`~/.var/app/com.obsproject.Studio/config/obs-studio/plugin_config/replay-buffer-pro/` with Flatpak OBS).

## Building from Source

The build system follows the [obs-plugintemplate](https://github.com/obsproject/obs-plugintemplate) pattern. On Windows and macOS, all dependencies (OBS Studio source, prebuilt obs-deps, Qt6) are **automatically downloaded** at configure time. On Linux, the plugin builds against system packages: OBS Studio from its PPA, Qt6, FFmpeg and libcurl.

### Requirements

**Windows:**
- Windows 10/11 64-bit
- Visual Studio 2022+ with "Desktop development with C++"
- CMake 3.28+

**macOS:**
- macOS 13.0+ (builds target macOS 13.0+; universal binary: arm64 + x86_64)
- Xcode 26.5+ with macOS SDK 26.5+
- CMake 3.28+

No manual OBS clone, Qt6 install, or FFmpeg setup is needed on Windows or macOS — everything is fetched automatically.

**Linux:**
- Ubuntu 24.04 or 26.04 x86_64
- CMake 3.28+, Ninja, zsh
- `.github/scripts/build-ubuntu` installs the rest with apt (OBS Studio from `ppa:obsproject/obs-studio`, Qt6, FFmpeg and libcurl development packages)

### Build (Windows)

```bash
git clone https://github.com/joshuapotter/replay-buffer-pro.git
cd replay-buffer-pro

# Configure (first run downloads deps and builds OBS — takes a few minutes)
cmake --preset windows-x64

# Build the plugin
cmake --build --preset windows-x64

# Install (close OBS first)
cmake --install build_x64 --config RelWithDebInfo
```

The install target places the plugin in `%ALLUSERSPROFILE%/obs-studio/plugins/`. After building, a rundir is also available at `build_x64/rundir/RelWithDebInfo/` for quick testing.

### Build (macOS)

```bash
git clone https://github.com/joshuapotter/replay-buffer-pro.git
cd replay-buffer-pro

# Configure (first run downloads deps and builds OBS — takes a few minutes)
cmake --preset macos

# Build the plugin (universal binary)
cmake --build --preset macos

# Install (close OBS first)
cmake --install build_macos --config RelWithDebInfo
```

The install target places the `.plugin` bundle in `~/Library/Application Support/obs-studio/plugins/`. After building, a rundir is also available at `build_macos/rundir/RelWithDebInfo/` for quick testing.

### Build (Linux)

```bash
git clone https://github.com/joshuapotter/replay-buffer-pro.git
cd replay-buffer-pro

# Install build dependencies with apt (asks for sudo), configure, build, and stage into release/RelWithDebInfo/
.github/scripts/build-ubuntu

# Or, with the dependencies already installed:
cmake --preset ubuntu-x86_64
cmake --build --preset ubuntu-x86_64

# Install next to OBS from the PPA (close OBS first)
sudo cmake --install build_x86_64
```

The install places the plugin in `/usr/lib/x86_64-linux-gnu/obs-plugins/` and its data in `/usr/share/obs/obs-plugins/replay-buffer-pro/`.

To build and test the Linux version on macOS or Windows, use the Docker desktop in [`tools/linux-desktop/`](tools/linux-desktop/README.md): `tools/linux-desktop/run.sh deb` builds the `.deb` for the image's Ubuntu release, and `tools/linux-desktop/run.sh up` opens OBS with it installed on an Ubuntu desktop in your browser. After a native build, a rundir is also available at `build_x86_64/rundir/RelWithDebInfo/` for quick testing.

### Release (Windows)

Update the version in `buildspec.json`, then run:
```bash
cmake --preset windows-x64
cmake --build build_x64 --config RelWithDebInfo --target prepare_release
```
This creates `build_x64/releases/<version>/replay-buffer-pro-windows-x64.zip`.

### Release (macOS)

There is no local one-command release target for macOS. Packaging (codesigning, notarization, and `.pkg` creation via `.github/scripts/package-macos`) requires CI credentials and only runs in GitHub Actions — see CI / GitHub Actions below.

### Release (Linux)

```bash
.github/scripts/build-ubuntu
.github/scripts/package-ubuntu --package
```
This creates `release/replay-buffer-pro-<version>-x86_64-ubuntu<release>-linux-gnu.deb` (the Ubuntu release is the host's, e.g. `ubuntu24.04` or `ubuntu26.04`; on other distributions, Ubuntu derivatives such as Mint and Pop!_OS included, the name has none: `-x86_64-linux-gnu.deb`), its `-dbgsym.ddeb` debug symbols, and `release/replay-buffer-pro-<version>-source.tar.xz`. `tools/flatpak/build-bundle.sh` builds the `.flatpak` bundle from that source tarball; `tools/flatpak/run.sh` does it in Docker on any machine (see [`tools/flatpak/`](tools/flatpak/README.md)).

### CI / GitHub Actions

Pushing a semver tag (e.g., `1.4.0`) to `main`/`master` triggers the GitHub Actions workflow, which builds the plugin for Windows, macOS, Ubuntu 24.04 and 26.04 and Flatpak OBS and creates a draft GitHub release with all artifacts attached (Windows `.zip`, macOS `.pkg`, Ubuntu 24.04 and 26.04 `.deb`s with their `-dbgsym.ddeb`s, the `.flatpak` bundle, and a source `.tar.xz`).

### Project Structure

```
replay-buffer-pro/
├── buildspec.json       # Plugin metadata + dependency versions (Windows + macOS; Linux uses system packages and lists linuxSupported)
├── CMakePresets.json    # Build presets (windows-x64, macos, ubuntu-x86_64)
├── CMakeLists.txt       # Main build configuration
├── cmake/               # CMake modules (common + windows + macos + linux)
├── data/               
│   └── locale/          # Translations
├── src/                 # Source files (fully cross-platform)
│   ├── config/          # Config constants
│   ├── managers/        # Core functionality managers
│   ├── plugin/          # Main plugin implementation
│   ├── ui/              # User interface components
│   └── utils/           # Utility classes (including video-trimmer)
├── .github/             # CI workflows, actions, scripts (Windows + macOS + Ubuntu)
├── tools/linux-desktop/ # Docker Ubuntu desktop for testing the Linux build
├── tools/flatpak/       # Flatpak bundle: extension manifest, build script, Docker build and test desktop
├── site/                # Project website (Astro, deployed to GitHub Pages)
├── docs/                # Developer documentation
└── README.md
```

## Troubleshooting

- Verify plugin file location (`.dll` on Windows, `.plugin` bundle on macOS, `.so` in `/usr/lib/x86_64-linux-gnu/obs-plugins/` on Linux)
- Check OBS logs for errors

### A clip wasn't trimmed

Every replay save writes one `TRIM VERDICT` line to the OBS log (**Help → Log Files → Show Log Files**). Search the log for `TRIM VERDICT` and find the line matching the clip:

- `skipped reason=no-pending-request` — the save was triggered outside this plugin, so it was saved at full buffer length. OBS's own **Save Replay** hotkey, the tray menu item, and Stream Deck buttons using the official *OBS Studio* plugin's "Save Replay Buffer" action all take this path. Use one of Replay Buffer Pro's own **Save Clip** hotkeys (Settings → Hotkeys → *Replay Buffer Pro: Save ...*) so the plugin knows which duration you wanted.
- `skipped reason=save-full-buffer` — this was a **Save Replay Buffer** click, which is intentionally untrimmed.
- `skipped reason=encoder-paused` — recording was paused when you pressed save. OBS doesn't save the replay buffer while recording is paused, so nothing was saved. Resume recording and press save again.
- `skipped reason=replay-buffer-stopped` — the replay buffer was stopped before OBS started writing the clip.

If you press a save hotkey while OBS is still writing a previous clip, the new save waits for that write to finish, then is trimmed back so it ends at the moment you pressed the key. That clip's verdict line shows `end_offset=`, how long it waited (not counting time recording was paused). On slow storage such as a network drive, where writing a long buffer can take minutes, a short replay buffer may no longer hold everything before your press: the clip still ends at the press but is shorter, or, if the buffer holds nothing from before the press, the trim fails with `window-not-in-buffer` and the full-length file is kept. A **Save Replay Buffer** click is never trimmed, so if it has to wait, it contains the buffer as of when it was written, not when you clicked.
- `failed reason=output-too-long` — your encoder's keyframe interval is too long for the clip length you asked for, so the cut could not land near the right place. Set **Settings → Output → Keyframe Interval** to 2 seconds.
- `failed reason=window-not-in-buffer` — the save had to wait for a previous clip to finish writing, and by then your replay buffer no longer held anything from before you pressed the key. The full-length file is kept. Increase the replay buffer length, or save to faster storage.
- `failed reason=open-input-failed` — something else was holding the file. If **Settings → Advanced → Automatically remux to mp4** is enabled, try turning it off; antivirus and cloud-sync folders can do the same.
- Any other `failed reason=...` — check disk space and write permissions in the output directory, and include the line when reporting an issue.

A failed trim leaves your original full-length clip in place. A line with `mode=memory` is a clip written by the experimental **Write clips straight from memory** option, which has no full-length file to fall back on if it fails.
- When building from source:
  - **Windows**: Ensure Visual Studio 2022+ and CMake 3.28+ are installed
  - **macOS**: Ensure Xcode 26.5+ (with macOS SDK 26.5+) and CMake 3.28+ are installed; run `xcode-select --install` if needed
  - First configure run downloads ~500MB of dependencies — ensure network access
  - **Windows**: Run install command in a terminal with admin privileges if installing to a protected directory

## Third-Party Software

This plugin uses OBS Studio's built-in FFmpeg libraries (libavformat) for video trimming functionality. FFmpeg is licensed under the LGPL v2.1+ license.

Because the plugin links against OBS's bundled FFmpeg libraries by soname, each release is built against a specific OBS version's FFmpeg major version and is not binary-compatible with OBS versions that ship a different FFmpeg major. Always use the plugin release matching your OBS Studio version's minimum requirement.

## License

GPL v2 or later. See LICENSE file for details. 
