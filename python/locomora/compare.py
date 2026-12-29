# SPDX-License-Identifier: MIT
"""Compare simulated IMU signals with real recordings (milestone 0.4).

    python -m locomora.compare walk1.csv walk2.csv --config config.json --sensor sternum \\
        --accel-unit g --gyro-unit deg/s --out sim-vs-real

The real recordings are cut into windows and described by orientation-invariant gait features
(the accelerometer is split into a vertical part along the mean gravity direction and a
horizontal magnitude, so the unknown mounting orientation does not matter). The same features
are computed for simulated walks from the configuration. Every feature is compared as a
distribution (effect size and Kolmogorov-Smirnov distance), and the average spectrum of the
vertical acceleration is compared too. The report lists the largest disagreements first.

Nothing here says the simulation is "right": it measures how far it is from the data you give it.
"""
from __future__ import annotations

import argparse
import csv
import json
import pathlib

import numpy as np

from . import _locomora

G = 9.80665
ACCEL_UNITS = {"m/s2": 1.0, "g": G}
GYRO_UNITS = {"rad/s": 1.0, "deg/s": np.pi / 180.0}

FEATURES = [
    "vertical_rms",
    "horizontal_rms",
    "accel_magnitude_rms",
    "gyro_magnitude_rms",
    "gyro_vertical_rms",
    "jerk_rms",
    "step_frequency_hz",
    "step_regularity",
    "stride_regularity",
    "symmetry",
    "harmonic_ratio_vertical",
    "spectral_centroid_hz",
    "low_high_band_ratio",
    "vertical_skewness",
    "vertical_kurtosis",
]

# ------------------------------------------------------------------------------ loading


def load_imu_csv(
    path,
    accel_unit: str = "m/s2",
    gyro_unit: str = "rad/s",
    rate_hz: float | None = None,
    columns: dict | None = None,
    time_unit: str = "auto",
) -> dict:
    """Read a CSV with accelerometer and gyroscope columns.

    Columns are found by name (`ax`, `ay`, `az`, `gx`, `gy`, `gz`, with an optional unit suffix
    such as `ax_mps2`; time as `t`, `t_s`, `time` or `timestamp`) or given explicitly with
    `columns={"ax": "Acc_X", ...}`. Without a time column `rate_hz` is required. `time_unit` is
    "s", "ms", "us" or "auto" (the unit whose implied sample rate is between 5 and 4000 Hz). Returns
    SI units: {"t", "accel" (N, 3) m/s^2, "gyro" (N, 3) rad/s, "rate_hz"}.
    """
    if accel_unit not in ACCEL_UNITS or gyro_unit not in GYRO_UNITS:
        raise ValueError(f"units must be one of {list(ACCEL_UNITS)} and {list(GYRO_UNITS)}")
    with open(path, newline="") as f:
        reader = csv.reader(f)
        header = [h.strip() for h in next(reader)]
        rows = [r for r in reader if r]
    data = np.array(rows, dtype=float)
    low = [h.lower() for h in header]

    def find(key, aliases):
        if columns and key in columns:
            return header.index(columns[key])
        for i, h in enumerate(low):
            base = h.split("_")[0]
            if h in aliases or base in aliases:
                return i
        return None

    idx = {k: find(k, [k]) for k in ("ax", "ay", "az", "gx", "gy", "gz")}
    missing = [k for k, v in idx.items() if v is None]
    if missing:
        raise ValueError(f"{path}: cannot find columns {missing}; pass columns={{...}}")
    t_idx = find("t", ["t", "t_s", "time", "timestamp"])
    if t_idx is not None:
        t, rate = _time_axis(data[:, t_idx].astype(float), time_unit, path)
    elif rate_hz:
        rate = float(rate_hz)
        t = np.arange(len(data)) / rate
    else:
        raise ValueError(f"{path}: no time column; pass rate_hz")
    acc = data[:, [idx["ax"], idx["ay"], idx["az"]]] * ACCEL_UNITS[accel_unit]
    gyr = data[:, [idx["gx"], idx["gy"], idx["gz"]]] * GYRO_UNITS[gyro_unit]
    return {"t": t - t[0], "accel": acc, "gyro": gyr, "rate_hz": rate}


