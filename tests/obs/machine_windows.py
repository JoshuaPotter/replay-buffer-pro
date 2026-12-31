"""Windows: the .zip in OBS's plugins folder, and Windows' accessibility API for finding and clicking controls"""

import ctypes
import os
import re
import shutil
import subprocess
import time
import zipfile
from dataclasses import dataclass
from pathlib import Path

ctypes.windll.shcore.SetProcessDpiAwareness(2)  # Before pywinauto sets its own

import win32con
import win32gui
import win32process
from PIL import ImageGrab
from pywinauto import Application
from pywinauto.keyboard import send_keys

OBS_DATA = Path(os.environ["APPDATA"], "obs-studio")
OBS_FOLDER = Path(os.environ["PROGRAMFILES"], "obs-studio/bin/64bit")
OBS_COMMAND = [OBS_FOLDER / "obs64.exe"]
PLUGIN_ROOT = Path(os.environ["PROGRAMDATA"], "obs-studio/plugins/replay-buffer-pro")
PLUGIN_BINARY = PLUGIN_ROOT / "bin/64bit/replay-buffer-pro.dll"
PACKAGE_SUFFIX = "-windows-x64.zip"
PROXY_VARIABLES = ("HTTPS_PROXY",)
# Spaces, accents and non-Latin text, as in many people's folder names
RECORDINGS = Path("C:/Clips Vidéo クリップ")

OTHER_PROGRAM = ["notepad.exe"]
OTHER_PROGRAM_TITLE = "Untitled - Notepad"
CAPTURE = {"inputKind": "window_capture",
           "inputSettings": {"window": "Untitled - Notepad:Notepad:notepad.exe", "method": 1}}
CLIP_TITLE = OTHER_PROGRAM_TITLE  # What %TITLE becomes


def install(package):
    """The way the website says to: unzip it into OBS's plugins folder"""
    remove()
    PLUGIN_ROOT.parent.mkdir(parents=True, exist_ok=True)
    with zipfile.ZipFile(package) as archive:
        archive.extractall(PLUGIN_ROOT.parent)


def remove():
    shutil.rmtree(PLUGIN_ROOT, ignore_errors=True)
    assert not PLUGIN_ROOT.exists(), "OBS still has the plugin's files open"


def binary_in(package):
    with zipfile.ZipFile(package) as archive:
        return archive.read("replay-buffer-pro/bin/64bit/replay-buffer-pro.dll")


def as_update_of(_, package, version, folder):
    """The package as a later version. The plugin doesn't look at the number inside a .zip."""
    return package


def trust(certificate):
    subprocess.run(["certutil", "-addstore", "-f", "Root", certificate], check=True, capture_output=True)


def distrust(name):
    subprocess.run(["certutil", "-delstore", "Root", name], check=True, capture_output=True)


@dataclass
class Control:
    name: str
    value: str  # A text field's content, or a drop-down list's choice
    enabled: bool
    element: object

    def click(self):
        self.element.click_input()


def windows(pid=None):
    """Handles of the visible windows by title, of one process or of all"""
    found = {}

    def visit(handle, _):
        if win32gui.IsWindowVisible(handle) and pid in (None, win32process.GetWindowThreadProcessId(handle)[1]):
            found[win32gui.GetWindowText(handle)] = handle

    win32gui.EnumWindows(visit, None)
    return found


def controls(pid, kind, title=None):
    """The visible controls of a kind in the window with this title, or in all of OBS, menus included"""
    return [
        # window_text() is a text field's content, not its name
        Control(element.element_info.name, element.legacy_properties()["Value"] if kind in ("Edit", "ComboBox") else "",
                element.is_enabled(), element)
        for name, handle in windows(pid).items() if title in (None, name)
        for element in Application(backend="uia").connect(handle=handle).window(handle=handle)
        .descendants(control_type=kind) if element.is_visible()
    ]


def focus(handle, maximize=False):
    if maximize:
        win32gui.ShowWindow(handle, win32con.SW_MAXIMIZE)
    Application(backend="uia").connect(handle=handle).window(handle=handle).set_focus()


def ask_to_close(handle):
    win32gui.PostMessage(handle, win32con.WM_CLOSE, 0, 0)


def picture(handle=None):
    return ImageGrab.grab(win32gui.GetWindowRect(handle) if handle else None)


def press(*keys):
    for key in keys:
        if key == "F8":  # Held for a moment, because OBS looks at the keyboard at intervals
            ctypes.windll.user32.keybd_event(win32con.VK_F8, 0, 0, 0)
            time.sleep(0.2)
            ctypes.windll.user32.keybd_event(win32con.VK_F8, 0, win32con.KEYEVENTF_KEYUP, 0)
        else:
            send_keys("{" + key + "}")


def replace_text(text):
    """Types over what the focused text field holds"""
    send_keys("^a")
    send_keys(re.sub(r"([+^%~(){}\[\]])", r"{\1}", text), with_spaces=True, pause=0.01)
