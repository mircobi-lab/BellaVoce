#!/usr/bin/env python3
"""Icona dell'app MBStudio91 BellaVoce: telaio nero, display incassato col marchio, l'onda di una voce
e la scritta BELLAVOCE; sotto quattro tasti in gomma coi LED blu, verde, ambra e rosso accesi.
Uso: python3 make_icon.py  (scrive bellavoce_icon.png accanto allo script)"""
import math
from pathlib import Path
from PIL import Image, ImageDraw, ImageFilter, ImageFont, ImageChops

HERE = Path(__file__).resolve().parent
UI = HERE.parent.parent / "MBStudioUI"
S = 4                      # disegno a 4x, poi riduzione Lanczos
N = 1024 * S

def hx(h, a=255):
    h = h.lstrip("#"); return (int(h[0:2], 16), int(h[2:4], 16), int(h[4:6], 16), a)

def font(name, px): return ImageFont.truetype(str(UI / "fonts" / name), px)

img = Image.new("RGBA", (N, N), (0, 0, 0, 0))
inset, side, rad = int(N * 0.0977), int(N * 0.8047), int(N * 0.2237)
box = (inset, inset, inset + side, inset + side)

# telaio: gradiente verticale nella sagoma ad angoli macOS
mask = Image.new("L", (N, N), 0)
ImageDraw.Draw(mask).rounded_rectangle(box, rad, fill=255)
grad = Image.new("RGBA", (N, N))
gd = ImageDraw.Draw(grad)
top, bot = hx("#1a1b1d"), hx("#0a0a0b")
for y in range(N):
    t = min(1, max(0, (y - inset) / side))
    gd.line([(0, y), (N, y)], fill=tuple(int(top[i] + (bot[i] - top[i]) * t) for i in range(3)) + (255,))
img.paste(grad, (0, 0), mask)
d = ImageDraw.Draw(img)
# bordo che sfuma verso il basso
edge = Image.new("RGBA", (N, N), (0, 0, 0, 0))
ImageDraw.Draw(edge).rounded_rectangle(box, rad, outline=hx("#4a4c50"), width=3 * S)
fade = Image.linear_gradient("L").resize((N, N)).point(lambda v: 255 - int(v * 0.85))
edge.putalpha(ImageChops.multiply(edge.getchannel("A"), fade))
img.alpha_composite(edge)

# display incassato
dx0, dy0 = inset + int(side * 0.09), inset + int(side * 0.09)
dx1, dy1 = inset + side - int(side * 0.09), inset + int(side * 0.47)
d.rounded_rectangle((dx0, dy0, dx1, dy1), 10 * S, fill=hx("#050506"), outline=hx("#26282b"), width=2 * S)
shadow = Image.new("RGBA", (N, N), (0, 0, 0, 0))
ImageDraw.Draw(shadow).rectangle((dx0, dy0, dx1, dy0 + 10 * S), fill=(0, 0, 0, 170))
shadow = shadow.filter(ImageFilter.GaussianBlur(6 * S))
clip = Image.new("L", (N, N), 0); ImageDraw.Draw(clip).rounded_rectangle((dx0, dy0, dx1, dy1), 10 * S, fill=255)
img.paste(shadow, (0, 0), ImageChops.multiply(shadow.getchannel("A"), clip))

