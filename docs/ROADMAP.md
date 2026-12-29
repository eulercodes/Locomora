# Roadmap

Dates are intentionally absent. Each milestone has an **exit criterion**; we move on when it is
met, not when a calendar says so.

## 0.1 Project skeleton (released)

Build system, CI on Linux/Windows/macOS, deterministic RNG, backend registry, CLI shell, Qt
shell, Python bindings, documentation, repository health files.

*Exit criterion:* CI is green on all three operating systems, including the Qt build and the GUI
smoke test.

## 0.2 Kinematic engine (this release)

*Status:* implemented. Differences from the plan: no replay of public gait data yet (a parametric
walker only), and the Qt side is untouched. The walker is unvalidated against real data.

- Skeleton model (segments, joints, anthropometric defaults) and trajectory type.
- Kinematic backend: parametric walking cycle and replay of public gait data, with controlled
  perturbations (speed, step asymmetry, stride variability, trunk sway).
- Virtual IMU: accelerometer and gyroscope at any point attached to a segment, with noise, bias,
  scale error, mounting offset and orientation jitter.
- Configuration file format and `locomora run config` in the CLI.

*Exit criterion:* a documented walk generated from a config file reproduces exactly from the same
seed, and the virtual IMU matches an independent analytical check (for example a pure rotation
giving known centripetal acceleration).

## 0.3 Viewer and sensor placement

*Status:* the batch placement study and its report are done
([PLACEMENT_STUDY.md](PLACEMENT_STUDY.md)); a first Qt viewer is written (replay with the skeleton
meshes or a stick figure, orbit camera, sensor dots, accelerometer plot, play/pause/scrub) but **has never been compiled or
run by its author**: Qt is unavailable in the development sandbox, so the first CI run is the first
test. Its geometry (bones, camera projection) lives in Qt-free `core/src/scene.cpp` and is unit
tested. Not done: interactive sensor placement, gyroscope plots, swinging arms (the arms are rigid with
the trunk).

- Skeleton viewer with playback (stick figure first; STL meshes later).
- Place virtual sensors interactively; plot accelerometer and gyroscope signals.
- Batch placement study: sweep sensor positions over simulated bodies and impairments and rank
  them by how well a simple baseline classifier separates conditions.

*Exit criterion:* a ranked placement report for sternum, upper back and neck positions, produced
by a script and reproducible from a seed.

## 0.4 Sim-vs-real comparison

*Status: tooling done (`python -m locomora.compare`, see [SIM_VS_REAL.md](SIM_VS_REAL.md)); not yet run on a public dataset.*

- Import real IMU recordings (CSV first).
- Compare distributions of simulated and real signals: spectra, stride-time statistics, step
  regularity, amplitude, per-axis moments.
- Report the sim-to-real gap as numbers and plots. See [VALIDATION.md](VALIDATION.md).

*Exit criterion:* the comparison runs on at least one public dataset and its results are
documented, including where the simulation clearly disagrees with reality.

## 0.5 Dataset export

- HDF5 or Parquet writer plus JSON metadata, following [DATA_FORMAT.md](DATA_FORMAT.md).
- Subject-level grouping so downstream code can split by subject.
- Python loader helpers.

*Exit criterion:* a dataset round-trips through Python and carries every parameter needed to
regenerate it.

## 0.6 Body models and randomization

- **Skeleton-only** mode (default, compact) and **fuller body** mode, switched by check boxes in
  the app and flags in the CLI.
- Fuller body mode adds BMI, body mass, segment masses and further anthropometric measurements.
- **Synthesis mode** randomizes body parameters within documented, population-informed ranges to
  diversify generated data.

*Exit criterion:* body parameters demonstrably change simulated signals in physically sensible
directions (tested), and ranges and their sources are documented.

## 0.7 Physics backend

- Second backend behind `MotionBackend` using a physics engine (candidates: MuJoCo, OpenSim;
  choice made then, based on build portability and licensing).
- Pendant or garment dynamics (a free-swinging mass on a chain) as part of the sensor model.
- Impairment models (for example weakness, stiffness, leg-length difference) expressed as
  physical parameters.

*Exit criterion:* for normal walking, the physics backend reproduces the kinematic reference
within documented tolerances.

## 1.0 Stable

Stable file formats, stable Python API, signed installers for all three platforms, a published
validation report.

## Deliberately out of scope

- Diagnosis, screening or any medical claim.
- Training or shipping clinical models. Locomora produces data and tools, not clinical software.
