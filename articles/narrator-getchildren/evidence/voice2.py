import json, measure as m, voice
kept = m.save()
try:
    m.start()
    marks = voice.record("words", [voice.EXE % "field.exe"], ["ctrl+left"] * 4 + ["end", "backspace"], 1.05)
    labels = [m.run([voice.EXE % "field.exe"], ["home"] + ["right"] * 11 + ["ctrl+left"] * 3 + ["ctrl+right"] * 3, .45) for _ in range(2)]
finally:
    m.stop(); m.restore(kept)
all = json.load(open("voice.json")); all["words"] = marks; json.dump(all, open("voice.json", "w"), indent=1)
json.dump(labels, open("labels.json", "w"), indent=1)
for l in labels: print("  ".join(f"{k}: {s!r}" for k, s in l))
