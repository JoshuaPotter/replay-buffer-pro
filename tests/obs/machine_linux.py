"""Ubuntu: the .deb from apt, AT-SPI for finding controls, and xdotool for the mouse and keyboard on a virtual X display"""

import subprocess
import tempfile
import time
from dataclasses import dataclass
from pathlib import Path

import pyatspi
from PIL import ImageGrab

RELEASE = dict(line.strip().split("=", 1) for line in open("/etc/os-release") if "=" in line)["VERSION_ID"].strip('"')
OBS_DATA = Path.home() / ".config/obs-studio"
OBS_FOLDER = Path.home()
OBS_COMMAND = ["obs"]
PLUGIN_BINARY = Path("/usr/lib/x86_64-linux-gnu/obs-plugins/replay-buffer-pro.so")
PACKAGE_SUFFIX = f"-x86_64-ubuntu{RELEASE}-linux-gnu.deb"
PROXY_VARIABLES = ("HTTPS_PROXY", "https_proxy")  # wget only reads the second
# Spaces, accents and non-Latin text, as in many people's folder names
RECORDINGS = Path.home() / "Clips Vidéo クリップ"

OTHER_PROGRAM = ["xterm", "-title", "Another program", "-e", "cat"]  # A shell would change the title
OTHER_PROGRAM_TITLE = "Another program"
CAPTURE = {"inputKind": "xcomposite_input",
           "inputSettings": {"capture_window": f"0\r\n{OTHER_PROGRAM_TITLE}\r\nxterm"}}  # Found by title and class
CLIP_TITLE = "Captured program"  # Linux doesn't tell a window's title, so %TITLE becomes the capture source's name

ROLES = {
    "Button": ("push button", "button"), "MenuItem": ("menu item", "check menu item"), "Edit": ("text", "entry"),
    "ComboBox": ("combo box",), "CheckBox": ("check box",), "RadioButton": ("radio button",),
    "ListItem": ("list item",), "Text": ("label",),
}
ROOT_CERTIFICATES = Path("/usr/local/share/ca-certificates")


def run(*command):
    done = subprocess.run(command, capture_output=True, text=True)
    assert done.returncode == 0, f"{' '.join(map(str, command))} failed: {done.stdout}{done.stderr}"
    return done.stdout


def install(package):
    """The way the website says to: with apt, which also checks what the package depends on"""
    remove()
    run("sudo", "apt-get", "install", "-y", package)


def remove():
    if PLUGIN_BINARY.exists():
        run("sudo", "apt-get", "remove", "-y", "replay-buffer-pro")


def binary_in(package):
    with tempfile.TemporaryDirectory() as folder:
        run("dpkg-deb", "-x", package, folder)
        return Path(folder, *PLUGIN_BINARY.parts[1:]).read_bytes()


def as_update_of(installed, package, version, folder):
    """The package as a later version. Between releases both have the same number, which apt doesn't call an update."""
    numbers = [run("dpkg-deb", "-f", file, "Version").strip() for file in (package, installed)]
    if subprocess.run(["dpkg", "--compare-versions", numbers[0], "gt", numbers[1]]).returncode == 0:
        return package
    contents, renumbered = folder / "contents", folder / package.name
    run("dpkg-deb", "-R", package, contents)
    control = contents / "DEBIAN/control"
    control.write_text(control.read_text().replace(f"Version: {numbers[0]}\n", f"Version: {version}\n"))
    run("dpkg-deb", "--root-owner-group", "-b", contents, renumbered)
    return renumbered


def trust(certificate):
    run("sudo", "cp", certificate, ROOT_CERTIFICATES / "obs-test.crt")
    run("sudo", "update-ca-certificates")


def distrust(_):
    run("sudo", "rm", ROOT_CERTIFICATES / "obs-test.crt")
    run("sudo", "update-ca-certificates")


@dataclass
class Control:
    name: str
    value: str  # A text field's content, or a drop-down list's choice
    enabled: bool
    center: tuple

    def click(self):
        run("xdotool", "mousemove", *map(str, self.center), "click", "1")


def windows(pid=None):
    """X window ids of the open windows by title, of one process or of all"""
    found = {}
    for line in run("wmctrl", "-l", "-p").splitlines():
        handle, _, owner, _, *title = line.split(maxsplit=4)
        if pid in (None, int(owner)):
            found["".join(title)] = handle  # No title is an empty list
    return found


def geometry(handle):
    """A window's X, Y, WIDTH and HEIGHT, without the title bar"""
    lines = run("xdotool", "getwindowgeometry", "--shell", handle).splitlines()
    return {key: int(value) for key, value in (line.split("=") for line in lines)}


def visible(accessible):
    """An accessible object and everything in it that shows on screen"""
    try:
        if not accessible or not accessible.getState().contains(pyatspi.STATE_SHOWING):
            return
        yield accessible
        children = list(accessible)
    except Exception:  # AT-SPI raises plain GLib errors for a control that has just gone
        return
    for child in children:
        yield from visible(child)


def controls(pid, kind, title=None):
    """The visible controls of a kind in the window with this title, or in all of OBS, menus included"""
    found = []
    for application in pyatspi.Registry.getDesktop(0):
        if not application or application.get_process_id() != pid:
            continue
        scale = pixels_per_unit(pid, application)
        for window in application:
            if not window or title not in (None, window.name):
                continue
            for control in visible(window):
                if control.getRoleName() in ROLES[kind]:
                    found.append(describe(control, kind, scale))
    return found


def pixels_per_unit(pid, application):
    """Not every Qt version gives AT-SPI real pixels when the display is scaled, so this compares a window's widths"""
    open_windows = windows(pid)
    for window in application:
        if window and window.name in open_windows:
            width = window.queryComponent().getExtents(pyatspi.DESKTOP_COORDS).width
            return geometry(open_windows[window.name])["WIDTH"] / width if width else 1
    return 1


def describe(control, kind, scale):
    value = ""
    if kind == "Edit":
        value = control.queryText().getText(0, -1)
    elif kind == "ComboBox":
        chosen = pyatspi.findDescendant(control, lambda item: item.getState().contains(pyatspi.STATE_SELECTED))
        value = chosen.name if chosen else control.name
    box = control.queryComponent().getExtents(pyatspi.DESKTOP_COORDS)
    return Control(control.name, value, control.getState().contains(pyatspi.STATE_ENABLED),
                   (round((box.x + box.width / 2) * scale), round((box.y + box.height / 2) * scale)))


def focus(handle, maximize=False):
    run("wmctrl", "-i", "-a", handle)
    if maximize:
        run("wmctrl", "-i", "-r", handle, "-b", "add,maximized_vert,maximized_horz")
    time.sleep(0.3)


def ask_to_close(handle):
    run("wmctrl", "-i", "-c", handle)


def picture(handle=None):
    screen = ImageGrab.grab()
    if not handle:
        return screen
    place = geometry(handle)
    return screen.crop((place["X"], place["Y"], place["X"] + place["WIDTH"], place["Y"] + place["HEIGHT"]))


def press(*keys):
    for key in keys:
        # F8 by its key code, because by name xdotool holds Alt with it on Ubuntu 26.04
        name = {"HOME": "Home", "DOWN": "Down", "ENTER": "Return", "F8": "74"}[key]
        run("xdotool", "keydown", name)
        time.sleep(0.2 if key == "F8" else 0.02)  # OBS looks at the keyboard at intervals for its hotkeys
        run("xdotool", "keyup", name)


def replace_text(text):
    """Types over what the focused text field holds"""
    run("xdotool", "key", "ctrl+a")
    run("xdotool", "type", "--delay", "10", text)
