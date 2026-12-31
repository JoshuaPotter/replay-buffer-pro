# OBS tests

These tests install the plugin in real OBS on Windows and Ubuntu and use it the way a person would, with mouse clicks, a hotkey and obs-websocket. They answer one question before a release: does the package people are about to download work?

`.github/workflows/obs-test.yaml` runs them on GitHub's machines:

- **For a release**, on every pull request into `main` from a `release/` branch.
- **On demand**, with **Actions → OBS Test → Run workflow** on any branch.

It builds the release packages, then tests each on a fresh machine:

- **Windows**: the `.zip`, in the OBS version the plugin is built against and in the newest OBS release.
- **Ubuntu 24.04 and 26.04**: the `.deb` for that release, installed with apt, in the OBS from OBS's own PPA.

The run's page lists each result, and its `obs-test-results` files hold screenshots and OBS's logs.

## What is tested

| File | Covers |
|---|---|
| `test_saving.py` | The dock's buttons, a hotkey and `SaveClip`, in MKV and both kinds of MP4, through OBS and from memory. Every clip is decoded from start to end, and has to have the right length and end at the moment it was saved. Also the saves that have to be refused. |
| `test_settings.py` | Every page of the properties window, at 100% and 150% scaling. Settings made there with the mouse take effect and are kept after a restart, and a finished clip loads into a media source. |
| `test_update.py` | The last published release updates itself to this build, and this build updates itself to a later release, from the Updates page and from the dialog that can appear when OBS starts. A damaged download, a read-only folder and closing the window halfway change nothing. On Ubuntu, where the plugin shows a command instead of an Update button, the test runs that command. The tests of the plugin's own installer are skipped there. |

Most tests also check that OBS closes without an error and reports no more memory leaks than it does without the plugin.

`fake_github.py` stands in for GitHub in the update tests, so a build can be tested as an update before it is published. OBS reaches it through `HTTPS_PROXY`, and the plugin itself is not changed. One test, `test_check_for_updates`, asks the real GitHub.

## What is not tested

- Games, game capture and hardware encoders such as NVENC, because these machines have no GPU.
- macOS, and OBS from Flatpak.
- The captured window's title in filenames on Ubuntu, because OBS doesn't tell it there. The capture source's name is tested instead.
- Speed. The machines are shared, so their timings vary.

## Running them

The tests replace OBS's settings and the installed plugin, so they refuse to start unless `CI` is set. Don't run them on a computer whose OBS you use.

`machine_windows.py` and `machine_linux.py` hold everything that differs between the systems: installing the package, finding controls (UI Automation or AT-SPI), and the mouse and keyboard. The tests use whichever fits through `machine.py`, so a new function there needs both. On Linux the tests also need an X display, a D-Bus session and a window manager; the workflow's Test step shows how to start them.

A run takes about 12 minutes. To add a test, start from a clean OBS with `install(...)` and `configure(...)`, then use `with Obs() as obs:`, which takes a screenshot on failure and checks that OBS closes cleanly. Close the properties window before the block ends, because OBS doesn't finish closing while it is open.
