# SPDX-License-Identifier: MIT
"""Sensor placement study on simulated walks.

Sweeps candidate IMU positions on the trunk over simulated subjects and impairments and ranks
the positions by how well a simple baseline classifier separates healthy from impaired walking
on *unseen subjects*.

    python -m locomora.placement --subjects 40 --seed 1 --out placement-report

Everything is derived from the seed: the same arguments give the same report.

Read the result with care. The positions are all on one simulated trunk, which the 0.2 motion
model treats as a single rigid segment, so differences between positions come only from lever
arms and mounting jitter. The study tests the pipeline and shows what the model implies; it does
not say where to put a real sensor.
"""
from __future__ import annotations

import argparse
import json
import pathlib

import numpy as np

from . import _locomora

TRUNK_FRACTION = 0.288  # trunk length / body height, as in the C++ body model

# name: (segment, x anterior [m], z [fraction of trunk length, or metres for the pelvis])
POSITIONS = {
    "sternum_low": ("trunk", 0.10, 0.55),
    "sternum_mid": ("trunk", 0.10, 0.75),
    "sternum_high": ("trunk", 0.10, 0.92),
    "upper_back": ("trunk", -0.09, 0.80),
    "neck_back": ("trunk", -0.06, 1.00),
    "lower_back": ("pelvis", -0.09, 0.05),
}

# class name -> impairment overrides (severity is fixed and mild to moderate)
CONDITIONS = {
    "healthy": {},
    "step_time_asym": {"step_time_asymmetry": 0.05},
    "step_length_asym": {"step_length_asymmetry": 0.10},
    "leg_length_diff": {"leg_length_diff_m": 0.02},
    "drop_foot": {"left": {"swing_clearance_scale": 0.0}},
}


# --------------------------------------------------------------------------- simulation


def draw_subjects(n: int, rng: np.random.Generator) -> list[dict]:
    """Subject-level parameters, shared by all conditions of a subject."""
    subjects = []
    for _ in range(n):
        subjects.append(
            dict(
                height_m=float(np.clip(rng.normal(1.72, 0.09), 1.5, 1.95)),
                speed_mps=float(np.clip(rng.normal(1.25, 0.15), 0.9, 1.6)),
                stride_time_cv=float(np.clip(rng.normal(0.025, 0.01), 0.005, 0.06)),
                trunk_sway_scale=float(np.clip(rng.lognormal(0.0, 0.25), 0.5, 2.0)),
            )
        )
    return subjects


def make_config(subject: dict, condition: str, seed: int, duration_s: float, positions) -> str:
    cfg = json.loads(_locomora.default_config_json())
    cfg["seed"] = int(seed)
    cfg["subject"]["height_m"] = subject["height_m"]
    cfg["walk"].update(
        duration_s=duration_s,
        speed_mps=subject["speed_mps"],
        stride_time_cv=subject["stride_time_cv"],
        trunk_sway_scale=subject["trunk_sway_scale"],
    )
    for key, value in CONDITIONS[condition].items():
        if isinstance(value, dict):
            cfg["impairment"][key].update(value)
        else:
            cfg["impairment"][key] = value
    trunk_len = TRUNK_FRACTION * subject["height_m"]
    cfg["sensors"] = []
    for name in positions:
        segment, x, z = POSITIONS[name]
        z_m = z * trunk_len if segment == "trunk" else z
        cfg["sensors"].append(
            {"name": name, "segment": segment, "offset_m": [x, 0.0, round(z_m, 4)]}
        )
    return json.dumps(cfg)


# --------------------------------------------------------------------------- features


def _autocorr(x: np.ndarray) -> np.ndarray:
    n = len(x)
    x = x - x.mean()
    f = np.fft.rfft(x, 2 * n)
    ac = np.fft.irfft(f * np.conj(f))[:n]
    ac = ac / (n - np.arange(n))  # unbiased
    return ac / ac[0] if ac[0] > 0 else ac


