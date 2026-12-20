# Changelog

All notable changes to this project are documented here.
The format follows [Keep a Changelog](https://keepachangelog.com/en/1.1.0/), and the project
follows [Semantic Versioning](https://semver.org/) (pre-1.0: minor versions may break APIs).

## [Unreleased]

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

[Unreleased]: https://github.com/eulercodes/Locomora/compare/v0.1.0...HEAD
[0.1.0]: https://github.com/eulercodes/Locomora/releases/tag/v0.1.0
