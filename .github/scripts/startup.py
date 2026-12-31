"""Checks the startup update dialog of a 1.12.0-labelled build, up to installing the released 1.14.0, inside real OBS, on Windows or macOS."""
import base64, glob, io, os, shutil, stat, subprocess, sys, time, traceback
sys.stdout.reconfigure(encoding="utf-8", line_buffering=True)
WIN = os.name == "nt"
HOME = os.path.expanduser("~")
APP = os.environ["APPDATA"] + "\\obs-studio" if WIN else HOME + "/Library/Application Support/obs-studio"
PLUGINS = os.environ["PROGRAMDATA"] + "\\obs-studio\\plugins" if WIN else APP + "/plugins"
NAME = "replay-buffer-pro" if WIN else "replay-buffer-pro.plugin"
PLUG = os.path.join(PLUGINS, NAME)
BIN = os.path.join(PLUG, "bin/64bit/replay-buffer-pro.dll" if WIN else "Contents/MacOS/replay-buffer-pro")
OBS = os.environ["PROGRAMFILES"] + "\\obs-studio\\bin\\64bit\\obs64.exe" if WIN else "/Applications/OBS.app/Contents/MacOS/OBS"
CFG = APP + "/plugin_config/replay-buffer-pro"
BUILT = os.path.join("release/RelWithDebInfo", NAME)
fails = 0

def check(name, ok, info=""):
    global fails
    fails += not ok
    print("CHECK", "PASS" if ok else "FAIL", name, info)

def write(path, text):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    open(path, "w", encoding="utf-8").write(text)

def install():
    shutil.rmtree(PLUG, ignore_errors=True); shutil.copytree(BUILT, PLUG, symlinks=True)

def data(path): return open(path, "rb").read()
def tree(): return sorted(os.path.relpath(os.path.join(d, f), PLUG) for d, _, fs in os.walk(PLUG) for f in fs if not f.endswith(".pdb"))

