# Architecture

Locomora is organized so that the scientific engine can run anywhere (laptop, server, cluster)
without a GUI, and every front end is a thin layer over it.

```
                 +-----------------+   +-----------------+   +------------------+
                 |  locomora (CLI) |   |  Qt application |   | Python bindings  |
                 +--------+--------+   +--------+--------+   +---------+--------+
                          |                     |                      |
                          +---------------------+----------------------+
                                                |
                                      +---------v----------+
                                      |   locomora_core    |  C++20, no GUI deps
                                      +---------+----------+
                                                |
                  +-----------------------------+-----------------------------+
                  |                             |                             |
          +-------v-------+            +--------v--------+           +--------v--------+
          | Rng (PCG32)   |            | MotionBackend   |           | virtual IMU,    |
          | split streams |            | + registry      |           | config, dataset |
          +---------------+            +--------+--------+           +-----------------+
                                                |
                                  +-------------+-------------+
                                  |                           |
                          kinematic backend            physics backend
                          (0.2)                        (planned, 0.7)
```

## Data flow

1. A **configuration** (body parameters, impairments, sensor mounts, seed) is loaded.
2. A **motion backend** produces a trajectory: segment poses over time for one walk.
3. A **sensor model** turns the trajectory into virtual IMU signals at the configured mount
   points, adding noise, bias and mounting variation (and later pendant or garment dynamics).
4. A **dataset writer** stores signals, labels and full metadata in an open format.

Labels come from the configuration itself (which impairment, which severity), so they are exact.

## Principles

- **Headless first.** `locomora_core` never includes Qt. The GUI can be removed from a build
  without touching the engine (`-DLOCOMORA_BUILD_APP=OFF`).
- **Reproducibility.** A dataset is a pure function of `(configuration, seed, Locomora version)`.
  See below.
- **Swappable motion backends.** Kinematic replay ships first. A physics backend is added later
  behind the same `MotionBackend` interface. The kinematic engine remains the reference the
  physics engine must reproduce for normal walking.
- **Honest limits.** Every backend states what it can and cannot represent. A kinematic backend
  perturbs recorded or parametric motion; it does not derive new movement from physics.

## Reproducibility in detail

- `Rng` is PCG32 implemented in `core/src/rng.cpp`. `next_u32()`, `below()` and `uniform()` are
  bit-identical on every platform. The implementation is checked against the reference PCG32
  sequence in the unit tests and in a CLI test.
- `normal()` uses `std::log` and `std::cos`. Different C libraries can differ in the last bits,
  so *bit-exact* equality of normally distributed values across operating systems is **not**
  guaranteed. Statistical equivalence is. This will be revisited if cross-platform byte-identical
  datasets turn out to be required.
- `Rng::split(id)` derives an independent stream from `(seed, stream, id)` only. Parallel
  generation can therefore assign walk number `i` to stream `i` and produce identical data
  regardless of thread scheduling.
- Rules for contributors that protect this: no `<random>` distributions, no `rand()`, no
  dependence on wall-clock time or unordered-container iteration order in generation code.

## Build targets

| Target | Output | Depends on |
|---|---|---|
| `locomora_core` | static library | C++20 standard library |
| `locomora` | CLI executable | core |
| `locomora-gui` | Qt application (`Locomora.app` on macOS) | core, Qt 6 Widgets |
| `_locomora` | Python extension module | core, pybind11 |
| `locomora_tests` | unit tests | core, doctest (vendored) |

## Modules (0.2)

| Header | Role |
|---|---|
| `math.hpp`, `spline.hpp` | vectors, quaternions, periodic splines |
| `skeleton.hpp`, `trajectory.hpp` | body dimensions and segment poses over time |
| `walk.hpp`, `backend.hpp`, `kinematic.hpp` | walk parameters, backend interface, kinematic backend |
| `imu.hpp` | virtual IMU and error model |
| `config.hpp` | strict JSON configuration |
| `simulation.hpp`, `dataset.hpp` | one walk end to end; CSV and JSON output |

Walk `i` of a configuration uses `Rng(seed).split(i)`, split further for the motion, the sensor
placement jitter and each sensor. Any walk can therefore be regenerated alone.

## Planned extension points

- Sensor models: pendant and garment dynamics (later).
- Dataset writers (0.5): HDF5 or Parquet plus JSON metadata. See [DATA_FORMAT.md](DATA_FORMAT.md).
- Body models (0.6): skeleton-only and fuller-body modes. See [ROADMAP.md](ROADMAP.md).