def _peak_in(ac: np.ndarray, fs: float, lo_s: float, hi_s: float) -> tuple[int, float]:
    lo, hi = int(lo_s * fs), min(int(hi_s * fs), len(ac) - 1)
    k = lo + int(np.argmax(ac[lo : hi + 1]))
    return k, float(ac[k])


def window_features(acc: np.ndarray, gyr: np.ndarray, fs: float) -> np.ndarray:
    """Standard gait-IMU features of one window: RMS per channel, step frequency, step and
    stride regularity, symmetry, and the harmonic ratio of each accelerometer axis."""
    feats = []
    mag = np.linalg.norm(acc, axis=1)
    ac_ch = [acc[:, 0], acc[:, 1], acc[:, 2], mag]
    for ch in ac_ch:
        feats.append(np.sqrt(np.mean((ch - ch.mean()) ** 2)))
    for k in range(3):
        feats.append(np.sqrt(np.mean(gyr[:, k] ** 2)))

    ac = _autocorr(mag)
    step_k, ad1 = _peak_in(ac, fs, 0.3, 0.9)
    stride_k, ad2 = _peak_in(ac, fs, 0.9, 1.8)
    feats += [fs / step_k, ad1, ad2, abs(ad1 - ad2)]

    f0 = fs / stride_k
    n = len(acc)
    freqs = np.fft.rfftfreq(n, 1 / fs)
    win = np.hanning(n)
    for k in range(3):
        spec = np.abs(np.fft.rfft((acc[:, k] - acc[:, k].mean()) * win))
        amp = []
        for h in range(1, 21):
            band = (freqs > h * f0 - 0.15) & (freqs < h * f0 + 0.15)
            amp.append(spec[band].max() if band.any() else 0.0)
        even, odd = sum(amp[1::2]), sum(amp[0::2])
        feats.append(even / odd if odd > 0 else 0.0)
    return np.asarray(feats, dtype=float)


FEATURE_COUNT = 4 + 3 + 4 + 3


def walk_windows(sensor: dict, window_s: float, hop_s: float, skip_s: float = 2.0) -> np.ndarray:
    fs = sensor["rate_hz"]
    acc, gyr = sensor["accel"], sensor["gyro"]
    w, h, s = int(window_s * fs), int(hop_s * fs), int(skip_s * fs)
    rows = [
        window_features(acc[i : i + w], gyr[i : i + w], fs) for i in range(s, len(acc) - w + 1, h)
    ]
    return np.asarray(rows)


# --------------------------------------------------------------------------- classifier


def _fit_lda(x: np.ndarray, y: np.ndarray, shrink: float = 0.1):
    classes = np.unique(y)
    mu = np.array([x[y == c].mean(0) for c in classes])
    xc = x - mu[np.searchsorted(classes, y)]
    cov = xc.T @ xc / max(len(x) - len(classes), 1)
    d = cov.shape[0]
    cov = (1 - shrink) * cov + shrink * np.trace(cov) / d * np.eye(d)
    w = np.linalg.solve(cov, mu.T).T  # (classes, d)
    b = -0.5 * np.einsum("kd,kd->k", w, mu)  # equal priors
    return classes, w, b


def _scores(model, x: np.ndarray) -> np.ndarray:
    _, w, b = model
    return x @ w.T + b


def _auc(score: np.ndarray, positive: np.ndarray) -> float:
    order = np.argsort(score, kind="mergesort")
    ranks = np.empty(len(score))
    ranks[order] = np.arange(1, len(score) + 1)
    n_pos, n_neg = positive.sum(), (~positive).sum()
    if n_pos == 0 or n_neg == 0:
        return float("nan")
    return float((ranks[positive].sum() - n_pos * (n_pos + 1) / 2) / (n_pos * n_neg))


def _balanced_accuracy(pred: np.ndarray, truth: np.ndarray) -> float:
    return float(np.mean([np.mean(pred[truth == c] == c) for c in np.unique(truth)]))


def _standardize(train: np.ndarray, test: np.ndarray):
    mu, sd = train.mean(0), train.std(0)
    sd[sd < 1e-12] = 1.0
    return (train - mu) / sd, (test - mu) / sd


# --------------------------------------------------------------------------- study


