# Locomora skeleton meshes (real size)

Derived from "Poseable Human Skeleton, display, 1/10th scale model" (the STL parts you supplied).

**Source:** https://www.printables.com/model/740278-poseable-human-skeleton-display-110th-scale
by "Ugly Robot" (Printables user UglyRobot_801368; the page says it was imported from
Thingiverse and credits NIH.gov for the CT scan and "falanx" for a bottlecap model).

**License status: not stated.** The model page names no Creative Commons license, only
Printables' general terms, and the archive contained no license or attribution file. Until the
license of the original model is confirmed and allows redistribution under Apache-2.0 terms (or
you get the author's permission), do **not** commit these meshes or the original STL files to the
public repository. The tool in `tools/` is original code and can be committed; the meshes should
be regenerated locally from the STL files instead.

## What was done

- The model is a 1:10 print in millimetres: one model unit = 1 real centimetre. The assembled
  skeleton is 175.0 units tall, so metres = units x 0.01, and it comes out at 1.750 m.
- Axes converted from the model (faces -y, +z up, left parts at +x) to Locomora (x forward,
  y left, z up): (X, Y, Z) = (-y, x, z - floor).
- Parts are grouped into Locomora segments: pelvis, trunk (spine, ribcage, scapulae/clavicles),
  head (skull, neck), thigh/shank/foot per side, and optional `arm_left`/`arm_right` (the model
  holds its arms forward; Locomora has no arm segments yet, so they are kept apart).
- Each group is written in its own segment frame (origin at the proximal joint, standing pose =
  identity) in metres, then fitted to the subject: segment lengths use the same proportions as
  `skeleton.hpp`, foot length is stretched along x, pelvis width along y.
- Joint centres (hip, knee, ankle, neck, shoulder) are **estimates read off the meshes**, not
  anatomical measurements.

## Use

```bash
python3 tools/prepare_skeleton_mesh.py PARTS_DIR OUT_DIR --height 1.75 --preview preview.png
```

`meshes_1.75m/` holds the result for 1.75 m; `fit.json` lists origins, scales and bounding boxes.
Assembled check: height 1.7497 m, lowest point 0.3 mm above the floor. Other heights were checked
at 1.60 m (1.5997) and 1.90 m (1.8996).

## Caveats

- `head_length` in `core/include/locomora/skeleton.hpp` (0.130 H) has no neck, so the standing
  body is 0.948 H tall. The tool uses 0.182 H (shoulder line to vertex) so the skeleton is H tall.
  Suggested one-line fix for the next release: change that default to 0.182 and its comment.
- Meshes are rigid per segment: no spine bending, no arm swing, no scapular motion.
- The foot mesh is stretched in x (about 18 %) to match Locomora's foot length.
