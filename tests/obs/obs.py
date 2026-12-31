"""Starts OBS with a known setup and controls it over obs-websocket."""

import json
import os
import re
import shutil
import subprocess
import time

import websocket

import machine
import ui
from machine import OBS_DATA
from ui import wait_for

CRASHES = OBS_DATA / "crashes"
EMPTY_SCENE = "Empty"
PLUGIN = "replay-buffer-pro"
PLUGIN_CONFIG = OBS_DATA / "plugin_config" / PLUGIN
PROPERTIES = PLUGIN_CONFIG / "properties.json"
WEBSOCKET_PORT = 4466


def write(path, text):
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(text, encoding="utf-8")


def ini(sections):
    return "\n".join(
        f"[{name}]\n" + "".join(f"{key}={value}\n" for key, value in values.items())
        for name, values in sections.items()
    )


def configure(recordings, recording_format="mkv", buffer_seconds=60, properties=None, hotkeys=None):
    """Starts from a clean OBS: one profile that records with x264, which needs no GPU."""
    for folder in ("basic", "plugin_config"):
        shutil.rmtree(OBS_DATA / folder, ignore_errors=True)
    general = {"FirstRun": "true", "EnableAutoUpdates": "false", "InfoIncrement": 99}
    write(OBS_DATA / "global.ini", ini({"General": general}))
    write(OBS_DATA / "user.ini", ini({
        "General": general | {"ConfirmOnExit": "false", "HotkeyFocusType": "NeverDisableHotkeys"},
        "Basic": {
            "Profile": "Test", "ProfileDir": "Test", "SceneCollection": "Test", "SceneCollectionFile": "Test",
            "ConfigOnNewProfile": "false",
        },
    }))
    write(OBS_DATA / "basic/profiles/Test/basic.ini", ini({
        "General": {"Name": "Test"},
        "Output": {"Mode": "Simple"},
        "SimpleOutput": {
            "FilePath": recordings.as_posix(), "RecFormat2": recording_format, "RecQuality": "Stream",
            "VBitrate": 2500, "StreamEncoder": "x264", "Preset": "ultrafast",
            "RecRB": "true", "RecRBTime": buffer_seconds, "RecRBSize": 512, "RecRBPrefix": "Replay",
        },
        "Video": {"BaseCX": 1280, "BaseCY": 720, "OutputCX": 1280, "OutputCY": 720, "FPSCommon": 30},
    }))
    write(OBS_DATA / "plugin_config/obs-websocket/config.json", json.dumps({
        "alerts_enabled": False, "auth_required": False, "first_load": False,
        "server_enabled": True, "server_port": WEBSOCKET_PORT, "server_password": "",
    }))
    if properties is not None:
        write(PROPERTIES, json.dumps({"version": 2, **properties}))
    if hotkeys is not None:
        write(PLUGIN_CONFIG / "hotkey_bindings.json", json.dumps(hotkeys))


