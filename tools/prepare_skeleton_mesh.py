#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Turn the poseable-skeleton STL parts into Locomora segment meshes at real human size.

Input : a directory with the STL parts (binary STL), as shipped with the model.
Output: one binary STL per Locomora segment group, in METRES, in the segment's own frame
        (origin at the proximal joint, x forward, y left, z up, standing pose = identity),
        fitted to a subject of the requested height, plus fit.json and an assembled
        standing skeleton for quick viewing.

Scale: the model is a 1:10 print in millimetres, so one model unit is one real centimetre
and the standing skeleton is 175.0 units tall -> 1.75 m. Metres = units * 0.01.
Axes: the model faces -y with +z up and its left parts at +x; Locomora is x forward, y left,
z up, so (X, Y, Z) = (-y, x, z - floor).

The joint centres below were read off the meshes by inspection and are ESTIMATES (see
JOINTS). The anthropometric proportions are the same unverified fractions as
core/include/locomora/skeleton.hpp, except the head, which here includes the neck (0.182 H,
shoulder line to vertex) so the assembled skeleton is exactly H tall.
"""
import argparse
import json
import pathlib
import struct

import numpy as np

UNIT_TO_M = 0.01
MODEL_HEIGHT_UNITS = 175.0

# Joint centres in MODEL coordinates (x, y, z), left side; right = mirror in x.
JOINTS = {
    "hip": (8.2, 6.1, 124.3),      # femoral head centre
    "knee": (6.45, 7.4, 84.8),     # femoral condyle centre
    "ankle": (3.7, 6.1, 37.0),     # talar dome, 6.8 units above the sole (= 0.039 H)
    "neck": (0.5, 3.0, 175.0),     # shoulder line, on the midline
}
MODEL_FOOT_LENGTH = 22.6           # units (heel to toe, from the STL)
MODEL_HEEL_BEHIND_ANKLE = 5.8      # model y of the heel (11.9) minus ankle y
MODEL_TOE_AHEAD_OF_ANKLE = 16.8    # ankle y minus model y of the toe (-10.7)

# Same fractions of height as Proportions in skeleton.hpp (unverified), head incl. neck.
PROP = dict(hip=0.530, knee=0.285, ankle=0.039, trunk=0.288, head=0.182, foot=0.152,
            ankle_from_heel=0.25, hip_spacing=0.100)

GROUPS = {  # name: (parts, origin joint)
    "pelvis": (["pelvis"], "hip_mid"),
    "trunk": (["spine-low", "ribcage", "shoulder-l", "shoulder-r"], "hip_mid"),
    "head": (["skull", "neck"], "neck"),
    "thigh_left": (["thigh-l"], "hip_l"), "thigh_right": (["thigh-r"], "hip_r"),
    "shank_left": (["shin-l"], "knee_l"), "shank_right": (["shin-r"], "knee_r"),
    "foot_left": (["foot-l"], "ankle_l"), "foot_right": (["foot-r"], "ankle_r"),
    "arm_left": (["humerus-l", "forearm-l", "hand-l"], "shoulder_l"),
    "arm_right": (["humerus-r", "forearm-r", "hand-r"], "shoulder_r"),
}


def read_stl(path):
    b = pathlib.Path(path).read_bytes()
    n = struct.unpack("<I", b[80:84])[0]
    if 84 + 50 * n != len(b):
        raise SystemExit(f"{path}: not a binary STL")
    rec = np.frombuffer(b[84:], dtype=np.dtype([("n", "<f4", 3), ("v", "<f4", (3, 3)), ("a", "<u2")]))
    return rec["v"].astype(np.float64)  # (n, 3, 3)


def write_stl(path, tris, name):
    t = np.asarray(tris, dtype=np.float32)
    nrm = np.cross(t[:, 1] - t[:, 0], t[:, 2] - t[:, 0])
    ln = np.linalg.norm(nrm, axis=1, keepdims=True)
    nrm = np.where(ln > 0, nrm / np.where(ln > 0, ln, 1), 0).astype(np.float32)
    rec = np.zeros(len(t), dtype=np.dtype([("n", "<f4", 3), ("v", "<f4", (3, 3)), ("a", "<u2")]))
    rec["n"], rec["v"] = nrm, t
    with open(path, "wb") as f:
        f.write(name.encode()[:79].ljust(80, b" "))
        f.write(struct.pack("<I", len(t)))
        f.write(rec.tobytes())


def to_locomora(tris, floor):
    """Model units -> metres, model axes -> Locomora axes (floor at z = 0)."""
    x, y, z = tris[..., 0], tris[..., 1], tris[..., 2]
    return np.stack([-y, x, z - floor], axis=-1) * UNIT_TO_M


def joint_lm(p, floor, mirror=False):
    x, y, z = p
    return np.array([-y, -x if mirror else x, z - floor]) * UNIT_TO_M


def fit(height, parts_dir, out_dir):
    parts_dir, out_dir = pathlib.Path(parts_dir), pathlib.Path(out_dir)
    out_dir.mkdir(parents=True, exist_ok=True)
    meshes = {p.stem: read_stl(p) for p in parts_dir.glob("*.stl")}
    floor = min(m[..., 2].min() for k, m in meshes.items() if k.startswith("foot"))
    top = max(m[..., 2].max() for m in meshes.values())
    model_h = (top - floor) * UNIT_TO_M
    s = height / model_h

    # model-side joint origins in Locomora axes (metres, unscaled)
    mj = {
        "hip_l": joint_lm(JOINTS["hip"], floor), "hip_r": joint_lm(JOINTS["hip"], floor, True),
        "knee_l": joint_lm(JOINTS["knee"], floor), "knee_r": joint_lm(JOINTS["knee"], floor, True),
        "ankle_l": joint_lm(JOINTS["ankle"], floor), "ankle_r": joint_lm(JOINTS["ankle"], floor, True),
        "neck": joint_lm(JOINTS["neck"], floor),
    }
    mj["hip_mid"] = 0.5 * (mj["hip_l"] + mj["hip_r"])
    # shoulder joint: centroid of the top of each humerus
    for side, key in (("l", "humerus-l"), ("r", "humerus-r")):
        m = meshes[key].reshape(-1, 3)
        m = m[m[:, 2] > m[:, 2].max() - 6.0]
        mj[f"shoulder_{side}"] = to_locomora(m.mean(0), floor)

    H = height
    hip_h, knee_h, ankle_h = PROP["hip"] * H, PROP["knee"] * H, PROP["ankle"] * H
    hs = PROP["hip_spacing"] * H / 2
    thigh_len, shank_len = hip_h - knee_h, knee_h - ankle_h
    trunk_len, head_len = PROP["trunk"] * H, PROP["head"] * H
    foot_len = PROP["foot"] * H
    heel_behind = PROP["ankle_from_heel"] * foot_len
    toe_ahead = foot_len - heel_behind

    def dist_z(a, b):
        return abs(mj[a][2] - mj[b][2])

    model_thigh, model_shank = dist_z("hip_l", "knee_l"), dist_z("knee_l", "ankle_l")
    model_trunk, model_head = dist_z("hip_mid", "neck"), (top - floor) * UNIT_TO_M - mj["neck"][2]
    model_hs = mj["hip_l"][1]

    # subject-side origins in the standing pose (world, metres)
    world = {
        "hip_mid": np.array([0, 0, hip_h]),
        "hip_l": np.array([0, hs, hip_h]), "hip_r": np.array([0, -hs, hip_h]),
        "knee_l": np.array([0, hs, knee_h]), "knee_r": np.array([0, -hs, knee_h]),
        "ankle_l": np.array([0, hs, ankle_h]), "ankle_r": np.array([0, -hs, ankle_h]),
        "neck": np.array([0, 0, hip_h + trunk_len]),
    }
    for side, sign in (("l", 1), ("r", -1)):
        off = mj[f"shoulder_{side}"] - mj["hip_mid"]          # model offset from the hip centre
        world[f"shoulder_{side}"] = world["hip_mid"] + np.array([off[0] * s, off[1] * s, 0]) + \
            np.array([0, 0, trunk_len])

    scales = {  # (sx forward, sy lateral, sz along the segment)
        "pelvis": (s, hs / model_hs, s), "trunk": (s, s, trunk_len / model_trunk),
        "head": (s, s, head_len / model_head),
        "thigh": (s, s, thigh_len / model_thigh), "shank": (s, s, shank_len / model_shank),
        "foot": (foot_len / (MODEL_FOOT_LENGTH * UNIT_TO_M), s, s), "arm": (s, s, s),
    }
    info, assembled, limits = {}, [], {}
    for name, (parts, origin) in GROUPS.items():
        tris = np.concatenate([to_locomora(meshes[p], floor) for p in parts])
        o = mj[origin]
        local = tris - o
        sx, sy, sz = scales[name.split("_")[0]]
        local = local * np.array([sx, sy, sz])
        write_stl(out_dir / f"{name}.stl", local, f"locomora {name}")
        placed = local + world[origin]
        assembled.append(placed)
        lo, hi = local.reshape(-1, 3).min(0), local.reshape(-1, 3).max(0)
        info[name] = dict(parts=parts, origin_joint=origin, scale=[sx, sy, sz],
                          triangles=int(len(local)),
                          local_bbox_min=lo.round(4).tolist(), local_bbox_max=hi.round(4).tolist())
    full = np.concatenate([a for n, a in zip(GROUPS, assembled) if not n.startswith("arm")])
    with_arms = np.concatenate(assembled)
    write_stl(out_dir / "skeleton_standing_no_arms.stl", full, "locomora standing skeleton")
    write_stl(out_dir / "skeleton_standing_with_arms.stl", with_arms, "locomora standing skeleton + arms")
    pts = full.reshape(-1, 3)
    result = dict(
        height_m=H, model_height_m=round(model_h, 4), uniform_scale=round(s, 4),
        assembled_no_arms_height_m=round(float(pts[:, 2].max() - pts[:, 2].min()), 4),
        assembled_lowest_point_m=round(float(pts[:, 2].min()), 4),
        units="metres; segment frames x forward, y left, z up; standing pose = identity",
        joints_model_units=JOINTS, groups=info,
        origins_standing_m={k: v.round(4).tolist() for k, v in world.items()},
    )
    (out_dir / "fit.json").write_text(json.dumps(result, indent=2) + "\n")
    return result, full, with_arms


def preview(path, full, with_arms):
    import matplotlib
    matplotlib.use("Agg")
    import matplotlib.pyplot as plt
    fig, axs = plt.subplots(1, 3, figsize=(13, 8))
    for ax, (t, i, j) in zip(axs, [("front (y, z)", 1, 2), ("side (x, z)", 0, 2), ("top (x, y)", 0, 1)]):
        for pts, c in ((with_arms.reshape(-1, 3), "#b8b8b8"), (full.reshape(-1, 3), "#2a6fbb")):
            q = pts[::40]
            ax.scatter(q[:, i], q[:, j], s=0.4, c=c)
        ax.set_aspect("equal"); ax.set_title(t + " [m]"); ax.grid(alpha=0.3)
    axs[0].axhline(0, c="k", lw=0.5)
    plt.tight_layout(); plt.savefig(path, dpi=80)


if __name__ == "__main__":
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("parts_dir"); ap.add_argument("out_dir")
    ap.add_argument("--height", type=float, default=1.75, help="subject height in metres")
    ap.add_argument("--preview", help="write a 3-view PNG (needs matplotlib)")
    a = ap.parse_args()
    res, full, with_arms = fit(a.height, a.parts_dir, a.out_dir)
    print(json.dumps({k: res[k] for k in ("height_m", "model_height_m", "uniform_scale",
                                           "assembled_no_arms_height_m", "assembled_lowest_point_m")}, indent=2))
    for n, g in res["groups"].items():
        print(f"{n:12s} tris={g['triangles']:6d} scale={np.round(g['scale'], 3).tolist()}")
    if a.preview:
        preview(a.preview, full, with_arms)
