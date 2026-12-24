"""Counts, for the article, after how many keys Narrator spoke."""
import json, glob
rows = {}
for f in ("letters.json", "selecting.json", "wpf.json", "without-1.json", "without-2.json", "without-3.json", "without-4.json"):
    d = json.load(open(f, encoding="utf-8"))
    for name, runs in d["runs"].items():
        done = [r for r in runs if r]
        keys = [(k, s) for r in done for k, s in r[1:]]
        # Ctrl+A is followed by the letter that was pressed, whatever the field does. That is not about the field.
        spoke = [s for k, s in keys if s and not (k == "ctrl+a" and s.strip() == "a")]
        rows[(f, name)] = (len(done), len(spoke), len(keys), sorted({r[0][1] for r in done}))
if __name__ == "__main__":
    for (f, n), (runs, spoke, keys, opened) in rows.items(): print(f"{f:16} {n:20} {runs} windows  {spoke:2} of {keys:2} keys   {opened}")
