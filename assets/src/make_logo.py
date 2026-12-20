#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Builds the logo variants from assets/src/logo-original.png (needs Pillow, numpy).

Outputs (in assets/):
  logo.png              original artwork on white, square, 512 px
  logo-transparent.png  same artwork on a transparent background
  src/logo-light.png    light-loop variant for dark backgrounds (banner, social preview)
../packaging/linux/locomora.png  256 px app icon: artwork on a white rounded tile
"""
import pathlib

import numpy as np
from PIL import Image, ImageDraw

HERE = pathlib.Path(__file__).resolve().parent
ASSETS = HERE.parent
LIGHT_LOOP = (226, 232, 240)  # same ink colour as the banner text

src = Image.open(HERE / "logo-original.png").convert("RGBA")
bg = Image.new("RGBA", src.size, (255, 255, 255, 255))
rgb = np.asarray(Image.alpha_composite(bg, src).convert("RGB")).astype(float)

r, g, b = rgb[..., 0], rgb[..., 1], rgb[..., 2]
lum = rgb.mean(axis=2)
dot_color = np.array([101, 187, 234], float)
loop_color = rgb.reshape(-1, 3)[lum.reshape(-1).argmin()]  # darkest pixel = loop colour
is_dot = (b - r) > 25

alpha = np.zeros_like(lum)
alpha[~is_dot] = (255 - lum[~is_dot]) / max(255 - lum.min(), 1)
alpha[is_dot] = (255 - r[is_dot]) / (255 - dot_color[0])
alpha = np.clip(alpha, 0, 1)

def make(loop_rgb):
    out = np.zeros(rgb.shape[:2] + (4,), np.uint8)
    out[..., :3] = np.where(is_dot[..., None], dot_color, np.array(loop_rgb, float)).astype(np.uint8)
    out[..., 3] = (alpha * 255).astype(np.uint8)
    return Image.fromarray(out, "RGBA")

def trim_square(im, pad_frac=0.12):
    box = im.getchannel("A").point(lambda v: 255 if v > 8 else 0).getbbox()
    im = im.crop(box)
    side = int(max(im.size) * (1 + 2 * pad_frac))
    canvas = Image.new("RGBA", (side, side), (0, 0, 0, 0))
    canvas.paste(im, ((side - im.width) // 2, (side - im.height) // 2), im)
    return canvas

dark = trim_square(make(loop_color))
dark_big = dark.resize((512, 512), Image.LANCZOS)
dark_big.save(ASSETS / "logo-transparent.png")
white = Image.new("RGBA", (512, 512), (255, 255, 255, 255))
Image.alpha_composite(white, dark_big).convert("RGB").save(ASSETS / "logo.png")

# Light variant, cropped tight (no padding) for placing in the banner.
light = make(LIGHT_LOOP)
box = light.getchannel("A").point(lambda v: 255 if v > 8 else 0).getbbox()
light.crop(box).save(HERE / "logo-light.png")

# 256 px application icon on a white rounded tile.
icon = Image.new("RGBA", (256, 256), (0, 0, 0, 0))
mask = Image.new("L", (256, 256), 0)
ImageDraw.Draw(mask).rounded_rectangle((0, 0, 255, 255), radius=56, fill=255)
icon.paste(Image.new("RGBA", (256, 256), (255, 255, 255, 255)), (0, 0), mask)
mark = dark.resize((256, 256), Image.LANCZOS)
icon = Image.alpha_composite(icon, mark)
icon.save(ASSETS.parent / "packaging" / "linux" / "locomora.png")
print("logo variants written")
