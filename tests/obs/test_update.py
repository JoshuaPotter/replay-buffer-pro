"""The plugin updating itself: from the last release to this build, and this build to a later release."""

import json
import os
import subprocess
import time

import pytest

import fake_github
import machine
import ui
from machine import PLUGIN_BINARY, install
from obs import PLUGIN_CONFIG, PROPERTIES, Obs, configure
from ui import wait_for

IN_PLACE = os.name == "nt"  # On Linux the plugin shows a command to run instead of an Update button
SETTINGS = {
    "in_memory_clips": True, "custom_filenames": True, "filename_template": "%SCENE %hh-%mm-%ss",
    "title_fallback": "Game", "save_buttons": [{"seconds": 5, "label": "Quick"}, {"seconds": 30, "label": ""}],
}
HOTKEYS = {"hotkey_0": [{"key": "OBS_KEY_F8"}]}


def files(folder):
    return {str(file.relative_to(folder)): file.read_bytes() for file in folder.rglob("*") if file.is_file()}


def later_than(*versions):
    """A version number that both plugins see as an update"""
    major, minor, patch = max(tuple(map(int, version.split("-")[0].split("."))) for version in versions)
    return f"{major}.{minor}.{patch + 1}"


@pytest.fixture
def next_version(released_version, new_version):
    return later_than(released_version, new_version)


def find_update(obs, version):
    window = ui.PropertiesWindow(obs)
    window.page("Updates")
    window.click("Check for updates")
    obs.wait_for_log("UPDATE CHECK:")
    wait_for("the new version to be offered", lambda: window.shows(f"Version {version} is available"), 10)
    return window


def update(obs, window, github, folder):
    """Does what the window says to do to get the new version"""
    release = github.release
    if IN_PLACE:
        window.click(f"Update to {release.version}")
        obs.wait_for_log("UPDATE: installed")
        time.sleep(1)
        assert window.shows("Restart OBS to start using it.")
        return
    command = window.control("Update command", "Edit").value
    assert release.file_name in command
    done = subprocess.run(command, shell=True, cwd=folder, env=os.environ | github.environment,
                          stdin=subprocess.DEVNULL, capture_output=True, text=True)
    assert done.returncode == 0, f"{command}\n{done.stdout}{done.stderr}"


def test_last_release_updates_to_this_build(
        released_package, released_version, new_package, new_version, next_version, repository, recordings,
        leaks_without_plugin, tmp_path):
    package = machine.as_update_of(released_package, new_package, next_version, tmp_path)
    install(released_package)
    configure(recordings, properties=SETTINGS, hotkeys=HOTKEYS)
    release = fake_github.Release(next_version, package.read_bytes(), repository)
    with fake_github.serve(release) as github, Obs(github.environment) as obs:
        window = find_update(obs, next_version)
        assert window.shows(f"Version {released_version}")
        assert window.shows(fake_github.CHANGE), "What's new does not list the release's changes"
        window.screenshot("available")
        update(obs, window, github, tmp_path)
        window.screenshot("installed")
        window.close()
        assert PLUGIN_BINARY.read_bytes() == machine.binary_in(new_package)

    with Obs() as obs:
        if IN_PLACE:
            obs.wait_for_log(f"UPDATE: running version={new_version}")
            assert not list(machine.PLUGIN_ROOT.rglob("*.rbp-*")), "Files of the update were left behind"
        window = ui.PropertiesWindow(obs)
        assert [field.value for field in window.edits()[:2]] == ["Quick", "F8"]
        window.page("Updates")
        assert window.shows(f"Version {new_version}")
        window.close()
        kept = json.loads(PROPERTIES.read_text(encoding="utf-8")) if PROPERTIES.exists() else {}
        assert {key: kept.get(key) for key in SETTINGS} == SETTINGS
        obs.add_color("Black", 0xFF000000)
        obs.start_buffer()
        time.sleep(7)
        verdict = obs.verdict_after(lambda: machine.press("F8"))
        assert verdict.startswith("ok mode=memory "), verdict
    # OBS goes online for its own files in this start, as in a first one: the stand-in refused that before
    obs.check_leaks(leaks_without_plugin.first_start)