class Obs:
    """A running OBS. As a context manager, it also checks that OBS closes cleanly."""

    def __init__(self, env=None):
        logs = OBS_DATA / "logs"
        earlier = set(logs.glob("*.txt"))
        self.earlier_crashes = set(CRASHES.glob("*.txt"))
        time.sleep(1.1)  # Log names have whole seconds
        self.process = subprocess.Popen(
            machine.OBS_COMMAND, cwd=machine.OBS_FOLDER, env=os.environ | (env or {}))
        self.socket = None
        self.requests = 0
        try:
            self.log_path = wait_for("OBS's log", lambda: next(iter(set(logs.glob("*.txt")) - earlier), None))
            self.socket = wait_for("obs-websocket", self._connect, timeout=60)
            wait_for("OBS to finish loading", lambda: self.request("GetSceneList", check=False))
            time.sleep(2)  # The main window settles
        except BaseException:
            ui.screenshot("obs-did-not-start")
            self.kill()
            raise

    def __enter__(self):
        return self

    def __exit__(self, error, *_):
        if error:
            ui.screenshot("failure")
            self.kill()
        else:
            self.quit()

    def _connect(self):
        assert self.process.poll() is None, f"OBS stopped while starting, exit code {self.process.returncode}"
        try:
            socket = websocket.create_connection(f"ws://127.0.0.1:{WEBSOCKET_PORT}", timeout=20)
        except OSError:
            return None
        socket.recv()
        socket.send(json.dumps({"op": 1, "d": {"rpcVersion": 1, "eventSubscriptions": 0}}))
        socket.recv()
        return socket

    def request(self, kind, data=None, check=True):
        self.requests += 1
        self.socket.send(json.dumps({"op": 6, "d": {
            "requestType": kind, "requestId": str(self.requests), "requestData": data or {}}}))
        reply = json.loads(self.socket.recv())["d"]
        if not reply["requestStatus"]["result"]:
            assert not check, f"{kind} failed: {reply['requestStatus']}"
            return None
        return reply.get("responseData") or {"ok": True}

    def save_clip(self, **data):
        """The plugin's own obs-websocket request"""
        return self.request("CallVendorRequest", {
            "vendorName": PLUGIN, "requestType": "SaveClip", "requestData": data})["responseData"]

    def log(self):
        return self.log_path.read_text(encoding="utf-8", errors="replace")

    def plugin_log(self):
        return [line.split("[ReplayBufferPro] ", 1)[1] for line in self.log().splitlines()
                if "[ReplayBufferPro] " in line]

    def wait_for_log(self, text, timeout=30.0):
        return wait_for(f'"{text}" in the log',
                        lambda: next((line for line in self.plugin_log() if text in line), None), timeout)

    def verdicts(self):
        return [line.removeprefix("TRIM VERDICT: ") for line in self.plugin_log() if line.startswith("TRIM VERDICT")]

    def verdict_after(self, action):
        """The plugin's report on the one save that action starts"""
        before = len(self.verdicts())
        action()
        return wait_for("the save to finish", lambda: self.verdicts()[before:])[0]

    def add_color(self, name, color):
        """Fills the picture with a color, given as 0xAABBGGRR"""
        scene = self.request("GetSceneList")["currentProgramSceneName"]
        self.request("CreateInput", {"sceneName": scene, "inputName": name, "inputKind": "color_source_v3",
                                     "inputSettings": {"color": color, "width": 1280, "height": 720}})

    def start_buffer(self):
        """The scene needs a source first, or OBS asks whether to go on without one"""
        self.request("StartReplayBuffer")
        wait_for("the replay buffer", lambda: self.request("GetReplayBufferStatus")["outputActive"])

    def window(self):
        """OBS's main window"""
        return next(handle for title, handle in machine.windows(self.process.pid).items() if title.startswith("OBS "))

    def quit(self):
        self.request("StopReplayBuffer", check=False)
        # OBS 33 itself crashes in about 1 of 200 closes on Windows, with or without the plugin: its source list lets
        # go of a source while another thread is freeing it. With an empty scene showing, the list holds none.
        self.request("CreateScene", {"sceneName": EMPTY_SCENE}, check=False)
        self.request("SetCurrentProgramScene", {"sceneName": EMPTY_SCENE})
        time.sleep(1)
        window = self.window()
        # OBS waits forever for a connection that is still open when it closes
        self.socket.close()
        time.sleep(0.5)
        machine.ask_to_close(window)
        try:
            code = self.process.wait(45)
        except subprocess.TimeoutExpired:
            # On Windows a crashed OBS stays open and asks what to do with its crash log
            crashed = set(CRASHES.glob("*.txt")) - self.earlier_crashes
            ui.screenshot("obs-crashed" if crashed else "obs-did-not-close")
            self.kill()
            raise AssertionError("OBS crashed while closing" if crashed else "OBS did not close within 45 s") from None
        assert code == 0, f"OBS closed with exit code {code}"

    def leaks(self):
        """OBS's own count of what was never freed, logged as it closes"""
        return int(re.search(r"Number of memory leaks: (\d+)", self.log()).group(1))

    def check_leaks(self, without_plugin):
        assert self.leaks() <= without_plugin, "Memory leaks that OBS doesn't have without the plugin"

    def kill(self):
        self.process.kill()
        self.process.wait()
        time.sleep(1)
        # The mark by which OBS notices that it crashed, and asks about Safe Mode at the next start
        shutil.rmtree(OBS_DATA / ".sentinel", ignore_errors=True)
