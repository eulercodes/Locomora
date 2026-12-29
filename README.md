<p align="center">
  <img src="assets/banner.png" alt="Locomora: synthetic gait and wearable-sensor simulation" width="100%">
</p>

<p align="center">
  <a href="https://github.com/eulercodes/Locomora/actions/workflows/ci.yml"><img alt="CI" src="https://github.com/eulercodes/Locomora/actions/workflows/ci.yml/badge.svg"></a>
  <a href="LICENSE"><img alt="License: MIT" src="https://img.shields.io/badge/license-MIT-blue.svg"></a>
  <img alt="Platforms: Linux, Windows, macOS" src="https://img.shields.io/badge/platforms-Linux%20%7C%20Windows%20%7C%20macOS-lightgrey.svg">
  <img alt="C++20" src="https://img.shields.io/badge/C%2B%2B-20-00599C.svg">
  <img alt="Status: pre-alpha" src="https://img.shields.io/badge/status-pre--alpha-orange.svg">
</p>

# Locomora

**Locomora generates synthetic walking data and the signals a wearable sensor would record from it.**
It exists to answer one research question cheaply, before any hardware is built: *where on the body
should a sensor sit, and what can it tell us about how a person walks?*

Locomora is a C++20 engine with three front ends: a headless command-line tool, a Qt 6 desktop
application, and Python bindings. Datasets are reproducible from a configuration file and a
random seed.

> **Status: pre-alpha (v0.2.0, kinematic engine).**
> You can simulate walks from a JSON configuration, record them with virtual IMUs and write CSV
> datasets from the command line or Python. The Qt application is still only a shell, there is no
> viewer yet, and the gait model is a **generic parametric walker that has not been validated
> against real data** (see [docs/ANTHROPOMETRY.md](docs/ANTHROPOMETRY.md)). See the
> [roadmap](docs/ROADMAP.md).
>
> **Research software. Not a medical device.** Nothing here diagnoses, treats or screens for any
> condition. See [docs/DATA_ETHICS.md](docs/DATA_ETHICS.md).

## Why

Gait carries information about a person's health, and a single worn sensor can capture part of it.
But collecting labeled data from people with specific impairments is slow, expensive and
ethically heavy. Simulation can help in two ways:

1. **Design decisions.** Compare virtual sensor placements (for example sternum, upper back, behind
   the neck) across many simulated bodies and impairments *before* building a device.
2. **Training data.** Generate labeled signals where the ground truth (which impairment, how
   severe) is known exactly, to pre-train models that are later fine-tuned on real recordings.

Simulation never replaces real data. Locomora therefore treats **measuring the gap between
simulated and real signals** as a first-class feature ([docs/VALIDATION.md](docs/VALIDATION.md)).

## What works today

| Component | State |
|---|---|
| Deterministic random core (PCG32, identical across platforms) | working, tested |
| Motion-backend registry (plug-in point for kinematic and physics backends) | working, tested |
| CLI: `info`, `backends`, `rng`, `example-config`, `run` | working, tested |
| Qt 6 application shell (menus, about dialog, smoke test) | written; first CI build pending |
| Python bindings (`Rng`, `simulate_walk`, `run`, ...) | working, tested |
| Kinematic motion backend, skeleton model, impairments | working, tested; parametric and unvalidated |
| Virtual IMU with noise, bias, scale, misalignment, quantization, mount jitter | working, tested against analytic cases |
| JSON configuration (strict) and CSV + JSON dataset output | working, tested |
| Dataset export (HDF5 or Parquet) | planned, v0.5 |
| Body randomization (BMI, mass, proportions), skeleton-only or fuller body | planned, v0.6 |
| Physics backend | planned, v0.7 |

## What it produces

![Virtual IMU signals from simulate_walk(): a healthy-like walk and an asymmetric walk, with their spectra](docs/images/example-signals.png)

*Synthetic sternum-IMU signals from `locomora.simulate_walk()` (regenerate with
`tools/make_example_figure.py`). The step-time asymmetry in the right-hand walk adds a stride-rate
component and extra harmonics. These are model outputs, not measurements; see
[docs/ANTHROPOMETRY.md](docs/ANTHROPOMETRY.md) for what the model gets wrong.*

## Desktop application

The Qt window replays a simulated walk on the skeleton model (or a stick figure) with the virtual
sensors and an accelerometer plot. Rendering is in software (QPainter), so very old machines may
play it below real time; untick "Skeleton" for the lighter stick figure. It was written without being able to compile Qt, so treat it as unverified
until CI is green.

