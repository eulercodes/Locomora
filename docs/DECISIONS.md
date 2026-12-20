# Design decisions

Short records of decisions that shaped the project, so they are not re-litigated by accident.
Each entry: what was decided, why, and what would make us revisit it.

## D1. Name: Locomora

From *locomotion*. Decided 2026-12-19 by Ehsan Asgharzadeh.

## D2. License: Apache-2.0 (provisional)

Chosen as a default by the assistant while setting up the repository; the authors had not yet
picked a license. Confirm or change it before the first public release.
Permissive, with an explicit patent grant, and compatible with dynamic linking of Qt (LGPLv3).
*Revisit if* a required dependency has a copyleft license that conflicts.

## D3. Kinematic backend first, physics later

Kinematic replay is fast to build, easy to verify, and is the established way to generate virtual
IMU data from motion. It also answers the most important open question early: does a sensor at the
chosen body location carry useful signal at all? The physics backend (0.7) is added behind the same
interface and must reproduce the kinematic reference for normal walking. The kinematic engine is
therefore not throwaway work.
*Revisit if* placement studies show kinematic perturbation cannot represent the impairments we need.

## D4. Skeleton-only body first, fuller body later

The skeleton is compact and enough for sensor-placement kinematics. A fuller body (BMI, mass,
more measurements) and randomized synthesis mode come in 0.6, selectable by check box or flag.

## D5. Headless core, thin front ends

The engine has no GUI dependency, so large dataset generation can run on servers and clusters.
The Qt application, CLI and Python bindings are layers on top.

## D6. Own PRNG instead of `<random>`

Standard distributions are implementation-defined, which breaks cross-platform reproducibility.
PCG32 is small, fast, well studied and easy to implement exactly.
*Revisit if* bit-exact `normal()` across operating systems turns out to be required (it is not
guaranteed today, see ARCHITECTURE.md).

## D7. Static core library

`locomora_core` is a static library: simplest to ship, and avoids symbol-export work on Windows.
*Revisit if* plug-in loading of third-party backends is needed.

## D8. Vendored test framework

doctest is a single header, vendored in `third_party/doctest`, so tests build offline and with no
package manager.

## D9. Minimum Qt 6.4

Ubuntu 24.04 ships Qt 6.4. Supporting it lets people build the GUI from distribution packages.
CI additionally builds against current Qt 6.8 LTS.

## D10. Not a medical device

Locomora produces data and tools for research. It makes no diagnostic claims.
See [DATA_ETHICS.md](DATA_ETHICS.md).
