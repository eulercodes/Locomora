# Simulation vs real recordings

`python -m locomora.compare` measures how far the simulated IMU signals are from a real
recording. **Status: the tooling is tested on stand-in data only. It has not been run on a real
dataset**, so the 0.4 exit criterion (a documented comparison on a public dataset) is still open.

## Run it

```bash
python -m locomora.compare walk.csv --config config.json --sensor sternum \
    --accel-unit g --gyro-unit deg/s --out sim-vs-real/
```

- `walk.csv` needs a time column and six channels. Recognised names include `t`, `t_s`, `time`,
  `timestamp`, `ax`/`Ax`/`acc_x`, `gx`/`Gx`/`gyro_x` (and the Locomora dataset names
  `ax_mps2`, `gx_rads`). Anything else can be mapped with the `columns` argument in Python.
- The time unit (`s`, `ms`, `us`) is detected from the median sample spacing; force it with
  `--time-unit`. Files whose timestamps are not strictly increasing, or have large gaps, are
  rejected rather than guessed at.
- Units are converted to m/s^2 and rad/s. Without a time column pass the sample rate.
- The simulation uses the given config (default config if omitted), one sensor, several walks.
  Real and simulated data are resampled to a common rate and cut into 10 s windows (5 s hop).

## What is compared

Each window gets 15 features that do not depend on how the real sensor was mounted: the
accelerometer is split into a component along the window's mean gravity direction and a
horizontal magnitude, so a rotated sensor gives the same numbers (tested). Features cover
amplitude (RMS, kurtosis, skewness, jerk), rhythm (step frequency, spectral centroid, band ratio),
regularity (step and stride regularity, symmetry, harmonic ratio) and gyroscope magnitude.

For each feature the report gives the two medians, the **shift** (median difference divided by
the feature's own scale), the effect size and the KS distance. A feature is a *gap* only if it
differs both statistically (effect size >= 0.5 or KS >= 0.3; large at 0.8 / 0.5) **and**
practically (shift >= 10 %; large at 25 %). The practical test exists because simulated windows
vary little, so a 1 % shift can give a huge effect size. A log-spectral distance of the vertical
acceleration (0.5-10 Hz) summarises the whole spectrum.

## What the stand-in checks show

Recordings were made from the simulator itself, randomly rotated, written in g, deg/s and
millisecond timestamps:

| stand-in | log-spectral distance | features flagged |
|---|---|---|
| same configuration, other seed | 1.8 dB | 1 of 15 (`harmonic_ratio_vertical`, a noisy ratio) |
| 0.8 m/s instead of 1.3 m/s | 11.3 dB | 12 of 15, including amplitude and step frequency |

This shows the pipeline can recognise a mismatch. It says nothing about whether the simulator
resembles real people; the model is known to overstate vertical motion and has no heel-strike
shocks (see [ANTHROPOMETRY.md](ANTHROPOMETRY.md)), so expect real data to show gaps.

## Limits

- Few windows (a 60 s recording gives 10) make the distribution statistics coarse.
- The simulated subject comes from the config, not from the person who was recorded; match
  height, speed and cadence in the config before reading anything into the gaps.
- Sensor mounting position and soft-tissue motion are not modelled beyond a random jitter.