<!-- DEMO -->
[![Locomora desktop application replaying a simulated walk](docs/images/locomora-demo.gif)](docs/media/locomora-demo.mp4)

*Click the animation for the full video.*
<!-- /DEMO -->


## Sensor placement study

`python -m locomora.placement` ranks candidate sensor positions on simulated subjects. With the
current rigid-trunk model the sternum, upper-back and neck positions are statistically tied; see
[docs/PLACEMENT_STUDY.md](docs/PLACEMENT_STUDY.md).

## Simulation vs real data

`python -m locomora.compare` compares a real IMU recording with the simulator and lists where they
disagree. It has only been tested on stand-in data so far; see [docs/SIM_VS_REAL.md](docs/SIM_VS_REAL.md).

## Quick start

You need a C++20 compiler, CMake 3.21+ and Ninja. The Qt app additionally needs Qt 6.4 or newer.

```bash
git clone https://github.com/eulercodes/Locomora.git
cd locomora

# Core library, CLI and tests only (no Qt needed)
cmake --preset core-only
cmake --build --preset core-only
ctest --preset core-only

./build/core-only/cli/locomora info
./build/core-only/cli/locomora rng --seed 42 --stream 54 --count 3
```

Simulate a dataset (4 sensors on the trunk and pelvis, 2 walks of 20 s):

```bash
L=./build/core-only/cli/locomora
$L example-config > config.json     # edit speed, impairments, sensors, seed ...
$L run config.json --out my-dataset # CSV per walk and sensor, JSON metadata, manifest.json
```

Everything including the Qt application:

```bash
# Ubuntu / Debian
sudo apt install qt6-base-dev libgl1-mesa-dev ninja-build cmake g++

cmake --preset dev
cmake --build --preset dev
ctest --preset dev
```

Python bindings:

```bash
pip install .            # builds the native core with scikit-build-core
python -c "import locomora; print(locomora.__version__)"
```

```python
import json, locomora
cfg = json.loads(locomora.default_config_json())
cfg["impairment"]["step_length_asymmetry"] = 0.1
walk = locomora.simulate_walk(json.dumps(cfg), walk_index=0)
walk["sensors"]["sternum"]["accel"]      # numpy array (N, 3), m/s^2
walk["diagnostics"]["stride_time_cv"]
```

Platform notes and troubleshooting: [docs/BUILDING.md](docs/BUILDING.md).

## Reproducibility

The random stream is defined inside Locomora instead of relying on `<random>`, whose
distributions differ between standard libraries. You can verify a machine against the reference
PCG32 sequence:

```console
$ locomora rng --seed 42 --stream 54 --count 3
0xa15c02b7
0x7b47f409
0xba1d3330
```

Details and the limits of this guarantee: [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md).

## Repository layout

```
core/      headless engine library (no GUI dependency)
cli/       command-line tool
app/       Qt 6 desktop application
python/    pybind11 bindings
tests/     C++ unit tests (doctest) and Python tests
docs/      architecture, roadmap, validation method, data format, ethics, building
assets/    banner, logo, social preview
packaging/ release packaging files per platform
```

## Documentation

- [Architecture](docs/ARCHITECTURE.md)
- [Roadmap](docs/ROADMAP.md)
- [Validation methodology](docs/VALIDATION.md)
- [Dataset format (draft)](docs/DATA_FORMAT.md)
- [Data ethics and intended use](docs/DATA_ETHICS.md)
- [Building from source](docs/BUILDING.md)
- [Design decisions](docs/DECISIONS.md)

## Authors

- [Ehsan Asgharzadeh](https://github.com/eulercodes)
- [Maryam Sadoughi](https://github.com/maryamsadoughi)

## Contributing

Issues and pull requests are welcome. Please read [CONTRIBUTING.md](CONTRIBUTING.md) and the
[Code of Conduct](CODE_OF_CONDUCT.md) first. Security reports: [SECURITY.md](SECURITY.md).

## Citing

If you use Locomora in research, please cite it using [CITATION.cff](CITATION.cff) (GitHub shows a
"Cite this repository" button).

## License

MIT License, see [LICENSE](LICENSE) and [NOTICE](NOTICE). Third-party components are listed
in [NOTICE](NOTICE). The Qt application links Qt dynamically under the LGPLv3; see
[docs/BUILDING.md](docs/BUILDING.md#qt-licensing).
