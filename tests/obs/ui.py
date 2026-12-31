"""Clicks through OBS and the plugin's windows, as a person would with the mouse."""

import os
import re
import time
from pathlib import Path

import machine

PROPERTIES_TITLE = "Replay Buffer Pro Properties"
UPDATE_TITLE = "Replay Buffer Pro Update"
RESULTS = Path("results").resolve()


def wait_for(what, check, timeout=30.0, interval=0.25):
    """Returns check()'s first truthy result, and fails naming what never happened."""
    deadline = time.monotonic() + timeout
    while True:
        result = check()
        if result:
            return result
        if time.monotonic() > deadline:
            raise AssertionError(f"Timed out after {timeout:.0f} s waiting for {what}")
        time.sleep(interval)


def screenshot(name, handle=None):
    test = os.environ.get("PYTEST_CURRENT_TEST", "").split("::")[-1].split(" ")[0]
    RESULTS.mkdir(exist_ok=True)
    time.sleep(0.5)  # Menus and pages fade in
    machine.picture(handle).save(RESULTS / (re.sub(r"[^\w.-]+", "-", f"{test}-{name}") + ".png"))


def find(pid, name, kind, title=None):
    """Waits for a visible control with this name, in one window or in all of OBS, menus included"""
    return wait_for(f'a {kind} called "{name}" in {title or "OBS"}', lambda: next(
        (control for control in machine.controls(pid, kind, title) if control.name == name), None), 10)


def open_menu(obs, *path):
    machine.focus(obs.window(), maximize=True)
    for item in path:
        find(obs.process.pid, item, "MenuItem").click()
        time.sleep(0.7)


def show_dock(obs):
    open_menu(obs, "Docks", "Replay Buffer Pro")
    time.sleep(1)


def dock_button(obs, name):
    return find(obs.process.pid, name, "Button")


class PluginWindow:
    """One of the plugin's windows, once it has opened"""

    def __init__(self, obs, title):
        self.pid = obs.process.pid
        self.title = title
        self.handle = wait_for(f'the window "{title}"', lambda: machine.windows(self.pid).get(title), 20)
        time.sleep(1)

    def control(self, name, kind="Button"):
        return find(self.pid, name, kind, self.title)

    def click(self, name, kind="Button"):
        self.control(name, kind).click()
        time.sleep(0.5)

    def edits(self):
        """The page's text fields from top to bottom, for the ones with no name of their own"""
        return machine.controls(self.pid, "Edit", self.title)

    def drop_down(self):
        """The page's one drop-down list. Not every Qt version gives it a name."""
        return machine.controls(self.pid, "ComboBox", self.title)[0]

    def choose(self, option):
        """Picks an option of the drop-down list with the arrow keys"""
        for index in range(20):
            self.drop_down().click()
            time.sleep(0.5)
            machine.press("HOME", *["DOWN"] * index, "ENTER")
            time.sleep(0.5)
            if self.drop_down().value == option:
                return
        raise AssertionError(f'The drop-down list has no option "{option}"')

    def replace_text(self, field, text):
        field.click()
        machine.replace_text(text)
        time.sleep(0.3)

    def texts(self):
        return [text.name for text in machine.controls(self.pid, "Text", self.title)]

    def shows(self, text):
        return any(text in shown for shown in self.texts())

    def screenshot(self, name):
        screenshot(name, self.handle)

    def close(self, button="Cancel"):
        self.click(button)
        time.sleep(0.5)
        assert self.title not in machine.windows(self.pid), f'{button} did not close "{self.title}"'


class PropertiesWindow(PluginWindow):
    """The plugin's settings, opened from OBS's Tools menu. OBS never finishes closing while it is open."""

    def __init__(self, obs):
        open_menu(obs, "Tools", PROPERTIES_TITLE)
        super().__init__(obs, PROPERTIES_TITLE)

    def page(self, name):
        self.click(name, "ListItem")
