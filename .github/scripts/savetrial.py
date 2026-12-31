"""Temporary: saves clips in real OBS with the plugin built from develop ("old") and with the save speedups ("new")."""
import glob, json, os, re, shutil, signal, statistics, subprocess, sys, time, traceback
import websocket
sys.stdout.reconfigure(encoding="utf-8", line_buffering=True)
WIN, MAC = os.name == "nt", sys.platform == "darwin"
HOME = os.path.expanduser("~")
APP = os.environ["APPDATA"] + "\\obs-studio" if WIN else HOME + ("/Library/Application Support/obs-studio" if MAC else "/.config/obs-studio")
PLUGINS = os.environ["PROGRAMDATA"] + "\\obs-studio\\plugins" if WIN else APP + "/plugins"
NAME = "replay-buffer-pro.plugin" if MAC else "replay-buffer-pro"
PLUG = os.path.join(PLUGINS, NAME)
OBS = os.environ["PROGRAMFILES"] + "\\obs-studio\\bin\\64bit\\obs64.exe" if WIN else "/Applications/OBS.app/Contents/MacOS/OBS" if MAC else "/usr/local/bin/obs"
ROOT = os.getcwd().replace("\\", "/")
REC, MEDIA, OUT = ROOT + "/rec clips", ROOT + "/media", ROOT + "/out"
PORT = 4466
FILL = int(os.environ.get("FILL", "36"))
CONFIGS = os.environ.get("CONFIGS", "mkv:obs mp4:obs fragmented_mp4:obs mkv:mem mp4:mem fragmented_mp4:mem").split()
EXE = ".exe" if WIN else ""
fails, results = 0, {}
if WIN: os.environ["PATH"] = os.path.dirname(OBS) + ";" + os.environ["PATH"]

def check(name, ok, info=""):
    global fails
    fails += not ok
    print("CHECK", "PASS" if ok else "FAIL", name, info)

def step(name):
    def run(f):
        print("=== " + name)
        try: f()
        except Exception: check(name, False, traceback.format_exc())
    return run

def write(path, text):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    open(path, "w", encoding="utf-8").write(text)

def run(*args, timeout=300):
    r = subprocess.run(args, capture_output=True, text=True, encoding="utf-8", errors="replace", timeout=timeout)
    return r.returncode, r.stdout.strip(), r.stderr.strip()

def tool(build, *args):
    code, out, err = run(os.path.join(ROOT, "savetest-" + build + EXE), *map(str, args))
    if code: raise Exception(f"savetest-{build} {args} exit {code} {out[-500:]} {err[-1000:]}")
    return out

def ff(*args): return run("ffmpeg", "-v", "error", "-y", "-nostdin", *args)

def differing(a, b):
    a, b = open(a, "rb").read(), open(b, "rb").read()
    return f"sizes {len(a)} {len(b)}" if len(a) != len(b) else sum(x != y for i in range(0, len(a), 65536) if a[i:i+65536] != b[i:i+65536] for x, y in zip(a[i:i+65536], b[i:i+65536]))

def packets(path): return ff("-i", path, "-map", "0", "-c", "copy", "-copyts", "-f", "framemd5", "-")[1]

def same_trims(source, seconds=30):
    """The same recording trimmed by the old and new code"""
    ext = source.rsplit(".", 1)[1]; o = [f"{OUT}/t-{n}.{ext}" for n in ("old", "old2", "new")]
    print("old", tool("old", "trim", source, o[0], seconds, 0, 9, 0)); tool("old", "trim", source, o[1], seconds, 0, 1, 0)
    print("new", tool("new", "trim", source, o[2], seconds, 0, 9, 0))
    control, diff, a, b = differing(o[0], o[1]), differing(o[0], o[2]), packets(o[0]), packets(o[2])
    n = a.count("\n")
    check(f"same trim of {os.path.basename(source)}", n > 100 and a == b and isinstance(diff, int) and (diff == 0 if control == 0 else diff <= 100), f"packets={n} bytes differing: old/new {diff}, old/old {control}")
    for f in o: os.remove(f)