class Obs:
    def __init__(self, trial=""):
        old = set(glob.glob(APP + "/logs/*.txt")); time.sleep(1.1)
        self.p = subprocess.Popen([OBS, "--multi", "--disable-shutdown-check"], cwd=os.path.dirname(OBS), env=dict(os.environ, RBP_TRIAL=trial, RBP_SHOTS=os.path.abspath(".")), stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        self.log = None
        for _ in range(100):
            time.sleep(.4)
            new = set(glob.glob(APP + "/logs/*.txt")) - old
            if new: self.log = max(new)
            if "Registered hotkey" in self.text(): break
        self.loaded = "[ReplayBufferPro] Plugin loaded" in self.text()
        time.sleep(2)
    def text(self): return open(self.log, encoding="utf-8", errors="replace").read() if self.log else ""
    def wait(self, what, seconds=40):
        for _ in range(seconds * 4):
            if what in self.text(): return True
            time.sleep(.25)
        return False
    def quit(self):
        if WIN:
            import win32gui, win32process # The main window only, so an open dialog stays open
            found = [] # A callback that returns False would stop the listing
            win32gui.EnumWindows(lambda h, _: found.append(h), None)
            for h in found:
                if win32gui.IsWindowVisible(h) and win32process.GetWindowThreadProcessId(h)[1] == self.p.pid and win32gui.GetWindowText(h).startswith("OBS "):
                    print("INFO closing", win32gui.GetWindowText(h)); win32gui.PostMessage(h, 16, 0, 0)
        else: subprocess.run(["osascript", "-e", 'tell application "OBS" to quit'], capture_output=True, timeout=20)
        try: code = self.p.wait(25)
        except subprocess.TimeoutExpired: self.p.kill(); self.p.wait(); code = "hang"
        if code: print("INFO exit code", code)
        print("\n".join("LOG " + l for l in self.text().splitlines() if "UPDATE" in l or "TRIAL" in l or "newer libobs" in l))
        return code

def step(name):
    def run(f):
        print("=== " + name)
        try: f()
        except Exception: check(name, False, traceback.format_exc()); subprocess.run(["taskkill", "/IM", "obs64.exe", "/F"] if WIN else ["pkill", "-9", "OBS"])
    return run

write(APP + "/global.ini", "[General]\nFirstRun=true\nEnableAutoUpdates=false\nInfoIncrement=99\nMacOSPermissionsDialogLastShown=99\n")
write(APP + "/user.ini", "[General]\nFirstRun=true\nConfirmOnExit=false\nEnableAutoUpdates=false\nInfoIncrement=99\nMacOSPermissionsDialogLastShown=99\n[Basic]\nProfile=P\nProfileDir=P\nSceneCollection=S\nSceneCollectionFile=S\nConfigOnNewProfile=false\n")
write(APP + "/basic/profiles/P/basic.ini", "[General]\nName=P\n[Output]\nMode=Simple\n[Video]\nBaseCX=1280\nBaseCY=720\nOutputCX=1280\nOutputCY=720\n")
os.makedirs(PLUGINS, exist_ok=True)
built = data(os.path.join(BUILT, "bin/64bit/replay-buffer-pro.dll" if WIN else "Contents/MacOS/replay-buffer-pro"))

import json
def props(on=True, **more): write(CFG + "/properties.json", json.dumps(dict(version=2, **({"check_updates_at_startup": True} if on else {}), **more)))
def stored(): return json.load(open(CFG + "/properties.json", encoding="utf-8"))
def picture(name):
    t = base64.b64encode(data(name + ".png")).decode()
    for i in range(0, len(t), 4000): print("B64", name, t[i:i+4000])
SHOWN = "TRIAL dialog shown"

@step("off by default")
def _():
    install(); props(on=False); o = Obs("show"); check("plugin loaded", o.loaded); time.sleep(8)
    check("off: no request and no dialog", "UPDATE" not in o.text() and SHOWN not in o.text()); o.quit()

@step("not now")
def _():
    props(); o = Obs("later"); check("dialog shows", o.wait("TRIAL press Not now")); time.sleep(1)
    check("not now: nothing stored", "hidden_update" not in stored()); check("not now: clean exit", o.quit() == 0); picture("available")

@step("exit with the dialog open")
def _():
    o = Obs("show"); check("dialog is back at the next start", o.wait(SHOWN)); time.sleep(2); check("open dialog: clean exit", o.quit() == 0)

@step("hide until next version")
def _():
    o = Obs("hide"); check("hide pressed", o.wait("TRIAL press Hide")); time.sleep(1)
    check("hidden version stored", stored().get("hidden_update") == "1.14.0", stored().get("hidden_update")); o.quit()
    o = Obs("show"); check("hidden: not shown", o.wait("not shown reason=hidden") and SHOWN not in o.text()); o.quit()
    props(hidden_update="1.13.0"); o = Obs("show"); check("a newer version than the hidden one shows", o.wait(SHOWN)); o.quit()

@step("cancel a download")
def _():
    props(); before = tree(); o = Obs("cancel"); check("cancel pressed", o.wait("TRIAL cancelled=1")); time.sleep(4)
    check("cancel: plugin untouched", data(BIN) == built and tree() == before and "UPDATE: installed" not in o.text(), tree())
    check("cancel: clean exit", o.quit() == 0)

@step("update")
def _():
    props()
    if WIN:
        import ctypes; ctypes.windll.shcore.SetProcessDpiAwareness(2)
        import win32gui
        from pywinauto import Application
        o = Obs("show"); check("dialog shows", o.wait(SHOWN)); time.sleep(2)
        d = win32gui.FindWindow(None, "Replay Buffer Pro Update"); w = Application(backend="uia").connect(handle=d).window(handle=d)
        w.child_window(title="Update to 1.14.0", control_type="Button").click_input()
        ok = o.wait("TRIAL dialog says close")
    else:
        o = Obs("update"); ok = o.wait("TRIAL dialog says close")
    check("Update in the dialog installs it", ok and "UPDATE: installed version=1.14.0" in o.text()); picture("installed")
    check("OBS keeps running", o.p.poll() is None); check("new library in place", data(BIN) != built)
    if WIN: check("identical to the released file", data(BIN) == data("1.14.0/replay-buffer-pro/bin/64bit/replay-buffer-pro.dll"))
    else:
        v = subprocess.run(["defaults", "read", PLUG + "/Contents/Info", "CFBundleShortVersionString"], capture_output=True, text=True).stdout.strip(); check("bundle says 1.14.0", v == "1.14.0", v)
    check("installed, dialog open: clean exit", o.quit() == 0)

@step("restart")
def _():
    o = Obs(); check("the released 1.14.0 loads in OBS", o.loaded and data(BIN) != built); o.quit()
    left = [f for f in tree() if ".rbp-" in f] + [f for f in os.listdir(CFG) if f == "replaced.plugin" or f.startswith("update-")]
    check("the next start removes leftovers", not left, left)
print("FAILS", fails); sys.exit(fails > 0)
