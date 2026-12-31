"""Every way of saving a clip, in the recording formats people use, by both save methods."""

import re
import time
from pathlib import Path

import pytest

import clips
import machine
import ui
from machine import install
from obs import Obs, configure

BUTTONS = [{"seconds": 10, "label": ""}, {"seconds": 5, "label": "Quick"}, {"seconds": 90, "label": ""}]
F8_SAVES_QUICK = {"hotkey_1": [{"key": "OBS_KEY_F8"}]}
# A clip starts on the keyframe before the moment asked for, and x264 places one at least every 250 frames
KEYFRAME_SECONDS = 250 / 30


def saved_file(verdict):
    return Path(re.search(r"file='(.*?)'", verdict).group(1))


def check_clip(verdict, seconds, method, recordings):
    assert verdict.startswith("ok "), verdict
    assert ("mode=memory" in verdict) == (method == "memory"), verdict
    clip = clips.inspect(saved_file(verdict))
    print(verdict, clip)
    assert seconds - 0.2 <= clip.seconds <= seconds + KEYFRAME_SECONDS + 0.5
    logged = float(re.search(r"actual=([\d.]+)s", verdict).group(1))
    assert abs(clip.seconds - logged) < 0.3, "The log gives another length than the file has"
    assert clip.starts_on_keyframe
    assert abs(clip.audio_offset) < 0.1
    left = [file.name for file in recordings.iterdir() if "_trimmed" not in file.name]
    assert not left, "Only clips should be left once one is saved"
    return clip


@pytest.mark.parametrize("method", ["obs", "memory"])
@pytest.mark.parametrize("recording_format", ["mkv", "hybrid_mp4", "fragmented_mp4"])
def test_clips(recording_format, method, new_package, recordings, leaks_without_plugin):
    install(new_package)
    configure(recordings, recording_format, properties={"in_memory_clips": method == "memory", "save_buttons": BUTTONS},
              hotkeys=F8_SAVES_QUICK)
    with Obs() as obs:
        ui.show_dock(obs)
        obs.add_color("Black", 0xFF000000)
        obs.start_buffer()
        time.sleep(14)

        # The picture turns white 4 s before the press, so the clip has to end with 4 s of white
        obs.add_color("White", 0xFFFFFFFF)
        turned_white = time.monotonic()
        time.sleep(4)
        button = ui.dock_button(obs, "Last 10 Seconds")
        pressed = []

        def press():
            pressed.append(time.monotonic())
            button.click()

        clip = check_clip(obs.verdict_after(press), 10, method, recordings)
        assert abs(clip.bright_seconds - (pressed[0] - turned_white)) < 1, "The clip does not end when it was saved"

        check_clip(obs.verdict_after(lambda: machine.press("F8")), 5, method, recordings)

        replies = []
        verdict = obs.verdict_after(lambda: replies.append(obs.save_clip(durationSeconds=8)))
        assert replies[0] == {"accepted": True, "durationSeconds": 8, "requestedSeconds": 8, "clamped": False}
        check_clip(verdict, 8, method, recordings)

        verdict = obs.verdict_after(ui.dock_button(obs, "Save Replay Buffer").click)
        assert verdict.startswith("skipped reason=save-full-buffer"), verdict
        assert clips.inspect(saved_file(verdict)).seconds > 18
        assert len(list(recordings.iterdir())) == 4
    obs.check_leaks(leaks_without_plugin.first_start)


def test_refused_saves(new_package, recordings, leaks_without_plugin):
    install(new_package)
    configure(recordings, buffer_seconds=20, properties={"save_buttons": BUTTONS})
    with Obs() as obs:
        ui.show_dock(obs)
        obs.add_color("Black", 0xFF000000)
        assert obs.save_clip(durationSeconds=5) == {"accepted": False, "error": "buffer-inactive"}
        assert ui.dock_button(obs, "Last 10 Seconds").enabled
        assert not ui.dock_button(obs, "Last 90 Seconds").enabled, "90 s can't come from a 20 s buffer"

        obs.start_buffer()
        time.sleep(3)
        assert obs.save_clip(durationSeconds=2.5) == {"accepted": False, "error": "invalid-duration"}
        assert obs.save_clip(duration="soon") == {"accepted": False, "error": "invalid-duration"}
        replies = []
        verdict = obs.verdict_after(lambda: replies.append(obs.save_clip(duration="1:30")))
        assert replies[0] == {"accepted": True, "durationSeconds": 20, "requestedSeconds": 90, "clamped": True}
        assert verdict.startswith("ok "), verdict
        assert len(list(recordings.iterdir())) == 1
    obs.check_leaks(leaks_without_plugin.first_start)