class Obs:
    def __init__(self):
        self.p = subprocess.Popen([OBS, "--multi", "--disable-shutdown-check"], cwd=os.path.dirname(OBS), stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        self.ws = None
        for _ in range(100):
            try: self.ws = websocket.create_connection(f"ws://127.0.0.1:{PORT}", timeout=30); break
            except Exception: time.sleep(.5)
        if not self.ws: self.p.kill(); raise Exception("OBS did not open its WebSocket server")
        self.ws.recv(); self.ws.send(json.dumps({"op": 1, "d": {"rpcVersion": 1, "eventSubscriptions": 0}})); self.ws.recv()
        self.n = 0
        for _ in range(60):
            if self.rq("GetSceneList", quiet=True): break
            time.sleep(.5)
        self.log = max(glob.glob(APP + "/logs/*.txt"), key=os.path.getmtime)
    def rq(self, t, d=None, quiet=False):
        self.n += 1
        self.ws.send(json.dumps({"op": 6, "d": {"requestType": t, "requestId": str(self.n), "requestData": d or {}}}))
        while True:
            r = json.loads(self.ws.recv())
            if r["op"] == 7:
                if not r["d"]["requestStatus"]["result"]:
                    if not quiet: print("request failed", t, r["d"]["requestStatus"])
                    return None
                return r["d"].get("responseData") or {}
    def text(self): return open(self.log, encoding="utf-8", errors="replace").read()
    def quit(self):
        self.rq("StopReplayBuffer", quiet=True); time.sleep(2); self.ws.close(); time.sleep(.5)
        if WIN: subprocess.run(["taskkill", "/PID", str(self.p.pid)], capture_output=True)
        elif MAC: subprocess.run(["osascript", "-e", 'tell application "OBS" to quit'], capture_output=True, timeout=20)
        else: self.p.send_signal(signal.SIGINT)
        try: return self.p.wait(40)
        except subprocess.TimeoutExpired: self.p.kill(); self.p.wait(); return "hang"

def ms(line):
    h, m, s = line.split(": ", 1)[0].split(":"); return (int(h) * 3600 + int(m) * 60 + float(s)) * 1000

def configure(fmt, mem):
    write(APP + "/global.ini", "[General]\nFirstRun=true\nEnableAutoUpdates=false\nInfoIncrement=99\nMacOSPermissionsDialogLastShown=99\n[Basic]\nProfile=P\nProfileDir=P\n")
    write(APP + "/user.ini", "[General]\nFirstRun=true\nConfirmOnExit=false\nEnableAutoUpdates=false\nInfoIncrement=99\nMacOSPermissionsDialogLastShown=99\n[Basic]\nProfile=P\nProfileDir=P\nSceneCollection=S\nSceneCollectionFile=S\nConfigOnNewProfile=false\n")
    write(APP + "/basic/profiles/P/basic.ini", f"[General]\nName=P\n[Output]\nMode=Simple\n[SimpleOutput]\nFilePath={REC}\nRecFormat2={fmt}\nRecQuality=Stream\nVBitrate=20000\nStreamEncoder=x264\nPreset=ultrafast\nRecRB=true\nRecRBTime=60\nRecRBSize=2048\nRecRBPrefix=Replay\n[Video]\nBaseCX=1280\nBaseCY=720\nOutputCX=1280\nOutputCY=720\nFPSCommon=30\n")
    write(APP + "/plugin_config/obs-websocket/config.json", json.dumps({"alerts_enabled": False, "auth_required": False, "first_load": False, "server_enabled": True, "server_port": PORT, "server_password": ""}))
    write(APP + "/plugin_config/replay-buffer-pro/properties.json", json.dumps({"version": 2, "in_memory_clips": mem, "save_buttons": [{"seconds": 30, "label": ""}, {"seconds": 5, "label": ""}]}))

def obs_run(build, fmt, method):
    key = f"{build} {fmt} {method}"; mem = method == "mem"
    shutil.rmtree(REC, ignore_errors=True); os.makedirs(REC)
    shutil.rmtree(PLUG, ignore_errors=True); shutil.copytree(f"plugin-{build}/{NAME}", PLUG, symlinks=True)
    configure(fmt, mem); o = Obs()
    try:
        scene = o.rq("GetSceneList")["currentProgramSceneName"]
        o.rq("CreateInput", {"sceneName": scene, "inputName": "vid", "inputKind": "ffmpeg_source", "inputSettings": {"is_local_file": True, "local_file": MEDIA + "/src.mkv", "looping": True}}, quiet=True)
        o.rq("StartReplayBuffer"); time.sleep(FILL); wanted = [30, 5] * 4
        for i, sec in enumerate(wanted):
            r = o.rq("CallVendorRequest", {"vendorName": "replay-buffer-pro", "requestType": "SaveClip", "requestData": {"durationSeconds": sec}})
            for _ in range(120):
                if o.text().count("TRIM VERDICT") > i: break
                time.sleep(.25)
            time.sleep(1.5)
        stats = o.rq("GetStats"); full = None
        if not mem:
            before = set(os.listdir(REC)); o.rq("SaveReplayBuffer"); time.sleep(5)
            full = [f for f in os.listdir(REC) if f not in before]
    finally: code = o.quit()
    lines = [l for l in o.text().splitlines() if "ReplayBufferPro]" in l]; pick = lambda *k: [l for l in lines if any(x in l for x in k)]
    ok = pick("TRIM VERDICT: ok"); press = pick("SAVE STATE: armed", "SAVE STATE: capturing"); work = pick("Trimming replay buffer save", "Writing 30 second", "Writing 5 second")
    good = len(ok) == 8 and all(("mode=memory" in l) == mem for l in ok)
    check(f"{key}: 8 clips saved", good, "" if good else "\n".join(lines))
    check(f"{key}: OBS exits cleanly", code == 0, code)
    leaks = re.findall(r"memory leaks: (\d+)", o.text()); check(f"{key}: no memory leaks", leaks in (["0"], []), leaks)
    print("INFO", key, "OBS", re.findall(r"OBS (\d\S+)", o.text())[:1], "fps", round(stats["activeFps"], 1), "skipped", stats["outputSkippedFrames"], "warnings", pick("rror", "arning"))
    if not good: return
    ready = [ms(v) - ms(p) for v, p in zip(ok, press)]; took = [ms(v) - ms(w) for v, w in zip(ok, work)]
    results[key] = dict(ready30=ready[::2], work30=took[::2], ready5=ready[1::2], work5=took[1::2]); print("TIMES", key, results[key])
    clips = [re.search(r"file='(.*?)' requested", l).group(1) for l in ok]
    left = sorted(os.listdir(REC)); check(f"{key}: only the clips are left", len(left) == 8 + bool(full), left)
    for sec, clip in zip(wanted, clips):
        c, out, err = run("ffprobe", "-v", "error", "-show_entries", "format=duration:stream=codec_type,start_time", "-of", "json", clip); j = json.loads(out)
        length = float(j["format"]["duration"]); starts = [float(s["start_time"]) for s in j["streams"]]
        c, frames, err = run("ffmpeg", "-v", "error", "-nostdin", "-i", clip, "-map", "0", "-f", "null", "-")
        first = run("ffprobe", "-v", "error", "-select_streams", "v", "-read_intervals", "%+#1", "-show_entries", "packet=flags", "-of", "csv=p=0", clip)[1]
        said = float(re.search(r"actual=([\d.]+)s", [l for l in ok if clip in l][0]).group(1))
        check(f"{key}: {sec}s clip plays", c == 0 and not err and "K" in first and sec - .2 <= length <= sec + 10 and abs(said - length) < .3 and max(starts) - min(starts) < .1, f"length {length:.2f} logged {said} starts {starts} {err[:300]}")
    if full and build == "new": same_trims(REC + "/" + full[0]); same_trims(REC + "/" + full[0], 5)

shutil.rmtree(OUT, ignore_errors=True); os.makedirs(OUT); os.makedirs(MEDIA, exist_ok=True); os.makedirs(PLUGINS, exist_ok=True)

@step("media")
def _():
    print(ff("-f", "lavfi", "-i", "testsrc2=s=1280x720:r=60,noise=alls=60:allf=t", "-f", "lavfi", "-i", "sine=440", "-f", "lavfi", "-i", "sine=880", "-map", "0", "-map", "1", "-map", "2", "-t", "10", "-c:v", "libx264", "-preset", "veryfast", "-b:v", "40M", "-minrate", "40M", "-maxrate", "40M", "-bufsize", "40M", "-g", "120", "-bf", "2", "-pix_fmt", "yuv420p", "-c:a", "aac", "-b:a", "160k", MEDIA + "/h.mkv"))
    print(ff("-f", "lavfi", "-i", "testsrc2=s=1280x720:r=30,noise=alls=30:allf=t", "-f", "lavfi", "-i", "sine=440", "-t", "10", "-c:v", "libx264", "-preset", "ultrafast", "-b:v", "8M", "-pix_fmt", "yuv420p", "-c:a", "aac", MEDIA + "/src.mkv"))
    for e in ("mkv", "mp4"): print(ff("-stream_loop", "11", "-i", MEDIA + "/h.mkv", "-map", "0", "-c", "copy", MEDIA + "/two-minutes." + e))

@step("random captures, old against new")
def _():
    a, b = tool("old", "fuzz", 300), tool("new", "fuzz", 300); n = a.count("\n")
    check("random captures match", a == b and n > 5000, f"{n} captures")

@step("taking clips from memory")
def _():
    for args in ((5, 60), (60, 1800)):
        for build in ("old", "new", "old", "new"): print(build, tool(build, "ring", MEDIA + "/h.mkv", *args))

@step("writing clips from memory")
def _():
    for e in ("mkv", "mp4"):
        o = [f"{OUT}/c-{n}.{e}" for n in ("old", "old2", "new")]
        print("old", tool("old", "clip", MEDIA + "/two-minutes.mkv", o[0], 60, 5)); tool("old", "clip", MEDIA + "/two-minutes.mkv", o[1], 60, 1)
        print("new", tool("new", "clip", MEDIA + "/two-minutes.mkv", o[2], 60, 5))
        control, diff = differing(o[0], o[1]), differing(o[0], o[2])
        check(f"same {e} clip from memory", isinstance(diff, int) and (diff == 0 if control == 0 else diff <= 100) and packets(o[0]) == packets(o[2]), f"bytes differing: old/new {diff}, old/old {control}")
        for f in o: os.remove(f)

@step("trims")
def _(): same_trims(MEDIA + "/two-minutes.mkv"); same_trims(MEDIA + "/two-minutes.mp4")

for config in CONFIGS:
    fmt, method = config.split(":")
    for build in ("old", "new"):
        step(f"OBS: {build} {fmt} {method}")(lambda: obs_run(build, fmt, method))
print("RESULTS", json.dumps(results)); print("FAILS", fails); sys.exit(fails > 0)