def _time_axis(raw: np.ndarray, unit: str, path) -> tuple[np.ndarray, float]:
    scales = {"s": 1.0, "ms": 1e-3, "us": 1e-6}
    if len(raw) < 3 or np.any(np.diff(raw) <= 0):
        raise ValueError(f"{path}: timestamps must be strictly increasing")
    dt = float(np.median(np.diff(raw)))
    if unit == "auto":
        fits = [u for u, k in scales.items() if 5.0 <= 1.0 / (dt * k) <= 4000.0]
        if not fits:
            raise ValueError(f"{path}: cannot infer the time unit (median step {dt:g}); pass time_unit")
        unit = fits[0]
    elif unit not in scales:
        raise ValueError(f"time_unit must be one of {list(scales)} or 'auto'")
    t = (raw - raw[0]) * scales[unit]
    rate = 1.0 / (dt * scales[unit])
    if not 5.0 <= rate <= 4000.0:
        raise ValueError(f"{path}: implied sample rate {rate:g} Hz is implausible; check time_unit")
    if t[-1] * rate < 0.9 * len(t):  # large gaps: the median step does not describe the file
        raise ValueError(f"{path}: timestamps have large gaps; resample the file first")
    return t, rate


def resample(rec: dict, rate_hz: float) -> dict:
    """Linear resampling to a common rate (no anti-alias filter: keep the target rate at or below
    half the original rate unless the signal has little energy there)."""
    if abs(rec["rate_hz"] - rate_hz) < 1e-6:
        return rec
    t_new = np.arange(0.0, rec["t"][-1], 1.0 / rate_hz)
    out = {"t": t_new, "rate_hz": rate_hz}
    for k in ("accel", "gyro"):
        out[k] = np.stack([np.interp(t_new, rec["t"], rec[k][:, i]) for i in range(3)], axis=1)
    return out


# ----------------------------------------------------------------------------- features


def _autocorr(x):
    n = len(x)
    x = x - x.mean()
    f = np.fft.rfft(x, 2 * n)
    ac = np.fft.irfft(f * np.conj(f))[:n] / (n - np.arange(n))
    return ac / ac[0] if ac[0] > 0 else ac


def _peak(ac, fs, lo_s, hi_s):
    lo, hi = int(lo_s * fs), min(int(hi_s * fs), len(ac) - 1)
    k = lo + int(np.argmax(ac[lo : hi + 1]))
    return k, float(ac[k])


