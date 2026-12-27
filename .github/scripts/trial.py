import base64, ctypes, glob, io, json, os, shutil, subprocess, sys, time, traceback
sys.stdout.reconfigure(encoding="utf-8", line_buffering=True)
ctypes.windll.shcore.SetProcessDpiAwareness(2)
import websocket, win32con, win32gui, win32process, win32api
from PIL import ImageGrab
from pywinauto import Application
from pywinauto.keyboard import send_keys

APP = os.environ["APPDATA"] + "\\obs-studio"
PLUG = os.environ["PROGRAMDATA"] + "\\obs-studio\\plugins"
OBS = os.environ["PROGRAMFILES"] + "\\obs-studio\\bin\\64bit"
CFG = APP + "\\plugin_config\\replay-buffer-pro"
REC = "C:\\Clips Vidéo クリップ"   # spaces, accents and non-Latin text
PORT = 4466
TITLE = "Replay Buffer Pro Properties"
os.makedirs("shots", exist_ok=True)
fails = 0

def check(name, ok, info=""):
    global fails
    fails += not ok
    print(f"CHECK {'PASS' if ok else 'FAIL'} {name} {info}")

def step(name):
    def run(f):
        print("=== " + name)
        try: f()
        except Exception: check(name, False, traceback.format_exc())
    return run

def write(path, text):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    open(path, "w", encoding="utf-8").write(text)

def install(src):
    shutil.rmtree(PLUG + "\\replay-buffer-pro", ignore_errors=True) if src == "old" else None
    shutil.copytree(src + "\\replay-buffer-pro", PLUG + "\\replay-buffer-pro", dirs_exist_ok=True)

def windows(pid):
    out = []
    def cb(h, _):
        if win32gui.IsWindowVisible(h) and win32process.GetWindowThreadProcessId(h)[1] == pid: out.append(h)
    win32gui.EnumWindows(cb, None)
    return out

def shot(name, hwnd=None):
    time.sleep(.6)
    im = ImageGrab.grab(win32gui.GetWindowRect(hwnd) if hwnd else None).convert("RGB")
    im.save(f"shots/{name}.png")
    b = io.BytesIO(); im.save(b, "JPEG", quality=85); t = base64.b64encode(b.getvalue()).decode()
    for i in range(0, len(t), 4000): print("B64", name, t[i:i+4000])

