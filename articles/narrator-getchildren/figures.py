"""Cuts the recordings into clips, and draws the two of them below each other."""
import json, os, struct, subprocess, wave
ROOT = os.path.dirname(os.path.abspath(__file__)); E = os.path.join(ROOT, "evidence")
marks = json.load(open(os.path.join(E, "voice.json")))

def samples(name):
    with wave.open(os.path.join(E, f"voice-{name}.wav")) as f: return struct.unpack("<%dh" % f.getnframes(), f.readframes(f.getnframes()))

def cut(name, index, out, most):
    """One clip: from where the sound after a key begins to where it ends."""
    s = samples(name); a = int(marks[name][index][1] * 44100) + 4400; b = min(a + int(most * 44100), len(s))
    loud = [i for i in range(a, b, 10) if abs(s[i]) > 200]
    x, y = max(loud[0] - 900, 0) / 44100, (loud[-1] + 2600) / 44100
    subprocess.run(["ffmpeg", "-v", "error", "-y", "-ss", f"{x:.4f}", "-t", f"{y - x:.4f}", "-i", os.path.join(E, f"voice-{name}.wav"), "-ac", "1", "-ar", "24000",
                    "-b:a", "48k", "-map_metadata", "-1", os.path.join(ROOT, "audio", out + ".mp3")], check=True)

def clips():
    said = ["i", "g", "space", "o", "l", "d", None, "c", "a", "t", "new-line"]
    for i, w in enumerate(said):
        if w: cut("letters", 2 + i, w, .85)
    cut("letters", 13, "b", .85)
    for i, w in enumerate(["word-cat", "word-old", "word-big"]): cut("words", 1 + i, w, .9)
    cut("good", 9, "all-selected", 2.2); cut("null", 9, "key-a", .8)

def waves(css):
    """Both recordings on one time line. With css, the colors come from the page."""
    keys = {"left": "←", "right": "→", "ctrl+left": "Ctrl ←", "home": "Home", "shift+right": "Shift →", "ctrl+a": "Ctrl A"}
    said = ["t", "a", "c", "old", "b", "i", "g", "g selected", "big old cat selected"]  # as in demo-words.json
    ink, soft, blue, line = ("var(--ink)", "var(--soft)", "var(--box)", "var(--line)") if css else ("#10161d", "#5b6672", "#0078d4", "#cfd6dd")
    W, left, top, row = 880, 8, 34, 104
    o = [f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {W} 300" role="img" aria-labelledby="waves-title" font-family="Segoe UI, system-ui, sans-serif">',
         '<title id="waves-title">The sound of Narrator after nine keys. With an empty array there is speech after each of them. With NULL there is none, except for the letter A after Ctrl+A.</title>']
    if not css: o.append(f'<rect width="{W}" height="300" fill="#ffffff"/>')
    for r, name in enumerate(("good", "null")):
        s = samples(name); t0 = marks[name][1][1] + .1; t1 = t0 + 12.55; X = lambda t: left + (t - t0) / (t1 - t0) * (W - 2 * left)
        y = top + r * (row + 50) + 58
        o.append(f'<text x="{left}" y="{y - 68}" fill="{ink}" font-size="15" font-weight="600">{"NULL" if r else "An empty array"}</text>')
        o.append(f'<line x1="{left}" x2="{W - left}" y1="{y}" y2="{y}" stroke="{line}"/>')
        step = int(.03 * 44100); d = []
        for i in range(int(t0 * 44100), min(int(t1 * 44100), len(s)) - step, step):
            p = max(abs(v) for v in s[i:i + step:3]) / 32768
            if p > .008: h = max(p * 40, .8); d.append(f"M{X(i / 44100):.1f} {y - h:.1f}V{y + h:.1f}")
        o.append(f'<path d="{"".join(d)}" stroke="{blue}" stroke-width="1.5" stroke-linecap="round" fill="none"/>')
        for i, (k, t) in enumerate(marks[name][1:]):
            x = X(max(t, t0))
            o.append(f'<line x1="{x:.1f}" x2="{x:.1f}" y1="{y - 34}" y2="{y + 34}" stroke="{line}" stroke-dasharray="2 3"/>')
            o.append(f'<text x="{x + 4:.1f}" y="{y - 40}" fill="{soft}" font-size="13">{keys[k]}</text>')
            w = said[i] if not r else ("a" if k == "ctrl+a" else "")
            if w == "big old cat selected" : w = "a, big old cat selected"
            words = [w] if len(w) < 15 else ["a, big old", "cat selected"]
            for n, part in enumerate([w[:0]] if not w else words):
                if part: o.append(f'<text x="{x + 4:.1f}" y="{y + 50 + 14 * n}" fill="{ink}" font-size="13">{part}</text>')
    o.append("</svg>")
    return "\n".join(o)

if __name__ == "__main__":
    clips()