def evaluate_position(x, y, subject, tasks, folds, repeats, seed, shuffle_labels=False):
    """Grouped cross-validation. Returns {task: (balanced accuracy per eval, auc per eval)} and
    the 5-class accuracy per eval. Evals are (repeat, fold) pairs, identical for every position."""
    rng = np.random.default_rng(seed)
    ids = np.unique(subject)
    out = {t: ([], []) for t in tasks}
    multi = []
    for _ in range(repeats):
        perm = rng.permutation(ids)
        fold_of = {s: i % folds for i, s in enumerate(perm)}
        fold = np.array([fold_of[s] for s in subject])
        yy = y.copy()
        if shuffle_labels:  # destroys the signal but keeps the subject structure
            for s in ids:
                m = subject == s
                yy[m] = rng.permutation(yy[m])
        for f in range(folds):
            tr, te = fold != f, fold == f
            xtr, xte = _standardize(x[tr], x[te])
            for t in tasks:
                keep_tr = (yy[tr] == 0) | (yy[tr] == t)
                keep_te = (yy[te] == 0) | (yy[te] == t)
                model = _fit_lda(xtr[keep_tr], yy[tr][keep_tr])
                sc = _scores(model, xte[keep_te])
                pred = model[0][np.argmax(sc, axis=1)]
                truth = yy[te][keep_te]
                out[t][0].append(_balanced_accuracy(pred, truth))
                out[t][1].append(_auc(sc[:, 1] - sc[:, 0], truth == t))
            model = _fit_lda(xtr, yy[tr])
            pred = model[0][np.argmax(_scores(model, xte), axis=1)]
            multi.append(_balanced_accuracy(pred, yy[te]))
    return out, np.asarray(multi)


def run_study(
    subjects: int = 40,
    seed: int = 1,
    duration_s: float = 40.0,
    window_s: float = 10.0,
    hop_s: float = 5.0,
    folds: int = 5,
    repeats: int = 4,
    positions=None,
    conditions=None,
    fixed_sway: float | None = None,
) -> dict:
    positions = list(positions or POSITIONS)
    conditions = list(conditions or CONDITIONS)
    if conditions[0] != "healthy":
        raise ValueError("the first condition must be 'healthy'")
    if subjects < folds:
        raise ValueError("need at least as many subjects as folds")
    ss = np.random.SeedSequence(seed)
    rng_subjects, rng_cv, rng_perm = (np.random.default_rng(s) for s in ss.spawn(3))
    subs = draw_subjects(subjects, rng_subjects)
    if fixed_sway is not None:  # ablation: remove the subject-to-subject trunk sway variation
        for sub in subs:
            sub["trunk_sway_scale"] = fixed_sway
    walk_seeds = np.random.default_rng(ss.spawn(1)[0].generate_state(1)[0]).integers(
        0, 2**62, size=(subjects, len(conditions))
    )

    feats = {p: [] for p in positions}
    labels, groups = [], []
    for si, subject in enumerate(subs):
        for ci, cond in enumerate(conditions):
            cfg = make_config(subject, cond, walk_seeds[si, ci], duration_s, positions)
            walk = _locomora.simulate_walk(cfg, 0)
            n_win = None
            for p in positions:
                f = walk_windows(walk["sensors"][p], window_s, hop_s)
                feats[p].append(f)
                n_win = len(f)
            labels += [ci] * n_win
            groups += [si] * n_win
    y, g = np.asarray(labels), np.asarray(groups)
    tasks = list(range(1, len(conditions)))

    results = {}
    for p in positions:
        x = np.vstack(feats[p])
        per_task, multi = evaluate_position(x, y, g, tasks, folds, repeats, seed + 1)
        ba = np.array([per_task[t][0] for t in tasks])  # (tasks, evals)
        results[p] = dict(
            ba_per_eval=ba.mean(0),
            multi_per_eval=multi,
            task_ba={conditions[t]: float(np.mean(per_task[t][0])) for t in tasks},
            task_auc={conditions[t]: float(np.nanmean(per_task[t][1])) for t in tasks},
        )

    # sanity check: shuffled labels must give chance level
    x_best = np.vstack(feats[positions[0]])
    chance, _ = evaluate_position(x_best, y, g, tasks, folds, repeats, seed + 2, shuffle_labels=True)
    chance_ba = float(np.mean([np.mean(chance[t][0]) for t in tasks]))

    ranking = sorted(positions, key=lambda p: -results[p]["ba_per_eval"].mean())
    best = ranking[0]
    table = []
    for p in ranking:
        e = results[p]["ba_per_eval"]
        diff = results[best]["ba_per_eval"] - e
        se_diff = diff.std(ddof=1) / np.sqrt(len(diff)) if len(diff) > 1 and p != best else 0.0
        tied = p == best or abs(diff.mean()) < 2 * se_diff
        table.append(
            dict(
                position=p,
                balanced_accuracy=float(e.mean()),
                se=float(e.std(ddof=1) / np.sqrt(len(e))),
                five_class_balanced_accuracy=float(results[p]["multi_per_eval"].mean()),
                mean_auc=float(np.mean(list(results[p]["task_auc"].values()))),
                task_balanced_accuracy=results[p]["task_ba"],
                statistically_tied_with_best=bool(tied),
            )
        )
    return dict(
        settings=dict(
            subjects=subjects, seed=seed, duration_s=duration_s, window_s=window_s, hop_s=hop_s,
            folds=folds, repeats=repeats, positions=positions, conditions=conditions,
            windows=int(len(y)), fixed_sway=fixed_sway,
        ),
        ranking=table,
        label_shuffle_balanced_accuracy=chance_ba,
    )


