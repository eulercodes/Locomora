#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Decimate the fitted skeleton meshes into small per-segment meshes for the viewer.

Input : assets/models/skeleton/*.stl and fit.json (made by prepare_skeleton_mesh.py).
Output: assets/models/skeleton/lowpoly/<segment>.stl, one per Locomora segment (the names of
        locomora::segment_name()), in metres in the segment frame, for a 1.75 m subject.
The arms have no segment of their own in the kinematic model, so they are moved into the trunk
frame and merged with the trunk (they do not swing). The viewer draws these with a software
painter, hence the small triangle budgets (about 9000 in total).
"""
import json
import pathlib
import struct
import sys

import numpy as np

try:
    import fast_simplification
except ImportError:
    sys.exit("pip install fast-simplification")

HERE = pathlib.Path(__file__).resolve().parent
SRC = HERE.parent / "assets" / "models" / "skeleton"
OUT = SRC / "lowpoly"

BUDGET = {  # triangles per mesh
    "pelvis": 1000, "trunk": 2500, "head": 1000,
    "thigh_left": 700, "thigh_right": 700, "shank_left": 700, "shank_right": 700,
    "foot_left": 900, "foot_right": 900,
}
ARM_BUDGET = 800


def read_stl(path):
    b = pathlib.Path(path).read_bytes()
    n = struct.unpack("<I", b[80:84])[0]
    assert 84 + 50 * n == len(b), f"{path}: not a binary STL"
    rec = np.frombuffer(b[84:], dtype=np.dtype([("n", "<f4", 3), ("v", "<f4", (3, 3)), ("a", "<u2")]))
    return rec["v"].astype(np.float64)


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


def decimate(tris, target):
    pts = tris.reshape(-1, 3)
    key = np.round(pts / 1e-6).astype(np.int64)
    uniq, first, inv = np.unique(key, axis=0, return_index=True, return_inverse=True)
    verts = pts[first]
    faces = inv.reshape(-1, 3).astype(np.int32)
    faces = faces[(faces[:, 0] != faces[:, 1]) & (faces[:, 1] != faces[:, 2]) & (faces[:, 0] != faces[:, 2])]
    if len(faces) <= target:
        return verts[faces]
    v2, f2 = fast_simplification.simplify(verts, faces, target_reduction=1.0 - target / len(faces))
    return v2[f2]


def main():
    fit = json.loads((SRC / "fit.json").read_text())
    OUT.mkdir(exist_ok=True)
    org = {k: np.array(v) for k, v in fit["origins_standing_m"].items()}
    total = 0
    for name, budget in BUDGET.items():
        tris = decimate(read_stl(SRC / f"{name}.stl"), budget)
        if name == "trunk":
            for side in ("left", "right"):
                arm = decimate(read_stl(SRC / f"arm_{side}.stl"), ARM_BUDGET)
                shoulder = org[f"shoulder_{side[0]}"] - org["hip_mid"]  # arm origin in trunk frame
                tris = np.concatenate([tris, arm + shoulder])
        write_stl(OUT / f"{name}.stl", tris, f"locomora lowpoly {name}")
        total += len(tris)
        print(f"{name:12s} {len(tris):6d} triangles")
    print(f"total {total} triangles")


if __name__ == "__main__":
    main()
