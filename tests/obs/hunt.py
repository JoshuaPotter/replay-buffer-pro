import sys, time, os, glob
from pathlib import Path
import machine, ui
from obs import *
mode, minutes = sys.argv[1], float(sys.argv[2])
B=[{"seconds": 3, "label": "Three"}]
if mode != "none": machine.install(Path(os.environ["NEW_PACKAGE"]))
end=time.time()+minutes*60; n=bad=0
while time.time()<end:
    n+=1
    machine.RECORDINGS.mkdir(parents=True, exist_ok=True)
    for f in machine.RECORDINGS.iterdir(): f.unlink()
    configure(machine.RECORDINGS, "hybrid_mp4", properties=None if mode=="none" else {"in_memory_clips": mode=="memory","save_buttons":B})
    before=set(CRASHES.glob("*.txt"))
    try:
        with Obs() as obs:
            if mode!="none": ui.show_dock(obs)
            obs.add_color("Black",0xFF000000); obs.start_buffer(); time.sleep(5); obs.add_color("White",0xFFFFFFFF)
            for _ in range(2):
                if mode=="none": obs.request("SaveReplayBuffer"); time.sleep(1.5)
                else: print(obs.verdict_after(lambda: obs.save_clip(durationSeconds=3))[:30])
            if mode!="none": obs.verdict_after(ui.dock_button(obs,"Save Replay Buffer").click)
    except Exception as e:
        bad+=1; print(f"HUNT {mode} #{n}: {e!r}", flush=True)
        for c in set(CRASHES.glob("*.txt"))-before:
            t=c.read_text(errors="replace"); print("CRASHLOG"); print(t[:9000])
            i=t.find("replay-buffer-pro"); print("PLUGIN AT",[l for l in t.splitlines() if "replay-buffer" in l][:20])
        print("OBSLOG TAIL"); print("\n".join(obs.log().splitlines()[-40:]))
        if bad>=3: break
print(f"HUNT TOTAL {mode}: {bad} of {n} failed", flush=True)