def format_report(res: dict) -> str:
    s = res["settings"]
    lines = [
        "# Sensor placement study",
        "",
        "Synthetic data from Locomora's kinematic model; not a statement about real sensors.",
        "",
        f"- subjects: {s['subjects']} (height, speed, variability and sway drawn per subject), seed {s['seed']}",
        f"- conditions: {', '.join(s['conditions'])}",
        *([f"- ABLATION: trunk sway scale fixed to {s['fixed_sway']:g} for every subject"] if s.get("fixed_sway") is not None else []),
        f"- {s['windows']} windows of {s['window_s']:g} s (hop {s['hop_s']:g} s) from {s['duration_s']:g} s walks",
        f"- classifier: shrinkage LDA on {FEATURE_COUNT} gait features, healthy vs each impairment,",
        f"  {s['folds']}-fold cross-validation grouped by subject, {s['repeats']} repeats",
        f"- sanity check, labels shuffled within subject: balanced accuracy {res['label_shuffle_balanced_accuracy']:.3f}"
        " (should be about 0.5)",
        "",
        "| rank | position | balanced accuracy (mean ± SE) | 5-class | mean AUC | tied with best |",
        "|---|---|---|---|---|---|",
    ]
    for i, r in enumerate(res["ranking"], 1):
        lines.append(
            f"| {i} | {r['position']} | {r['balanced_accuracy']:.3f} ± {r['se']:.3f} | "
            f"{r['five_class_balanced_accuracy']:.3f} | {r['mean_auc']:.3f} | "
            f"{'yes' if r['statistically_tied_with_best'] else 'no'} |"
        )
    lines += ["", "Balanced accuracy per task (healthy vs ...):", ""]
    conds = s["conditions"][1:]
    lines.append("| position | " + " | ".join(conds) + " |")
    lines.append("|---|" + "---|" * len(conds))
    for r in res["ranking"]:
        lines.append(
            f"| {r['position']} | " + " | ".join(f"{r['task_balanced_accuracy'][c]:.3f}" for c in conds) + " |"
        )
    lines += [
        "",
        "SE comes from the cross-validation evaluations, which share subjects, so it understates the",
        "real uncertainty. 'Tied' means the paired difference to the best position is under 2 SE.",
        "",
    ]
    return "\n".join(lines)


