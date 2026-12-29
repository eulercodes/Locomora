# Skeleton meshes

Rigid per-segment meshes of a human skeleton, scaled to real size (a 1.75 m subject), for the
viewer planned in milestone 0.3. One binary STL per Locomora segment group, in metres, in the
segment's own frame (origin at the proximal joint, x forward, y left, z up, standing pose =
identity). `fit.json` lists origins, scales and bounding boxes.

## Source and license

Derived from "Poseable Human Skeleton, display, 1/10th scale model" by Ugly Robot
(Printables user UglyRobot_801368):
https://www.printables.com/model/740278-poseable-human-skeleton-display-110th-scale
The model is licensed under the MIT License (per the repository owner; the Printables page itself
does not state a license, so keep the evidence of the original license, for example a link to the
Thingiverse original). The MIT License text is in [LICENSE-MODEL.md](LICENSE-MODEL.md). Locomora itself is also MIT, but
with a different copyright holder, so these files keep their own notice.

## How they were made

`tools/prepare_skeleton_mesh.py` converts the original parts (1:10 print in millimetres, so one
model unit = 1 cm, 175.0 units tall -> 1.75 m), maps the axes to Locomora's, groups the parts into
segments and fits segment lengths to a subject height:

```bash
python3 tools/prepare_skeleton_mesh.py PARTS_DIR OUT_DIR --height 1.75 --preview preview.png
```

Joint centres are estimates read off the meshes, not anatomical measurements. The meshes are rigid
(no spine bending, no arm swing). The arms are separate groups because the model holds them
forward and Locomora has no arm segments yet. The head here includes the neck (0.182 H) so the
assembled skeleton is exactly H tall.

## Low-poly set for the viewer

`lowpoly/<segment>.stl` (9 files, about 10,700 triangles in total) are decimated copies of the
meshes above, made by `tools/make_lowpoly_skeleton.py` (needs `pip install fast-simplification`).
They are named after `locomora::segment_name()`, so the viewer can attach each to its segment.
The arms have no segment in the kinematic model, so they are merged into the trunk mesh and do not
swing; they keep the pose of the source model (forearms forward). They are embedded in the
`locomora-gui` executable and are derived from the same MIT-licensed model
(see LICENSE-MODEL.md).
