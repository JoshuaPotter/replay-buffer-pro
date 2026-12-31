"""The properties window: every page opens, and what is set there is applied, used and kept."""

import json
import subprocess
import time

import pytest

import machine
import ui
from machine import CLIP_TITLE, install
from obs import PROPERTIES, Obs, configure
from test_saving import saved_file
from ui import wait_for

PAGES = ["Save Buttons", "Save Method", "Filenames", "Instant Replay", "Updates", "About"]


@pytest.fixture
def other_program():
    """The window of a program that isn't OBS"""
    process = subprocess.Popen(machine.OTHER_PROGRAM)
    yield wait_for("the other program", lambda: machine.windows().get(machine.OTHER_PROGRAM_TITLE))
    process.kill()


@pytest.mark.parametrize("scale", ["1", "1.5"])
def test_pages(scale, new_package, new_version, recordings, leaks_without_plugin):
    """A first start, with no settings saved yet"""
    install(new_package)
    configure(recordings)
    with Obs({"QT_SCALE_FACTOR": scale}) as obs:
        window = ui.PropertiesWindow(obs)
        for page in PAGES:
            window.page(page)
            window.screenshot(f"{PAGES.index(page) + 1} {page}")
        window.page("Updates")
        assert window.shows(f"Version {new_version}")
        window.close()
    assert not [line for line in obs.plugin_log() if "ailed" in line]
    obs.check_leaks(leaks_without_plugin.first_start)


def test_check_for_updates(new_package, recordings):
    """The one test that asks the real GitHub, so a change in its answers is noticed"""
    install(new_package)
    configure(recordings)
    with Obs() as obs:
        window = ui.PropertiesWindow(obs)
        window.page("Updates")
        window.click("Check for updates")
        result = obs.wait_for_log("UPDATE CHECK:")
        time.sleep(1)
        window.screenshot("checked")
        window.close()
    if "HTTP 403" in result or "HTTP 429" in result:
        pytest.skip("GitHub limits how often this machine's shared address can ask")
    assert "failed" not in result, result


def test_settings_are_used_and_kept(new_package, recordings, other_program, leaks_without_plugin):
    install(new_package)
    configure(recordings)
    with Obs() as obs:
        game = obs.request("GetSceneList")["currentProgramSceneName"]
        obs.request("CreateInput", {"sceneName": game, "inputName": "Captured program", **machine.CAPTURE})
        obs.request("CreateScene", {"sceneName": "Replay"})
        obs.request("CreateInput", {
            "sceneName": "Replay", "inputName": "Replay clip", "inputKind": "ffmpeg_source", "inputSettings": {}})
        time.sleep(3)  # Window capture looks for its window once a second

        window = ui.PropertiesWindow(obs)
        assert not window.control("Apply").enabled
        label, hotkey = window.edits()[:2]
        window.replace_text(label, "Highlight")
        hotkey.click()
        machine.press("F8")
        window.page("Save Method")
        window.click("Straight from memory (experimental)", "RadioButton")
        window.page("Filenames")
        window.click("Custom filenames", "CheckBox")
        window.replace_text(window.control("Filename format", "Edit"), "%TITLE in %SCENE %hh-%mm-%ss")
        assert window.shows(f"{CLIP_TITLE} in {game} "), "The preview does not show the title"
        window.screenshot("filenames")
        window.page("Instant Replay")
        window.choose("Replay clip")
        window.screenshot("instant replay")
        window.click("Apply")
        assert not window.control("Apply").enabled
        window.close("OK")

        saved = json.loads(PROPERTIES.read_text(encoding="utf-8"))
        assert saved["save_buttons"][0] == {"seconds": 15, "label": "Highlight"}
        assert saved["in_memory_clips"] and saved["custom_filenames"]
        assert saved["filename_template"] == "%TITLE in %SCENE %hh-%mm-%ss"
        assert saved["clip_source_name"] == "Replay clip"
        ui.show_dock(obs)
        assert ui.dock_button(obs, "Highlight").enabled
        check_highlight(obs, game, other_program)

    with Obs() as obs:
        window = ui.PropertiesWindow(obs)
        assert [field.value for field in window.edits()[:2]] == ["Highlight", "F8"]
        window.page("Filenames")
        assert window.control("Filename format", "Edit").value == "%TITLE in %SCENE %hh-%mm-%ss"
        window.page("Instant Replay")
        assert window.drop_down().value == "Replay clip"
        window.close()
        check_highlight(obs, game, other_program)
    obs.check_leaks(leaks_without_plugin.restart)


def check_highlight(obs, game, other_program):
    """F8, pressed in another program, saves a clip with a custom name and loads it into the replay scene"""
    obs.request("SetCurrentProgramScene", {"sceneName": game})
    obs.start_buffer()
    time.sleep(17)
    machine.focus(other_program)
    verdict = obs.verdict_after(lambda: machine.press("F8"))
    assert verdict.startswith("ok mode=memory "), verdict
    clip = saved_file(verdict)
    assert clip.name.startswith(f"{CLIP_TITLE} in {game} "), clip.name

    def loaded():
        return obs.request("GetInputSettings", {"inputName": "Replay clip"})["inputSettings"].get("local_file")

    wait_for("the clip to load into the media source", lambda: loaded() == clip.as_posix())
    obs.request("SetCurrentProgramScene", {"sceneName": "Replay"})
    wait_for("the clip to play", lambda: obs.request(
        "GetMediaInputStatus", {"inputName": "Replay clip"})["mediaState"] == "OBS_MEDIA_STATE_PLAYING", 10)
    machine.focus(obs.window())  # The other program covers it
    ui.screenshot("replay on air", obs.window())