dw = dx1 - dx0
# marchio MBSTUDIO91 stampato in alto nel display
wm = Image.open(UI / "brand" / "mbstudio91-wordmark.png").convert("RGBA")
ww = int(dw * 0.46); wh = int(wm.height * ww / wm.width)
wm = wm.resize((ww, wh), Image.LANCZOS)
white = Image.new("RGBA", wm.size, hx("#f3f3f1")); white.putalpha(ImageChops.multiply(wm.getchannel("A"), Image.new("L", wm.size, 240)))
img.alpha_composite(white, (dx0 + (dw - ww) // 2, dy0 + int((dy1 - dy0) * 0.11)))

# onda di una voce (impulsi glottali con le formanti) con l'alone verde dei LED, e il nome sotto
# forma d'onda specchiata come nei registratori: tre "sillabe" che crescono e calano
x0, x1 = dx0 + int(dw * 0.08), dx1 - int(dw * 0.08)
cy = dy0 + int((dy1 - dy0) * 0.50); amp = (dy1 - dy0) * 0.24
bars = 46
glow = Image.new("RGBA", (N, N), (0, 0, 0, 0)); gdr = ImageDraw.Draw(glow)
lines = []
for i in range(bars):
    t = i / (bars - 1)
    env = 0.15 + 0.85 * max(0.0, math.sin(math.pi * t)) * (0.55 + 0.45 * abs(math.sin(3 * math.pi * t + 0.4)))
    jitter = 0.75 + 0.25 * math.sin(i * 2.7) * math.cos(i * 1.3)
    h = amp * env * jitter
    x = x0 + (x1 - x0) * t
    lines.append((x, h))
    gdr.line((x, cy - h, x, cy + h), fill=hx("#3ee05c", 170), width=6 * S)
img.alpha_composite(glow.filter(ImageFilter.GaussianBlur(9 * S)))
d = ImageDraw.Draw(img)
for x, h in lines:
    d.rounded_rectangle((x - 2.2 * S, cy - h, x + 2.2 * S, cy + h), 2 * S, fill=hx("#3ee05c"))
f = font("BebasNeue-Regular.ttf", int((dy1 - dy0) * 0.2))
text = "BELLAVOCE"
d = ImageDraw.Draw(img)
tb = d.textbbox((0, 0), text, font=f)
d.text((dx0 + (dw - (tb[2] - tb[0])) // 2 - tb[0], dy1 - int((dy1 - dy0) * 0.07) - tb[3]), text, font=f, fill=hx("#f3f3f1"))

# quattro tasti in gomma con i LED accesi
d = ImageDraw.Draw(img)
gx0, gx1 = dx0, dx1
gy0, gy1 = inset + int(side * 0.58), inset + side - int(side * 0.09)
gap = int(side * 0.035)
kw = (gx1 - gx0 - 3 * gap) // 4
kh = gy1 - gy0
leds = ["#3d8bff", "#3ee05c", "#ffb020", "#ff3b30"]
for col in range(4):
    x0 = gx0 + col * (kw + gap); y0 = gy0
    d.rounded_rectangle((x0, y0, x0 + kw, y0 + kh), 8 * S, fill=hx("#121314"), outline=hx("#34363a"), width=2 * S)
    d.line((x0 + 8 * S, y0 + 3 * S, x0 + kw - 8 * S, y0 + 3 * S), fill=hx("#2a2c2f"), width=2 * S)
    cx, cy2, r = x0 + kw / 2, y0 + kh * 0.3, kw * 0.09
    g = Image.new("RGBA", (N, N), (0, 0, 0, 0))
    ImageDraw.Draw(g).ellipse((cx - r * 3.2, cy2 - r * 3.2, cx + r * 3.2, cy2 + r * 3.2), fill=hx(leds[col], 140))
    img.alpha_composite(g.filter(ImageFilter.GaussianBlur(10 * S)))
    d = ImageDraw.Draw(img)
    d.ellipse((cx - r, cy2 - r, cx + r, cy2 + r), fill=hx(leds[col]))
    d.ellipse((cx - r * 0.45, cy2 - r * 0.6, cx + r * 0.1, cy2 - r * 0.1), fill=(255, 255, 255, 110))
    # tacca serigrafata sotto il LED
    d.line((x0 + kw * 0.3, y0 + kh * 0.7, x0 + kw * 0.7, y0 + kh * 0.7), fill=hx("#9b9da2"), width=2 * S)

out = img.resize((1024, 1024), Image.LANCZOS)
out.save(HERE / "bellavoce_icon.png")
for s in (256, 64, 32, 16):
    out.resize((s, s), Image.LANCZOS).save(f"/tmp/bvicon_{s}.png")
print("scritto", HERE / "bellavoce_icon.png")