def window_features(acc: np.ndarray, gyr: np.ndarray, fs: float) -> dict:
    """Orientation-invariant gait features of one window (accel m/s^2, gyro rad/s)."""
    g_dir = acc.mean(0)
    g_dir = g_dir / np.linalg.norm(g_dir)
    vert = acc @ g_dir
    vert = vert - vert.mean()
    horiz = acc - np.outer(acc @ g_dir, g_dir)
    horiz = horiz - horiz.mean(0)
    mag = np.linalg.norm(acc, axis=1)
    gyr_mag = np.linalg.norm(gyr, axis=1)
    gyr_v = gyr @ g_dir

    ac = _autocorr(vert)
    step_k, ad1 = _peak(ac, fs, 0.3, 0.9)
    stride_k, ad2 = _peak(ac, fs, 0.9, 1.8)
    f0 = fs / stride_k
    n = len(vert)
    freqs = np.fft.rfftfreq(n, 1 / fs)
    spec = np.abs(np.fft.rfft(vert * np.hanning(n)))
    amp = []
    for h in range(1, 21):
        band = (freqs > h * f0 - 0.15) & (freqs < h * f0 + 0.15)
        amp.append(spec[band].max() if band.any() else 0.0)
    odd, even = sum(amp[0::2]), sum(amp[1::2])
    power = spec**2
    use = (freqs >= 0.5) & (freqs <= 15)
    centroid = float((freqs[use] * power[use]).sum() / power[use].sum())
    low = power[(freqs >= 0.5) & (freqs < 3)].sum()
    high = power[(freqs >= 3) & (freqs < 10)].sum()
    sd = vert.std()
    return {
        "vertical_rms": float(np.sqrt(np.mean(vert**2))),
        "horizontal_rms": float(np.sqrt(np.mean(np.sum(horiz**2, axis=1)))),
        "accel_magnitude_rms": float(mag.std()),
        "gyro_magnitude_rms": float(np.sqrt(np.mean(gyr_mag**2))),
        "gyro_vertical_rms": float(np.sqrt(np.mean(gyr_v**2))),
        "jerk_rms": float(np.sqrt(np.mean((np.diff(mag) * fs) ** 2))),
        "step_frequency_hz": fs / step_k,
        "step_regularity": ad1,
        "stride_regularity": ad2,
        "symmetry": abs(ad1 - ad2),
        "harmonic_ratio_vertical": float(even / odd) if odd > 0 else 0.0,
        "spectral_centroid_hz": centroid,
        "low_high_band_ratio": float(low / high) if high > 0 else float("inf"),
        "vertical_skewness": float(np.mean((vert / sd) ** 3)) if sd > 0 else 0.0,
        "vertical_kurtosis": float(np.mean((vert / sd) ** 4)) if sd > 0 else 0.0,
    }


def record_features(rec: dict, window_s=10.0, hop_s=5.0, skip_s=2.0):
    """Features of every window of a recording plus the mean normalized vertical spectrum."""
    fs = rec["rate_hz"]
    w, h, s = int(window_s * fs), int(hop_s * fs), int(skip_s * fs)
    rows, spectra = [], []
    for i in range(s, len(rec["accel"]) - w + 1, h):
        acc, gyr = rec["accel"][i : i + w], rec["gyro"][i : i + w]
        rows.append(window_features(acc, gyr, fs))
        g_dir = acc.mean(0) / np.linalg.norm(acc.mean(0))
        v = acc @ g_dir
        p = np.abs(np.fft.rfft((v - v.mean()) * np.hanning(w))) ** 2
        spectra.append(p / p.sum())
    return rows, spectra


# --------------------------------------------------------------------------- comparison


def ks_distance(a: np.ndarray, b: np.ndarray) -> float:
    xs = np.sort(np.concatenate([a, b]))
    ca = np.searchsorted(np.sort(a), xs, side="right") / len(a)
    cb = np.searchsorted(np.sort(b), xs, side="right") / len(b)
    return float(np.max(np.abs(ca - cb)))


def effect_size(a: np.ndarray, b: np.ndarray) -> float:
    """Standardized mean difference (sim minus real) with the pooled standard deviation."""
    sd = np.sqrt((a.var(ddof=1) + b.var(ddof=1)) / 2) if len(a) > 1 and len(b) > 1 else 0.0
    return float((a.mean() - b.mean()) / sd) if sd > 0 else 0.0


REL_MODERATE = 0.10  # a gap needs the medians to differ by at least this fraction of the scale
REL_LARGE = 0.25


