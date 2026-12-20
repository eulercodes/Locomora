# Dataset format (draft)

> **Status: draft.** Nothing writes this format yet; it is specified now so the engine is built
> toward it. It will be frozen at 1.0. Until then, files carry a `format_version` and may change.

## Goals

- Open, widely readable formats (HDF5 or Parquet for signals, JSON for metadata).
- Every file contains enough to **regenerate** it: configuration, seed, Locomora version, backend.
- Subject identity is explicit, so downstream code can split by subject.

## Layout

```
dataset/
  manifest.json        dataset-level metadata (see below)
  config.json          the exact configuration that produced the dataset
  walks/               one record per simulated walk (HDF5 groups or Parquet rows)
```

### `manifest.json`

| Field | Meaning |
|---|---|
| `format_version` | version of this specification, for example `"0.1"` |
| `locomora_version` | engine version that produced the data |
| `backend` | motion backend id and its version |
| `seed` | master seed |
| `created_utc` | ISO 8601 timestamp (metadata only, never used in generation) |
| `n_subjects`, `n_walks` | counts |
| `sampling_rate_hz` | IMU sampling rate |
| `sensors` | list of virtual sensors: id, parent segment, position, orientation, noise model |
| `labels` | schema of label fields and their allowed values |
| `synthetic` | always `true` for data produced by Locomora |

### Per-walk record

| Field | Type | Meaning |
|---|---|---|
| `walk_id` | integer | index; the walk's random stream is `Rng::split(walk_id)` |
| `subject_id` | integer | simulated body identity; **use for splitting** |
| `accel` | float32 [T, 3] per sensor | accelerometer, m/s^2, in the sensor frame |
| `gyro` | float32 [T, 3] per sensor | gyroscope, rad/s, in the sensor frame |
| `t0` | float64 | start time in seconds |
| `body` | object | body parameters (height, mass, segment lengths, ...) |
| `impairment` | object | impairment type and severity, the ground-truth labels |
| `nuisance` | object | speed, shoe offset, load, and other logged variables |

## Conventions

- SI units. Sensor frame axes follow the right-hand rule; the convention is stated per sensor in
  the manifest.
- Gravity is included in accelerometer values, as a real MEMS accelerometer reports it.
- Missing data is marked explicitly, never filled with zeros.
