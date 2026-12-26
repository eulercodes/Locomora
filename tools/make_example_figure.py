#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Render docs/images/example-signals.png from real simulate_walk() output.

Needs: pip install . matplotlib. Run from the repository root:
    python tools/make_example_figure.py
"""
import json
import pathlib

import locomora
import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt
import numpy as np

OUT = pathlib.Path(__file__).resolve().parent.parent / "docs" / "images" / "example-signals.png"
BLUE, ORANGE, GREEN = "#1f6fbf", "#d9822b", "#3a9a5b"


def walk(**impairment):
    cfg = json.loads(locomora.default_config_json())
    cfg["seed"] = 3
    cfg["walk"]["duration_s"] = 12
    cfg["mount_jitter"] = {"position_sigma_m": 0.0, "angle_sigma_deg": 0.0}
    cfg["impairment"].update(impairment)
    return locomora.simulate_walk(json.dumps(cfg), 0)


def spectrum(x, rate):
    x = x - x.mean()
    f = np.fft.rfftfreq(len(x), 1 / rate)
    return f, np.abs(np.fft.rfft(x * np.hanning(len(x)))) / len(x)


healthy = walk()
impaired = walk(step_length_asymmetry=0.1, step_time_asymmetry=0.05)

fig, axs = plt.subplots(2, 2, figsize=(11, 6.4), constrained_layout=True)
for col, (title, w) in enumerate((("Healthy-like walk", healthy), ("Asymmetric walk (step length 10 %, step time 5 %)", impaired))):
    s = w["sensors"]["sternum"]
    t = s["t"]
    m = (t >= 2) & (t < 7)
    ax = axs[0, col]
    ax.plot(t[m], s["accel"][m, 2] - 9.80665, c=BLUE, lw=1.2, label="vertical (az - g)")
    ax.plot(t[m], s["accel"][m, 0], c=ORANGE, lw=1.0, label="forward (ax)")
    ax.set_title(title, fontsize=10, loc="left")
    ax.set_ylabel("sternum accel [m/s²]")
    ax.set_xlabel("time [s]")
    ax.set_ylim(-9.5, 9.5)
    if col == 0:
        ax.legend(loc="upper right", frameon=False, fontsize=9)
    ax = axs[1, col]
    f, a = spectrum(s["accel"][:, 2], s["rate_hz"])
    ax.plot(f, a, c=GREEN, lw=1.2)
    d = w["diagnostics"]
    f_stride = 1 / d["stride_time_mean_s"]
    for k, lab in ((1, "stride"), (2, "step")):
        ax.axvline(k * f_stride, c="#888", ls=":", lw=1)
        ax.text(k * f_stride + 0.05, ax.get_ylim()[1] * 0.92, lab, fontsize=8, color="#555")
    ax.set_xlim(0, 8)
    ax.set_xlabel("frequency [Hz]")
    ax.set_ylabel("vertical accel spectrum")
fig.suptitle("Locomora 0.2 simulate_walk() output (virtual IMU at the sternum, 100 Hz). Synthetic data, not measurements.", fontsize=10)
OUT.parent.mkdir(parents=True, exist_ok=True)
fig.savefig(OUT, dpi=110)
print("wrote", OUT)
