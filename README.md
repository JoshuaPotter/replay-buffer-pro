<p align="center">
  <a href="https://joshuapotter.github.io/replay-buffer-pro/"><img src="site/public/favicon.svg" width="72" height="72" alt=""></a>
</p>
<h1 align="center">Replay Buffer Pro</h1>
<p align="center">Save the last 30 seconds, 5 minutes or any other length of your OBS replay buffer.</p>
<p align="center">
  <a href="https://github.com/JoshuaPotter/replay-buffer-pro/releases/latest"><img alt="Latest release" src="https://img.shields.io/github/v/release/joshuapotter/replay-buffer-pro"></a>
  <a href="https://github.com/JoshuaPotter/replay-buffer-pro/releases/latest"><img alt="Release date" src="https://img.shields.io/github/release-date/joshuapotter/replay-buffer-pro?display_date=published_at"></a>
  <a href="https://deepwiki.com/JoshuaPotter/replay-buffer-pro"><img alt="Ask DeepWiki" src="https://img.shields.io/badge/Ask-DeepWiki-6E56CF"></a>
</p>

https://github.com/user-attachments/assets/8f0a4d70-6e36-435f-ba12-a615f67c8348

---

OBS Studio's built-in replay buffer always saves its full length. With this free plugin you keep one long buffer and choose how much of it to save each time, like "Save Recent Gameplay" on PlayStation and Xbox.

- **Any clip length.** Set up to 12 save buttons, each with its own length, label and hotkey.
- **Original quality.** Clips are cut without re-encoding.
- **Custom filenames.** [Name clips](https://joshuapotter.github.io/replay-buffer-pro/custom-filenames/) after the game, the scene and the time.
- **Works with other apps.** Save clips [over obs-websocket](https://joshuapotter.github.io/replay-buffer-pro/obs-websocket/) or from a [Stream Deck](https://joshuapotter.github.io/replay-buffer-pro/integrations/).

### Installation

Download the file for your system from the [latest release](https://github.com/JoshuaPotter/replay-buffer-pro/releases/latest):

| Platform | Download |
| --- | --- |
| Windows | `.zip` |
| macOS (Apple Silicon and Intel) | `.pkg` |
| Linux, with OBS from Flathub | `.flatpak` |
| Ubuntu, with OBS from its PPA | `.deb` for your Ubuntu release |

Then follow the [install steps](https://joshuapotter.github.io/replay-buffer-pro/#install) for your system. That page also has the supported versions, and how to update and uninstall.

### Documentation

To set up the replay buffer and save your first clip, start with the [**usage guide**](https://joshuapotter.github.io/replay-buffer-pro/usage/). If something isn't working, see [troubleshooting](https://joshuapotter.github.io/replay-buffer-pro/troubleshooting/).

### Contributing

Read the [contributing guide](CONTRIBUTING.md) before you open a pull request. To build the plugin from source, see [build and packaging](docs/architecture/build-and-localization.md). The [developer docs](docs/README.md) explain how it works inside.

### License

GPL v2 or later. See [LICENSE](LICENSE). The plugin uses the FFmpeg libraries that come with OBS Studio, which are licensed under the LGPL v2.1 or later.