def compare_features(sim_rows: list[dict], real_rows: list[dict]) -> list[dict]:
    out = []
    for name in FEATURES:
        s = np.array([r[name] for r in sim_rows], dtype=float)
        r = np.array([x[name] for x in real_rows], dtype=float)
        s, r = s[np.isfinite(s)], r[np.isfinite(r)]
        d = effect_size(s, r)
        ks = ks_distance(s, r)
        s_iqr = float(np.subtract(*np.percentile(s, [75, 25])))
        r_iqr = float(np.subtract(*np.percentile(r, [75, 25])))
        s_med, r_med = float(np.median(s)), float(np.median(r))
        # Practical size: median shift relative to the feature's own scale. Without it a feature
        # whose simulated windows barely vary is flagged for a 1 % shift (huge d, tiny difference).
        scale = max(abs(s_med), abs(r_med), s_iqr, r_iqr, 1e-12)
        rel = abs(s_med - r_med) / scale
        stat_large = abs(d) >= 0.8 or ks >= 0.5
        stat_mod = abs(d) >= 0.5 or ks >= 0.3
        verdict = (
            "large gap" if stat_large and rel >= REL_LARGE else
            "moderate gap" if stat_mod and rel >= REL_MODERATE else "close"
        )
        out.append(
            dict(
                feature=name,
                sim_median=float(np.median(s)),
                real_median=float(np.median(r)),
                sim_iqr=s_iqr,
                real_iqr=r_iqr,
                effect_size=d,
                ks=ks,
                rel_diff=rel,
                verdict=verdict,
            )
        )
    out.sort(key=lambda x: -x["rel_diff"])
    return out


def spectrum_distance(sim_spectra, real_spectra, fs, lo=0.5, hi=10.0) -> dict:
    """Log-spectral distance between the mean normalized vertical spectra (same window length)."""
    n = min(len(sim_spectra[0]), len(real_spectra[0]))
    freqs = np.fft.rfftfreq(2 * (n - 1), 1 / fs)[:n]
    sel = (freqs >= lo) & (freqs <= hi)
    s = np.mean([x[:n] for x in sim_spectra], axis=0)[sel]
    r = np.mean([x[:n] for x in real_spectra], axis=0)[sel]
    eps = 1e-12
    lsd = float(np.sqrt(np.mean((10 * np.log10((s + eps) / (r + eps))) ** 2)))
    return dict(log_spectral_distance_db=lsd, freqs=freqs[sel].tolist(), sim=s.tolist(), real=r.tolist())


def simulate_features(config_json: str, sensor: str, walks: int, window_s=10.0, hop_s=5.0):
    cfg = json.loads(config_json)
    rows, spectra = [], []
    for i in range(walks):
        cfg["walks"] = max(cfg.get("walks", 1), walks)
        walk = _locomora.simulate_walk(json.dumps(cfg), i)
        if sensor not in walk["sensors"]:
            raise ValueError(f"sensor '{sensor}' not in the configuration")
        rec = walk["sensors"][sensor]
        r, s = record_features(
            {"accel": rec["accel"], "gyro": rec["gyro"], "rate_hz": rec["rate_hz"]}, window_s, hop_s
        )
        rows += r
        spectra += s
    return rows, spectra


def compare(real_files, config_json=None, sensor="sternum", walks=10, rate_hz=100.0,
            accel_unit="m/s2", gyro_unit="rad/s", columns=None, window_s=10.0, hop_s=5.0,
            time_unit="auto") -> dict:
    cfg = json.loads(config_json) if config_json else json.loads(_locomora.default_config_json())
    cfg["imu"]["rate_hz"] = rate_hz
    cfg["walk"]["duration_s"] = max(cfg["walk"].get("duration_s", 20), 40)
    real_rows, real_spec = [], []
    for path in real_files:
        rec = resample(
            load_imu_csv(path, accel_unit, gyro_unit, columns=columns, time_unit=time_unit), rate_hz
        )
        r, s = record_features(rec, window_s, hop_s)
        real_rows += r
        real_spec += s
    if len(real_rows) < 3:
        raise ValueError("fewer than 3 windows of real data; need longer recordings")
    sim_rows, sim_spec = simulate_features(json.dumps(cfg), sensor, walks, window_s, hop_s)
    return dict(
        settings=dict(files=[str(p) for p in real_files], sensor=sensor, walks=walks,
                      rate_hz=rate_hz, window_s=window_s, hop_s=hop_s,
                      real_windows=len(real_rows), sim_windows=len(sim_rows)),
        features=compare_features(sim_rows, real_rows),
        spectrum=spectrum_distance(sim_spec, real_spec, rate_hz),
    )