class Obs:
    def __init__(self, scale=None):
        env = dict(os.environ)
        if scale: env["QT_SCALE_FACTOR"] = scale
        self.p = subprocess.Popen([OBS + "\\obs64.exe", "--disable-shutdown-check"], cwd=OBS, env=env)
        for _ in range(80):
            try: self.ws = websocket.create_connection(f"ws://127.0.0.1:{PORT}", timeout=20); break
            except Exception: time.sleep(.5)
        self.ws.recv(); self.ws.send(json.dumps({"op": 1, "d": {"rpcVersion": 1, "eventSubscriptions": 0}})); self.ws.recv()
        self.n = 0
        for _ in range(40):
            if self.rq("GetSceneList", quiet=True) is not None: break
            time.sleep(.5)
        time.sleep(2)
        self.log = max(glob.glob(APP + "\\logs\\*.txt"), key=os.path.getmtime)
    def rq(self, t, d=None, quiet=False):
        self.n += 1
        self.ws.send(json.dumps({"op": 6, "d": {"requestType": t, "requestId": str(self.n), "requestData": d or {}}}))
        while True:
            r = json.loads(self.ws.recv())
            if r["op"] == 7:
                s = r["d"]["requestStatus"]
                if not s["result"]:
                    if not quiet: print("request failed", t, s)
                    return None
                return r["d"].get("responseData") or {}
    def text(self): return open(self.log, encoding="utf-8", errors="replace").read()
    def main(self):
        return [h for h in windows(self.p.pid) if win32gui.GetWindowText(h).startswith("OBS ")][0]
    def quit(self):
        self.rq("StopReplayBuffer", quiet=True); time.sleep(2)
        main = self.main(); self.ws.close(); time.sleep(.5); began = time.time()
        win32gui.PostMessage(main, win32con.WM_CLOSE, 0, 0)
        try: self.p.wait(45); check("OBS exits cleanly", self.p.returncode == 0, f"code={self.p.returncode} {time.time() - began:.1f}s")
        except Exception: 
            shot("hang"); check("OBS exits cleanly", False)
            print("\n".join("TAIL " + l for l in self.text().splitlines()[-15:]))
            self.p.kill(); self.p.wait(); time.sleep(2)
        t = self.text()
        print("\n".join("LOG " + l for l in t.splitlines() if "ReplayBufferPro]" in l or "memory leaks" in l or "OBS 3" in l or "crash" in l.lower()))
    # UI
    def ui(self, hwnd): return Application(backend="uia").connect(handle=hwnd).window(handle=hwnd)
    def find(self, title, kind):
        for h in windows(self.p.pid):
            for e in self.ui(h).descendants(control_type=kind):
                if e.window_text() == title: return e
        raise Exception(f"no {kind} {title}")
    def dialog(self):
        win32gui.ShowWindow(self.main(), win32con.SW_MAXIMIZE)
        w = self.ui(self.main()); w.set_focus()
        self.find("Tools", "MenuItem").click_input(); time.sleep(.7)
        self.find(TITLE, "MenuItem").click_input(); time.sleep(1.5)
        h = [h for h in windows(self.p.pid) if win32gui.GetWindowText(h) == TITLE][0]
        self.d = h
        return self.ui(h)
    def page(self, name):
        d = self.ui(self.d)
        d.child_window(title=name, control_type="ListItem").click_input(); time.sleep(.5)
        return d
    def press(self, name): self.ui(self.d).child_window(title=name, control_type="Button").click_input(); time.sleep(.7)
    def texts(self): return [e.window_text() for e in self.ui(self.d).descendants(control_type="Text") if e.is_visible()]
    def loaded(self, src):
        s = self.rq("GetInputSettings", {"inputName": src})["inputSettings"]
        return (s.get("playlist") or [{}])[0].get("value") if src == "VLC" else s.get("local_file")
    def save(self, src, how, live=False):
        before = self.loaded(src); verdicts = self.text().count("TRIM VERDICT: ok")
        r = how()
        for _ in range(60):
            now = self.loaded(src)
            if now != before: break
            time.sleep(.25)
        time.sleep(1.2)
        st = self.rq("GetMediaInputStatus", {"inputName": src})
        ok = now != before and now and os.path.exists(now) and self.text().count("TRIM VERDICT: ok") == verdicts + 1
        if live: ok = ok and st["mediaState"] == "OBS_MEDIA_STATE_PLAYING"
        return ok, now, st, r
    def clip(self, sec):
        return lambda: self.rq("CallVendorRequest", {"vendorName": "replay-buffer-pro", "requestType": "SaveClip", "requestData": {"durationSeconds": sec}})

def f8():
    win32gui.SetForegroundWindow(note) if note else None
    win32api.keybd_event(0x77, 0, 0, 0); time.sleep(.2); win32api.keybd_event(0x77, 0, 2, 0)

write(APP + "\\global.ini", "[General]\nFirstRun=true\nEnableAutoUpdates=false\nInfoIncrement=99\n")
write(APP + "\\user.ini", "[General]\nFirstRun=true\nConfirmOnExit=false\nEnableAutoUpdates=false\nInfoIncrement=99\nHotkeyFocusType=NeverDisableHotkeys\n[Basic]\nProfile=P\nProfileDir=P\nSceneCollection=S\nSceneCollectionFile=S\nConfigOnNewProfile=false\n")
os.makedirs(REC, exist_ok=True)
write(APP + "\\basic\\profiles\\P\\basic.ini", f"[General]\nName=P\n[Output]\nMode=Simple\n[SimpleOutput]\nFilePath={REC.replace(chr(92), '/')}\nRecFormat2=mkv\nRecQuality=Stream\nVBitrate=2500\nStreamEncoder=x264\nPreset=ultrafast\nRecRB=true\nRecRBTime=60\nRecRBSize=512\nRecRBPrefix=Replay\n[Video]\nBaseCX=1280\nBaseCY=720\nOutputCX=1280\nOutputCY=720\nFPSCommon=30\n")
write(APP + "\\plugin_config\\obs-websocket\\config.json", json.dumps({"alerts_enabled": False, "auth_required": False, "first_load": False, "server_enabled": True, "server_port": PORT, "server_password": ""}))
write(CFG + "\\properties.json", json.dumps({"version": 2, "in_memory_clips": False, "custom_filenames": True, "filename_template": "%TITLE %hh-%mm-%ss", "title_fallback": "Fallback", "save_buttons": [{"seconds": 5, "label": "Quick"}, {"seconds": 10, "label": ""}, {"seconds": 45, "label": ""}, {"seconds": 90, "label": ""}]}))
write(CFG + "\\hotkey_bindings.json", json.dumps({"hotkey_0": [{"key": "OBS_KEY_F8"}]}))

