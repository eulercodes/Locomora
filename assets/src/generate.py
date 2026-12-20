#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Generates the Locomora banner and social preview as SVG (embedding the logo).

Run make_logo.py first (it creates logo-light.png).
Usage:  python3 assets/src/generate.py
Then render PNGs with assets/src/render.sh (needs rsvg-convert).
Text uses "Fira Sans" / "DejaVu Sans Mono" when installed, otherwise generic sans-serif.
"""
import base64
import math
import pathlib
import random

OUT = pathlib.Path(__file__).resolve().parent.parent
_LOGO = base64.b64encode((pathlib.Path(__file__).resolve().parent / "logo-light.png").read_bytes()).decode()
LOGO_W, LOGO_H = 643, 383  # pixel size of logo-light.png


def mark(x, y, width):
    """Logo (light variant for dark backgrounds) with its top-left at x, y."""
    h = width * LOGO_H / LOGO_W
    return (f'<image x="{x}" y="{y}" width="{width}" height="{h:.1f}" '
            f'href="data:image/png;base64,{_LOGO}"/>')

BG0, BG1 = "#0B1220", "#14213D"
INK = "#E2E8F0"
MUTED = "#94A3B8"
CYAN = "#22D3EE"
AMBER = "#F59E0B"
SANS = "'Fira Sans', 'DejaVu Sans', Arial, sans-serif"
MONO = "'DejaVu Sans Mono', Menlo, Consolas, monospace"


def trace(x0, x1, y0, amp, phase, noise, seed, cycles=4.0, n=240):
    rnd = random.Random(seed)
    pts = []
    for i in range(n + 1):
        t = i / n
        v = math.sin(2 * math.pi * cycles * t + phase) \
            + 0.38 * math.sin(4 * math.pi * cycles * t + phase * 1.7 + 0.6) \
            + 0.12 * math.sin(6 * math.pi * cycles * t + 1.1)
        v += rnd.gauss(0, noise)
        pts.append((x0 + (x1 - x0) * t, y0 - amp * v))
    return " ".join(f"{px:.1f},{py:.1f}" for px, py in pts)


def defs(w, h, uid):
    return f'''<defs>
  <linearGradient id="bg{uid}" x1="0" y1="0" x2="1" y2="1">
    <stop offset="0" stop-color="{BG0}"/><stop offset="1" stop-color="{BG1}"/>
  </linearGradient>
  <pattern id="dots{uid}" width="28" height="28" patternUnits="userSpaceOnUse">
    <circle cx="2" cy="2" r="1.2" fill="#FFFFFF" opacity="0.07"/>
  </pattern>
</defs>
<rect width="{w}" height="{h}" fill="url(#bg{uid})"/>
<rect width="{w}" height="{h}" fill="url(#dots{uid})"/>'''


def signals(x0, x1, y_mid, amp, label_y, cycles=4.0):
    real = trace(x0, x1, y_mid, amp, 0.0, 0.10, seed=11, cycles=cycles)
    sim = trace(x0, x1, y_mid, amp * 0.96, 0.18, 0.02, seed=5, cycles=cycles)
    return f'''<polyline points="{real}" fill="none" stroke="{MUTED}" stroke-width="2.2"
  stroke-dasharray="6 6" stroke-linejoin="round" opacity="0.8"/>
<polyline points="{sim}" fill="none" stroke="{CYAN}" stroke-width="3.2" stroke-linejoin="round"/>
<circle cx="{x0 + 6}" cy="{label_y}" r="5" fill="{CYAN}"/>
<text x="{x0 + 20}" y="{label_y + 5}" font-family="{SANS}" font-size="16" fill="{MUTED}">simulated</text>
<circle cx="{x0 + 126}" cy="{label_y}" r="5" fill="none" stroke="{MUTED}" stroke-width="2"/>
<text x="{x0 + 140}" y="{label_y + 5}" font-family="{SANS}" font-size="16" fill="{MUTED}">real</text>'''


def banner():
    w, h = 1280, 320
    return f'''<svg xmlns="http://www.w3.org/2000/svg" width="{w}" height="{h}" viewBox="0 0 {w} {h}" role="img" aria-label="Locomora: synthetic gait and wearable-sensor simulation">
{defs(w, h, "b")}
{mark(48, 86, 250)}
<text x="330" y="150" font-family="{SANS}" font-weight="600" font-size="92" fill="{INK}" letter-spacing="1">Locomora</text>
<text x="334" y="196" font-family="{SANS}" font-size="28" fill="{MUTED}">Synthetic gait and wearable-sensor simulation</text>
<text x="334" y="244" font-family="{MONO}" font-size="19" fill="{CYAN}">C++20  ·  Qt 6  ·  Python  ·  Linux  ·  Windows  ·  macOS</text>
<g>{signals(970, 1235, 160, 46, 268, cycles=3.0)}</g>
</svg>
'''


def social():
    w, h = 1280, 640
    return f'''<svg xmlns="http://www.w3.org/2000/svg" width="{w}" height="{h}" viewBox="0 0 {w} {h}" role="img" aria-label="Locomora: synthetic gait and wearable-sensor simulation">
{defs(w, h, "s")}
{mark(80, 214, 340)}
<text x="470" y="290" font-family="{SANS}" font-weight="600" font-size="130" fill="{INK}" letter-spacing="1">Locomora</text>
<text x="476" y="352" font-family="{SANS}" font-size="40" fill="{MUTED}">Synthetic gait and wearable-sensor</text>
<text x="476" y="400" font-family="{SANS}" font-size="40" fill="{MUTED}">simulation for research</text>
<g>{signals(476, 1180, 500, 42, 585)}</g>
<text x="476" y="108" font-family="{MONO}" font-size="24" fill="{CYAN}">open source  ·  C++20  ·  Qt 6  ·  Python</text>
</svg>
'''


for name, svg in (("banner.svg", banner()), ("social-preview.svg", social())):
    (OUT / name).write_text(svg, encoding="utf-8")
    print("wrote", OUT / name)
