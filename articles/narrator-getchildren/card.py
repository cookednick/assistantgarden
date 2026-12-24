"""The picture that is shown where somebody links to the article. Needs: pip install pillow"""
import os
from PIL import Image, ImageDraw, ImageFont
import figures
F = os.environ["WINDIR"] + r"\Fonts" + "\\"
W, H, INK, BLUE, SOFT, PAPER = 1200, 630, "#10161d", "#0091e6", "#56616d", "#f7f9fb"
i = Image.new("RGB", (W, H), PAPER); d = ImageDraw.Draw(i)
big, mono, small = ImageFont.truetype(F + "segoeuib.ttf", 66), ImageFont.truetype(F + "consolab.ttf", 60), ImageFont.truetype(F + "segoeui.ttf", 27)
d.text((64, 48), "Narrator says nothing", font=big, fill=INK)
d.text((64, 128), "when the caret moves", font=big, fill=INK)
d.text((78, 246), "GetChildren", font=mono, fill=INK)
b = d.textbbox((78, 246), "GetChildren", font=mono); d.rectangle((b[0] - 12, b[1] - 12, b[2] + 12, b[3] + 12), outline=BLUE, width=6)
d.text((b[2] + 34, 243), "must not return NULL", font=ImageFont.truetype(F + "segoeuib.ttf", 46), fill=INK)
for r, (name, label) in enumerate((("good", "an empty array"), ("null", "NULL"))):
    s = figures.samples(name); t0 = figures.marks[name][1][1] + .1; y = 415 + r * 130; step = int(.04 * 44100); x0, x1 = 290, W - 64
    d.text((64, y - 20), label, font=small, fill=SOFT); d.line((x0, y, x1, y), fill="#cfd6dd", width=2)
    for k in range(int(12.4 / .04)):
        a = int(t0 * 44100) + k * step; p = max((abs(v) for v in s[a:a + step:3]), default=0) / 32768
        if p > .008: x = x0 + k * (x1 - x0) / (12.4 / .04); d.line((x, y - p * 62, x, y + p * 62), fill=BLUE, width=3)
i.save(os.path.join(figures.ROOT, "card.png"), optimize=True)