def aggregate(results: list[dict]) -> dict:
    """Combine studies run with different seeds: mean balanced accuracy, its spread across
    seeds, mean rank and how often each position is in the top three."""
    positions = [r["position"] for r in results[0]["ranking"]]
    n = len(results)
    rows = []
    for p in positions:
        ba, ranks = [], []
        for res in results:
            order = [r["position"] for r in res["ranking"]]
            ranks.append(order.index(p) + 1)
            ba.append(next(r for r in res["ranking"] if r["position"] == p)["balanced_accuracy"])
        rows.append(
            dict(
                position=p,
                balanced_accuracy=float(np.mean(ba)),
                sd_across_seeds=float(np.std(ba, ddof=1)) if n > 1 else 0.0,
                mean_rank=float(np.mean(ranks)),
                best_rank=int(min(ranks)),
                worst_rank=int(max(ranks)),
                in_top3=int(sum(r <= 3 for r in ranks)),
            )
        )
    rows.sort(key=lambda r: r["mean_rank"])
    return dict(
        seeds=[r["settings"]["seed"] for r in results],
        settings=results[0]["settings"],
        ranking=rows,
        label_shuffle_balanced_accuracy=float(
            np.mean([r["label_shuffle_balanced_accuracy"] for r in results])
        ),
    )


def format_multi_report(agg: dict) -> str:
    s, n = agg["settings"], len(agg["seeds"])
    lines = [
        "# Sensor placement study (several seeds)",
        "",
        "Synthetic data from Locomora's kinematic model; not a statement about real sensors.",
        "",
        f"- {n} independent studies, seeds {agg['seeds'][0]}..{agg['seeds'][-1]}, each with {s['subjects']} new subjects",
        f"- conditions: {', '.join(s['conditions'])}",
        *([f"- ABLATION: trunk sway scale fixed to {s['fixed_sway']:g} for every subject"] if s.get("fixed_sway") is not None else []),
        f"- classifier: shrinkage LDA on {FEATURE_COUNT} gait features, grouped-by-subject cross-validation",
        f"- sanity check, labels shuffled: balanced accuracy {agg['label_shuffle_balanced_accuracy']:.3f} (about 0.5 expected)",
        "",
        "| position | mean balanced accuracy | SD across seeds | mean rank | best / worst rank | top 3 in |",
        "|---|---|---|---|---|---|",
    ]
    for r in agg["ranking"]:
        lines.append(
            f"| {r['position']} | {r['balanced_accuracy']:.3f} | {r['sd_across_seeds']:.3f} | "
            f"{r['mean_rank']:.1f} | {r['best_rank']} / {r['worst_rank']} | {r['in_top3']} of {n} |"
        )
    lines += [
        "",
        "Positions whose mean accuracies differ by less than about twice the SD across seeds should",
        "be read as tied.",
        "",
    ]
    return "\n".join(lines)


def main(argv=None) -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--subjects", type=int, default=40)
    ap.add_argument("--seed", type=int, default=1)
    ap.add_argument("--duration", type=float, default=40.0, help="seconds per walk")
    ap.add_argument("--repeats", type=int, default=4)
    ap.add_argument("--seeds", type=int, default=1,
                    help="run this many studies with consecutive seeds and aggregate the ranking")
    ap.add_argument("--fixed-sway", type=float, default=None,
                    help="ablation: use this trunk sway scale for all subjects (0 = no trunk rotation)")
    ap.add_argument("--out", default="placement-report")
    a = ap.parse_args(argv)
    out = pathlib.Path(a.out)
    out.mkdir(parents=True, exist_ok=True)
    results = [
        run_study(subjects=a.subjects, seed=a.seed + k, duration_s=a.duration, repeats=a.repeats,
                  fixed_sway=a.fixed_sway)
        for k in range(a.seeds)
    ]
    if a.seeds == 1:
        (out / "results.json").write_text(json.dumps(results[0], indent=2) + "\n")
        text = format_report(results[0])
    else:
        agg = aggregate(results)
        (out / "results.json").write_text(json.dumps(dict(aggregate=agg, studies=results), indent=2) + "\n")
        text = format_multi_report(agg)
    (out / "report.md").write_text(text)
    print(text)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
