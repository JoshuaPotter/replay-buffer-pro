"""Updates a 1.12.0-labelled build of the branch to the released 1.14.0, inside real OBS, on Windows or macOS."""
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
        self.p = subprocess.Popen([OBS, "--multi", "--disable-shutdown-check"], cwd=os.path.dirname(OBS), env=dict(os.environ, RBP_TRIAL=trial), stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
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
        subprocess.run(["taskkill", "/PID", str(self.p.pid)] if WIN else ["osascript", "-e", 'tell application "OBS" to quit'], capture_output=True, timeout=20)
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

for mode, expect in (("badsum", 'error="checksum mismatch"'), ("cancel", "TRIAL done cancelled")):
    @step(mode)
    def _():
        install(); before = tree(); o = Obs(mode); check(f"{mode}: plugin loaded", o.loaded)
        check(f"{mode}: stops with the right reason", o.wait("TRIAL done") and expect in o.text()); time.sleep(2)
        check(f"{mode}: plugin untouched", data(BIN) == built and tree() == before, tree())
        o.quit(); check(f"{mode}: no work folder left", not glob.glob(CFG + "/update-*"), os.listdir(CFG))

@step("folder that can't be written to")
def _():
    install(); before = tree()
    lock = os.path.dirname(BIN) if WIN else PLUGINS
    if WIN: subprocess.run(["icacls", lock, "/deny", "Everyone:(WD,AD,DC,DE)"], check=True, capture_output=True)
    else: os.chmod(lock, 0o555)
    try:
        o = Obs("ok"); o.wait("TRIAL done"); check("unwritable: update refused", 'pending=\n' in o.text().replace("\r", "") and 'error=""' not in o.text())
        o.quit()
    finally:
        if WIN: subprocess.run(["icacls", lock, "/remove:d", "Everyone"], check=True, capture_output=True)
        else: os.chmod(lock, 0o755)
    check("unwritable: plugin untouched", data(BIN) == built and tree() == before, tree())

@step("update")
def _():
    install()
    if WIN:
        import ctypes; ctypes.windll.shcore.SetProcessDpiAwareness(2)
        import win32gui, win32con, win32process
        from PIL import ImageGrab
        from pywinauto import Application
        o = Obs()
        def windows():
            out = []
            win32gui.EnumWindows(lambda h, _: out.append(h) if win32gui.IsWindowVisible(h) and win32process.GetWindowThreadProcessId(h)[1] == o.p.pid else None, None)
            return out
        ui = lambda h: Application(backend="uia").connect(handle=h).window(handle=h)
        def find(title, kind):
            for h in windows():
                for e in ui(h).descendants(control_type=kind):
                    if e.window_text() == title: return e
            raise Exception(f"no {kind} {title}")
        def shot(name):
            time.sleep(.5); b = io.BytesIO(); ImageGrab.grab(win32gui.GetWindowRect(d)).convert("RGB").save(b, "PNG"); t = base64.b64encode(b.getvalue()).decode()
            for i in range(0, len(t), 4000): print("B64", name, t[i:i+4000])
        def status(): return [e.window_text() for e in ui(d).descendants(control_type="Text") if any(k in e.window_text() for k in ("ersion", "latest", "Restart"))]
        title = "Replay Buffer Pro Properties"
        main = [h for h in windows() if win32gui.GetWindowText(h).startswith("OBS ")][0]
        ui(main).set_focus(); find("Tools", "MenuItem").click_input(); time.sleep(.7); find(title, "MenuItem").click_input(); time.sleep(1.5)
        d = [h for h in windows() if win32gui.GetWindowText(h) == title][0]
        find("Updates", "ListItem").click_input(); time.sleep(.5)
        find("Check for updates", "Button").click_input(); o.wait("update=yes"); time.sleep(2); print("STATUS", status()); shot("available")
        find("Update to 1.14.0", "Button").click_input(); ok = o.wait("UPDATE: installed"); time.sleep(1); print("STATUS", status()); shot("installed")
        check("clicking Update installs it", ok and any("Restart OBS" in s for s in status()))
        find("Cancel", "Button").click_input(); time.sleep(1)
        ui(main).set_focus(); find("Tools", "MenuItem").click_input(); time.sleep(.7); find(title, "MenuItem").click_input(); time.sleep(1.5)
        d = [h for h in windows() if win32gui.GetWindowText(h) == title][0]
        find("Updates", "ListItem").click_input(); time.sleep(.5); print("STATUS", status())
        check("reopened window still says to restart", any("Restart OBS" in s for s in status()) and not find("Check for updates", "Button").is_enabled())
        find("Cancel", "Button").click_input(); time.sleep(1)
    else:
        o = Obs("ok"); check("update installs", o.wait("TRIAL done") and 'error="" pending=1.14.0' in o.text())
    check("OBS keeps running", o.p.poll() is None); time.sleep(2)
    print("TREE", tree(), os.listdir(PLUGINS), os.listdir(CFG))
    check("new library in place", data(BIN) != built)
    if WIN: check("identical to the released file", data(BIN) == data("1.14.0/replay-buffer-pro/bin/64bit/replay-buffer-pro.dll"))
    else:
        print(subprocess.run(["codesign", "-dv", "--verbose=2", PLUG], capture_output=True, text=True).stderr)
        print(subprocess.run(["xattr", "-lr", PLUG], capture_output=True, text=True).stdout[:500])
        v = subprocess.run(["defaults", "read", PLUG + "/Contents/Info", "CFBundleShortVersionString"], capture_output=True, text=True).stdout.strip(); check("bundle says 1.14.0", v == "1.14.0", v)
    check("exits cleanly after the swap", o.quit() == 0)

@step("control: exit with the window left open, no update")
def _():
    if not WIN: return
    from pywinauto import Application
    import win32gui, win32process
    keep = PLUG + "-keep"; os.rename(PLUG, keep); install(); o = Obs()
    try:
        w = Application(backend="uia").connect(process=o.p.pid); m = w.window(title_re="^OBS ")
        m.set_focus(); m.child_window(title="Tools", control_type="MenuItem").click_input(); time.sleep(.7)
        m.child_window(title="Replay Buffer Pro Properties", control_type="MenuItem").click_input(); time.sleep(1.5)
        print("INFO exit with the window open, no update involved:", o.quit())
    finally: shutil.rmtree(PLUG); os.rename(keep, PLUG)

@step("restart")
def _():
    o = Obs(); check("the released 1.14.0 loads in OBS", o.loaded and data(BIN) != built); o.quit()

@step("leftovers")
def _():
    left = [f for f in tree() if ".rbp-" in f] + [f for f in os.listdir(CFG) if f in ("replaced.plugin",) or f.startswith("update-")]
    print("INFO left behind", left); check("the old version was kept until a restart", bool(left))
    # 1.14.0 has no updater to clean up after itself, so put the branch's build back without clearing the folder
    if WIN: shutil.copyfile(os.path.join(BUILT, "bin/64bit/replay-buffer-pro.dll"), BIN)
    else: install()
    os.makedirs(CFG + "/update-abandoned", exist_ok=True)
    o = Obs(); o.quit()
    left = [f for f in tree() if ".rbp-" in f] + [f for f in os.listdir(CFG) if f == "replaced.plugin" or f.startswith("update-")]
    check("the next start removes leftovers", not left, left)
print("FAILS", fails); sys.exit(fails > 0)
