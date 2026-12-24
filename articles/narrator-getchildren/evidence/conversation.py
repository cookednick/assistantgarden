"""Writes down what Narrator asks the sample after a key: once with an empty array from GetChildren, once with NULL."""
import subprocess, time, measure as m
kept = m.save()
try:
    m.start()
    for name, flags in (("empty-array", []), ("null", ["children-null"])):
        with open(f"conversation-{name}.txt", "w") as f:
            p = subprocess.Popen([r"..\repro\bin\field-breakable.exe", "trace", *flags], stdout=f); time.sleep(3)
            w = m.window_of(p.pid)
            for _ in range(3):
                if m.user.GetForegroundWindow() == w: m.press("left")
                time.sleep(1.1)
            p.kill(); p.wait()
    p = subprocess.Popen([r"..\repro\bin\wpf-field.exe", "fixed"]); time.sleep(1.5); print("WPF opens with:", m.settle()); p.kill(); p.wait()
finally:
    m.stop(); m.restore(kept)