@pytest.mark.skipif(not IN_PLACE, reason="Linux updates with a command, which the other update tests run")
def test_this_build_updates_itself(new_package, released_package, next_version, repository, recordings):
    """So nobody is stuck on this version. The later release is the last one's file under a new number."""
    install(new_package)
    configure(recordings)
    release = fake_github.Release(next_version, released_package.read_bytes(), repository)
    with fake_github.serve(release) as github, Obs(github.environment) as obs:
        window = find_update(obs, next_version)
        window.click(f"Update to {next_version}")
        obs.wait_for_log("UPDATE: installed")
        window.close()
    assert PLUGIN_BINARY.read_bytes() == machine.binary_in(released_package)
    with Obs() as obs:
        obs.wait_for_log("Plugin loaded")


def test_update_offered_when_obs_starts(new_package, released_package, next_version, repository, recordings, tmp_path):
    install(new_package)
    configure(recordings)
    newest = later_than(next_version)
    package = machine.as_update_of(new_package, released_package, newest, tmp_path)
    release = fake_github.Release(next_version, package.read_bytes(), repository)
    with fake_github.serve(release) as github:
        with Obs(github.environment) as obs:
            window = ui.PropertiesWindow(obs)
            window.page("Updates")
            window.click("Check for updates when OBS starts", "CheckBox")
            window.close("OK")
            assert not github.seen, "The plugin went online before it was asked to"

        with Obs(github.environment) as obs:
            dialog = ui.PluginWindow(obs, ui.UPDATE_TITLE)
            assert dialog.shows(f"Version {next_version} is available")
            dialog.screenshot("offered")
            dialog.close("Hide until next version")

        with Obs(github.environment) as obs:
            obs.wait_for_log(f"UPDATE CHECK: not shown reason=hidden version={next_version}")

        release.version = newest
        with Obs(github.environment) as obs:
            dialog = ui.PluginWindow(obs, ui.UPDATE_TITLE)
            update(obs, dialog, github, tmp_path)
            dialog.close("Close" if IN_PLACE else "Not now")
    assert PLUGIN_BINARY.read_bytes() == machine.binary_in(released_package)


@pytest.fixture
def read_only_plugin():
    folder = PLUGIN_BINARY.parent

    def lock():
        subprocess.run(["icacls", folder, "/deny", "Everyone:(WD,AD,DC,DE)"], check=True, capture_output=True)

    yield lock
    subprocess.run(["icacls", folder, "/remove:d", "Everyone"], check=True, capture_output=True)


@pytest.mark.skipif(not IN_PLACE, reason="Linux updates with apt, not with the plugin")
@pytest.mark.parametrize("problem", ["damaged download", "folder is read-only", "window closed"])
def test_interrupted_update_changes_nothing(
        problem, new_package, released_package, next_version, repository, recordings, read_only_plugin):
    install(new_package)
    configure(recordings)
    before = files(machine.PLUGIN_ROOT)
    release = fake_github.Release(next_version, released_package.read_bytes(), repository)
    if problem == "damaged download":
        release.sha256 = "0" * 64
    elif problem == "folder is read-only":
        read_only_plugin()
    else:
        release.stall.set()

    with fake_github.serve(release) as github, Obs(github.environment) as obs:
        window = find_update(obs, next_version)
        window.click(f"Update to {next_version}")
        if problem == "window closed":
            wait_for("the download to start", lambda: window.shows("Downloading"), 10)
            window.close()
            obs.wait_for_log("reason=cancelled")
        else:
            obs.wait_for_log("UPDATE: failed")
            time.sleep(1)
            window.screenshot("failed")
            assert window.shows("Couldn't install the update"), window.texts()
            window.close()
    assert files(machine.PLUGIN_ROOT) == before
    assert not list(PLUGIN_CONFIG.glob("update-*")), "The download was left behind"
