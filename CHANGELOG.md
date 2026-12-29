# Changelog

All notable changes to this project are documented here.
The format follows [Keep a Changelog](https://keepachangelog.com/en/1.1.0/), and the project
follows [Semantic Versioning](https://semver.org/) (pre-1.0: minor versions may break APIs).

## [Unreleased]

### Added
- Viewer: draws the real skeleton meshes (low-poly set, embedded in the executable) instead of
  the stick figure; a "Skeleton" checkbox switches back. Core `mesh.hpp` (STL parsing, projection,
  shading) is unit tested; `tools/make_lowpoly_skeleton.py` makes the meshes.
- Qt viewer (untested until CI): replay of a generated walk as a 3D stick figure (QPainter, no
  OpenGL), orbit/zoom, virtual sensors, accelerometer plot with cursor, File > Open configuration,
  new random seed. `locomora-gui --screenshot FILE --screenshot-time SECONDS`.
- `simulate_walk_with_motion()` returns the trajectory with the recording; `scene.hpp` holds the
  viewer geometry (bones, sensor positions, orbit camera) with unit tests.
- `python -m locomora.compare`: loads a real IMU CSV (unit and time-unit detection), computes
  orientation-invariant window features and compares their distributions and the vertical
  spectrum with simulated walks. Tested on stand-in data only. See docs/SIM_VS_REAL.md.

### Changed
- License changed from Apache-2.0 to MIT (all source headers, LICENSE, NOTICE, packaging metadata).

### Fixed
- Windows (MSVC): the CSV writer used `fopen`, which `/W4 /WX` rejects (C4996); it now uses a
  standard stream.
- Step-time asymmetry produced jumps of about 5 m/s^2 in the vertical trunk acceleration twice
  per stride (the two pelvis-height dips stopped cancelling at their edges). The dip profile is
  now smooth for any asymmetry; a regression test checks it.
- The double-support pelvis height is sized from the shorter leg, and `ik_clamped_fraction` now
  counts only reach errors above 2 mm.

### Added
- Sensor placement study: `python -m locomora.placement` ranks six trunk and pelvis positions
  by grouped cross-validated classification of simulated impairments; reproducible from a seed;
  `docs/PLACEMENT_STUDY.md` with an 8-seed result (the trunk positions are statistically tied).
- Real-size skeleton meshes (`assets/models/skeleton`, MIT, see NOTICE) and the script that
  fits them to a subject height (`tools/prepare_skeleton_mesh.py`).
- `locomora-gui --screenshot FILE` renders the main window to a PNG; CI uploads one from the
  Linux Qt 6.8 job.
- `tools/make_example_figure.py` and `docs/images/example-signals.png`.

## [0.2.0] - 2026-12-22

Kinematic engine: simulate walks, record them with virtual IMUs, write datasets.

### Added
- Skeleton model (9 segments) with anthropometric proportions, **not verified against primary
  sources** (see `docs/ANTHROPOMETRY.md`), and a trajectory type.
- Kinematic motion backend (`"kinematic"`): pelvis path, planted feet, cubic swing arcs and
  two-bone IK legs; controls for speed, cadence, stride variability and trunk sway; impairments
  for step-time asymmetry, step-length asymmetry, leg-length difference and swing clearance.
- Walk diagnostics (stride statistics, contact slip, swing clearance, IK clamping).
- Virtual IMU: specific force and angular rate from the trajectory, boxcar decimation, white
  noise, bias and bias random walk, scale error, misalignment, saturation, quantization, and
  per-walk mount jitter. Checked against analytic cases (rest, rotation, translation,
  sinusoid, O(h^2) convergence).
- Strict JSON configuration (unknown keys rejected) and `locomora example-config` / `locomora run`.
- Dataset writer: `manifest.json`, one JSON and one CSV per walk and sensor (format version 1).
- Python: `simulate_walk`, `run`, `default_config_json` (numpy arrays); `numpy` is now a dependency.
- Vendored nlohmann/json 3.11.3 (MIT).

### Changed
- `list_backends()` and `locomora backends` now report `kinematic`.
- `MotionBackend` gained `generate(...)`.

### Known limitations
- The gait is a generic parametric model that has not been compared with real data. Pelvis
  vertical range and peak hip/knee flexion are higher than typical reports.
- No Qt viewer yet; the Qt application remains a shell.

## [0.1.0] - 2026-12-19

Project skeleton. No simulation yet.

### Added
- CMake build with presets; options for CLI, Qt app, Python bindings and tests.
- `locomora_core`: deterministic PCG32 random generator (`Rng`) with stream splitting, and the
  `MotionBackend` interface with a `BackendRegistry`.
- `locomora` CLI: `info`, `backends`, `rng`.
- Qt 6 application shell with an offscreen smoke test.
- Python bindings (`Rng`, `list_backends`) built with scikit-build-core and pybind11.
- Unit tests (doctest) and Python tests.
- GitHub Actions: CI on Linux, Windows and macOS; release packaging workflow.
- Documentation, issue and pull request templates, banner, logo and social preview.

[Unreleased]: https://github.com/eulercodes/Locomora/compare/v0.2.0...HEAD
[0.2.0]: https://github.com/eulercodes/Locomora/compare/v0.1.0...v0.2.0
[0.1.0]: https://github.com/eulercodes/Locomora/releases/tag/v0.1.0