def format_report(res: dict) -> str:
    s = res["settings"]
    lines = [
        "# Simulation vs real data",
        "",
        f"- real: {len(s['files'])} file(s), {s['real_windows']} windows of {s['window_s']:g} s",
        f"- simulated: {s['walks']} walks of the configuration, sensor `{s['sensor']}`, {s['sim_windows']} windows",
        f"- common rate {s['rate_hz']:g} Hz; features are orientation-invariant",
        f"- vertical-acceleration log-spectral distance (0.5-10 Hz): "
        f"{res['spectrum']['log_spectral_distance_db']:.1f} dB",
        "",
        "Largest disagreements first. Shift = median difference relative to the feature's scale;",
        "effect size = (sim - real) / pooled SD; KS = distance between the two distributions",
        "(0 identical, 1 disjoint). A gap needs both a statistical and a practical difference",
        f"(shift >= {REL_MODERATE:.0%} moderate, >= {REL_LARGE:.0%} large).",
        "",
        "| feature | sim median | real median | shift | effect size | KS | verdict |",
        "|---|---|---|---|---|---|---|",
    ]
    for f in res["features"]:
        lines.append(
            f"| {f['feature']} | {f['sim_median']:.3g} | {f['real_median']:.3g} | "
            f"{f['rel_diff']:.0%} | {f['effect_size']:+.2f} | {f['ks']:.2f} | {f['verdict']} |"
        )
    close = sum(f["verdict"] == "close" for f in res["features"])
    lines += ["", f"{close} of {len(res['features'])} features are close; the rest are listed above as gaps.", ""]
    return "\n".join(lines)


def plot_spectrum(res: dict, path) -> None:
    import matplotlib

    matplotlib.use("Agg")
    import matplotlib.pyplot as plt

    sp = res["spectrum"]
    fig, ax = plt.subplots(figsize=(7, 3.8), constrained_layout=True)
    ax.semilogy(sp["freqs"], sp["real"], label="real", c="#d9822b")
    ax.semilogy(sp["freqs"], sp["sim"], label="simulated", c="#1f6fbf")
    ax.set_xlabel("frequency [Hz]")
    ax.set_ylabel("normalized power, vertical acceleration")
    ax.legend(frameon=False)
    fig.savefig(path, dpi=110)


def main(argv=None) -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("recordings", nargs="+", help="CSV files of real walking")
    ap.add_argument("--config", help="Locomora config JSON (default: the example config)")
    ap.add_argument("--sensor", default="sternum", help="sensor name in the config to compare with")
    ap.add_argument("--walks", type=int, default=10, help="simulated walks")
    ap.add_argument("--rate", type=float, default=100.0, help="common sample rate in Hz")
    ap.add_argument("--accel-unit", default="m/s2", choices=list(ACCEL_UNITS))
    ap.add_argument("--gyro-unit", default="rad/s", choices=list(GYRO_UNITS))
    ap.add_argument("--time-unit", default="auto", choices=["auto", "s", "ms", "us"])
    ap.add_argument("--out", default="sim-vs-real")
    a = ap.parse_args(argv)
    cfg = pathlib.Path(a.config).read_text() if a.config else None
    res = compare(a.recordings, cfg, a.sensor, a.walks, a.rate, a.accel_unit, a.gyro_unit,
                  time_unit=a.time_unit)
    out = pathlib.Path(a.out)
    out.mkdir(parents=True, exist_ok=True)
    (out / "results.json").write_text(json.dumps(res, indent=2) + "\n")
    (out / "report.md").write_text(format_report(res))
    try:
        plot_spectrum(res, out / "spectrum.png")
    except ImportError:
        pass
    print(format_report(res))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
