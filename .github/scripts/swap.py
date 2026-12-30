"""Can the plugin's files be replaced while OBS has them loaded?"""
import ctypes, glob, os, shutil, subprocess, sys, time
sys.stdout.reconfigure(encoding="utf-8", line_buffering=True)
APP = os.environ["APPDATA"] + "\\obs-studio"
ROOT = os.environ["PROGRAMDATA"] + "\\obs-studio\\plugins"
PLUG = ROOT + "\\replay-buffer-pro"
DLL = PLUG + "\\bin\\64bit\\replay-buffer-pro.dll"
BIN = os.environ["PROGRAMFILES"] + "\\obs-studio\\bin\\64bit"
fails = 0

def check(name, ok, info=""):
    global fails
    fails += not ok
    print("CHECK", "PASS" if ok else "FAIL", name, info)

def attempt(f):
    try: f(); return None
    except OSError as e: return e

def write(path, text):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    open(path, "w", encoding="utf-8").write(text)

def start():
    old = set(glob.glob(APP + "\\logs\\*.txt"))
    p = subprocess.Popen([BIN + "\\obs64.exe", "--disable-shutdown-check"], cwd=BIN)
    for _ in range(80):
        time.sleep(.5)
        new = set(glob.glob(APP + "\\logs\\*.txt")) - old
        if new and "Plugin loaded" in open(max(new), encoding="utf-8", errors="replace").read(): break
    time.sleep(4)
    return p, max(new) if new else None

def stop(p):
    subprocess.run(["taskkill", "/PID", str(p.pid)], capture_output=True)  # WM_CLOSE, not a kill
    try: return p.wait(40)
    except subprocess.TimeoutExpired: p.kill(); p.wait(); return "hang"

def plugin_lines(log):
    return [l for l in open(log, encoding="utf-8", errors="replace").read().splitlines() if "replay" in l.lower()]

def loaded_path(p):
    out = subprocess.run(["powershell", "-c", f"(Get-Process -Id {p.pid}).Modules | ? ModuleName -like 'replay-buffer-pro*' | % FileName"], capture_output=True, text=True).stdout
    return out.strip()

write(APP + "\\global.ini", "[General]\nFirstRun=true\nEnableAutoUpdates=false\nInfoIncrement=99\n")
write(APP + "\\user.ini", "[General]\nFirstRun=true\nConfirmOnExit=false\nEnableAutoUpdates=false\nInfoIncrement=99\n[Basic]\nProfile=P\nProfileDir=P\nSceneCollection=S\nSceneCollectionFile=S\nConfigOnNewProfile=false\n")
write(APP + "\\basic\\profiles\\P\\basic.ini", "[General]\nName=P\n[Output]\nMode=Simple\n[Video]\nBaseCX=1280\nBaseCY=720\nOutputCX=1280\nOutputCY=720\n")
shutil.copytree("1.12.0\\replay-buffer-pro", PLUG)
size_old, size_new = os.path.getsize(DLL), os.path.getsize("1.13.0\\replay-buffer-pro\\bin\\64bit\\replay-buffer-pro.dll")
print("sizes", size_old, size_new)
print(subprocess.run(["icacls", ROOT], capture_output=True, text=True).stdout)

p, log = start()
check("OBS loaded 1.12.0", bool(log) and p.poll() is None and loaded_path(p).lower() == DLL.lower(), loaded_path(p))
e = attempt(lambda: shutil.copyfile("1.13.0\\replay-buffer-pro\\bin\\64bit\\replay-buffer-pro.dll", DLL)); check("overwriting the loaded DLL is refused", e is not None, e)
e = attempt(lambda: os.remove(DLL)); check("deleting the loaded DLL is refused", e is not None, e)
e = attempt(lambda: (os.rename(PLUG, PLUG + "-x"), os.rename(PLUG + "-x", PLUG))); print("INFO renaming the whole folder:", e or "works")
e = attempt(lambda: os.rename(DLL, DLL + ".old")); check("renaming the loaded DLL works", e is None, e)
e = attempt(lambda: shutil.copytree("1.13.0\\replay-buffer-pro", PLUG, dirs_exist_ok=True)); check("the new files go in beside it", e is None and os.path.getsize(DLL) == size_new, e)
e = attempt(lambda: os.remove(DLL + ".old")); check("the old DLL can't be deleted yet", e is not None, e)
time.sleep(5); check("OBS keeps running", p.poll() is None)
code = stop(p); check("OBS exits cleanly", code == 0, code)

p, log = start()
check("OBS loads the new DLL", bool(log) and p.poll() is None and loaded_path(p).lower() == DLL.lower() and os.path.getsize(DLL) == size_new, loaded_path(p))
print("\n".join("LOG " + l for l in plugin_lines(log)))
e = attempt(lambda: os.remove(DLL + ".old")); check("the old DLL can be deleted after the restart", e is None, e)

# Interrupted: the old DLL is renamed and nothing took its place
os.rename(DLL, DLL + ".old"); code = stop(p); check("second exit is clean", code == 0, code)
p, log = start(); print("INFO no DLL, only .old: OBS loads", repr(loaded_path(p))); stop(p)
print("FAILS", fails); sys.exit(fails > 0)