subprocess.Popen(["notepad.exe"]); time.sleep(2)
note = win32gui.FindWindow("Notepad", None)
print("screen", win32api.GetSystemMetrics(0), win32api.GetSystemMetrics(1), "window:", win32gui.GetWindowText(note))

@step("control: OBS without the plugin")
def _(): Obs().quit()

@step("1.12.0 run")
def _():
    install("old"); o = Obs()
    scene = o.rq("GetSceneList")["currentProgramSceneName"]
    o.rq("SetSceneName", {"sceneName": scene, "newSceneName": "Game"})
    o.rq("CreateInput", {"sceneName": "Game", "inputName": "Notepad", "inputKind": "window_capture", "inputSettings": {"window": "Untitled - Notepad:Notepad:notepad.exe", "method": 1}})
    time.sleep(2); o.quit()
    for f in os.listdir(CFG): print("FILE", f, open(CFG + "\\" + f, encoding="utf-8").read())

install("new")
o = Obs()

@step("upgrade")
def _():
    t = o.text()
    check("1.13.0 code loaded over 1.12.0", "Plugin loaded" in t and "Loaded hotkey bindings" in t)
    d = o.dialog()
    shot("main", o.main())
    edits = [(e.window_text(), e.get_value() if hasattr(e, "get_value") else "") for e in d.descendants(control_type="Edit")]
    print("edits", edits)
    check("label and hotkey carried over", any("Quick" in str(e) for e in edits) and any("F8" in str(e) for e in edits))
    shot("p1-buttons", o.d)
    o.page("Save Method"); print(o.texts()); shot("p2-method-obs", o.d)
    o.page("Filenames"); t = o.texts(); print(t); shot("p3-filenames", o.d)
    check("filename preview shows window title", any(x.startswith("Untitled - Notepad ") for x in t))
    o.page("Instant Replay"); print(o.texts()); shot("p4-replay-nosources", o.d)
    o.page("About"); o.press("Check for updates"); time.sleep(4); print(o.texts()); shot("p5-about", o.d)
    o.press("Cancel")

@step("sources")
def _():
    o.rq("CreateScene", {"sceneName": "Replay"})
    o.rq("CreateInput", {"sceneName": "Replay", "inputName": "Replay clip", "inputKind": "ffmpeg_source", "inputSettings": {}})
    print("vlc", o.rq("CreateInput", {"sceneName": "Replay", "inputName": "VLC", "inputKind": "vlc_source", "inputSettings": {}}))
    o.rq("StartReplayBuffer"); time.sleep(14)

def choose(src, method=None):
    o.dialog()
    if method:
        o.page("Save Method"); o.ui(o.d).child_window(title=method, control_type="RadioButton").click_input(); time.sleep(.6)
        print(o.texts()); shot("p2-method-" + method.split()[1], o.d)
    d = o.page("Instant Replay")
    c = d.descendants(control_type="ComboBox")[0]; c.click_input(); time.sleep(.6); shot("p4-list", o.d)
    send_keys("{HOME}" + "{DOWN}" * (1 if src == "Replay clip" else 2) + "{ENTER}"); time.sleep(.5)
    print("combo", c.window_text(), c.legacy_properties().get("Value")); shot("p4-replay-" + src.split()[0], o.d)
    o.press("Apply"); o.press("OK")
    p = json.load(open(CFG + "\\properties.json", encoding="utf-8")); print(p)
    check(f"{src} chosen in the window is saved", p.get("clip_source_name") == src and p["filename_template"] == "%TITLE %hh-%mm-%ss" and p["save_buttons"][0]["label"] == "Quick")
    return p

