"""What is heard in spite of NULL, and what happens when the window comes back to the front."""
import json, subprocess, time
import measure as m
B = r"..\repro\bin\field-breakable.exe"
out = {}
kept = m.save()
try:
    m.start()
    for name, flags in (("good", []), ("children-null", ["children-null"])):
        out["typing, " + name] = [m.run([B, *flags], ["x", "backspace", "backspace"], .45) for _ in range(3)]
        print(name, out["typing, " + name], flush=True)
    for name, flags in (("good", []), ("no-focus-event", ["no-focus-event"])):  # another window closes in front of it
        r = []
        for _ in range(3):
            p = subprocess.Popen([B, *flags]); time.sleep(1.2); w = m.window_of(p.pid); m.settle()
            q = subprocess.Popen(["charmap.exe"]); time.sleep(1.5); m.settle(); v = m.window_of(q.pid)
            m.user.PostMessageW(v, 0x10, 0, 0); time.sleep(.5); r.append([m.user.GetForegroundWindow() == w, m.settle(quiet=.9)]); p.kill(); p.wait(); time.sleep(.2)
        out["back in front, " + name] = r
        print("back", name, r, flush=True)
finally:
    m.stop(); m.restore(kept)
json.dump(out, open("more.json", "w"), indent=1)
