"""Records what Narrator says in the sample, cut into one piece for each key."""
import json, os, struct, subprocess, time, wave
import measure as m
EXE = r"..\repro\bin\%s"
def pid(): return int(subprocess.run(["tasklist", "/fi", "imagename eq Narrator.exe", "/fo", "csv", "/nh"], capture_output=True, text=True).stdout.split('","')[1])
def record(name, command, keys, gap, lead=4.2):
    r = subprocess.Popen([r"bin\record.exe", str(pid()), f"voice-{name}.wav", str(lead + gap * len(keys) + 1.5)], stdout=subprocess.PIPE, text=True)
    t0 = float(r.stdout.readline()); p = subprocess.Popen(command); time.sleep(lead); w = m.window_of(p.pid); marks = [["(opened)", 0.0]]
    for k in keys:
        if m.user.GetForegroundWindow() != w: print("another window came to the front"); break
        marks.append([k, round(time.time() - t0, 3)]); m.press(k); time.sleep(gap)
    r.wait(); p.kill(); p.wait(); time.sleep(.3)
    return marks
if __name__ == "__main__":
    kept = m.save(); all = {}
    try:
        m.start()
        demo = ["left", "left", "left", "ctrl+left", "home", "right", "right", "shift+right", "ctrl+a"]
        all["good"] = record("good", [EXE % "field.exe"], demo, 1.25)
        all["null"] = record("null", [EXE % "field-breakable.exe", "children-null"], demo, 1.25)
        all["letters"] = record("letters", [EXE % "field.exe"], ["home"] + ["right"] * 11 + ["home"] + ["ctrl+right"] * 3 + ["home"], .95)
    finally:
        m.stop(); m.restore(kept)
    json.dump(all, open("voice.json", "w"), indent=1)
    for n in all:
        f = wave.open(f"voice-{n}.wav"); s = struct.unpack("<%dh" % f.getnframes(), f.readframes(f.getnframes())); f.close()
        print(n, "%.1f s, peak %d" % (len(s) / 44100, max(map(abs, s), default=0)))
        marks = all[n] + [["", len(s) / 44100]]
        for (k, a), (_, b) in zip(marks, marks[1:]):
            q = [i for i in range(int(a * 44100), min(int(b * 44100), len(s)), 20) if abs(s[i]) > 250]
            print("   %-12s %5.2f  %s" % (k, a, "sound from +%.2f to +%.2f s" % (q[0] / 44100 - a, q[-1] / 44100 - a) if q else "silent"))