def clips(src, label):
    o.rq("SetCurrentProgramScene", {"sceneName": "Game"}); time.sleep(3)  # window capture looks for its window once a second
    ok, a, st, _ = o.save(src, f8); check(f"{label}: F8 with another window focused loads clip", ok, f"{a} {st}")
    check(f"{label}: named after window", os.path.basename(a or "").startswith("Untitled - Notepad "), a)
    time.sleep(1.1)
    o.rq("SetCurrentProgramScene", {"sceneName": "Replay"}); time.sleep(1.5)
    ok, b, st, r = o.save(src, o.clip(9), live=True); check(f"{label}: next clip replaces it on air and plays", ok, f"{b} {st} {r}")
    o.ui(o.main()).set_focus(); shot("onair-" + label.replace(" ", "-"), o.main())
    try: os.rename(b, b + "x"); os.rename(b + "x", b); print("INFO loaded clip is not locked")
    except OSError as e: print("INFO loaded clip is locked while in the source:", e)
    try: os.remove(a); check(f"{label}: replaced clip is released", True)
    except OSError as e: check(f"{label}: replaced clip is released", False, e)
    o.rq("SetCurrentProgramScene", {"sceneName": "Game"}); time.sleep(1)

@step("through OBS")
def _(): choose("Replay clip"); clips("Replay clip", "through OBS")

@step("dock")
def _():
    o.ui(o.main()).set_focus(); o.find("Docks", "MenuItem").click_input(); time.sleep(.7)
    o.find("Replay Buffer Pro", "MenuItem").click_input(); time.sleep(1.5); shot("dock")
    ok, a, st, _ = o.save("Replay clip", lambda: o.find("Quick", "Button").click_input()); check("dock button saves and loads a clip", ok, f"{a} {st}")
    check("90 s button is disabled with a 60 s buffer", not any(e.is_enabled() for h in windows(o.p.pid) for e in o.ui(h).descendants(control_type="Button") if e.window_text() == "Last 90 Seconds"))
    shot("dock-after")

@step("from memory")
def _():
    p = choose("Replay clip", "Straight from memory (experimental)"); check("memory method saved", p["in_memory_clips"]); time.sleep(20)  # the ring starts filling now
    n = o.text().count("mode=memory"); clips("Replay clip", "from memory")
    check("clips came from memory", o.text().count("mode=memory") == n + 2)

@step("full buffer")
def _():
    a = o.loaded("Replay clip"); n = len(os.listdir(REC)); o.rq("SaveReplayBuffer"); time.sleep(4)
    check("full replay buffer save is not loaded", o.loaded("Replay clip") == a and len(os.listdir(REC)) == n + 1)

@step("restart")
def _():
    global o
    print("FILES", os.listdir(REC)); o.quit(); o = Obs()
    d = o.dialog(); o.page("Instant Replay"); c = d.descendants(control_type="ComboBox")[0]
    v = str(c.window_text()) + "|" + str(c.legacy_properties().get("Value")); shot("p4-after-restart", o.d); o.press("Cancel")
    check("source still selected after restart", "Replay clip" in v, v)
    o.rq("StartReplayBuffer"); time.sleep(12); clips("Replay clip", "after restart")

@step("vlc")
def _():
    if not o.rq("GetInputSettings", {"inputName": "VLC"}): print("INFO no VLC source"); return
    choose("VLC"); clips("VLC", "VLC source")

@step("scaled 150%")
def _():
    global o
    o.quit(); o = Obs("1.5"); o.dialog()
    for i, p in enumerate(["Save Buttons", "Save Method", "Filenames", "Instant Replay", "About"]): o.page(p); shot(f"s{i+1}", o.d)
    o.press("Cancel"); o.quit()
if o.p.poll() is None: shot("end"); o.quit()
print("FAILS", fails); sys.exit(fails > 0)
