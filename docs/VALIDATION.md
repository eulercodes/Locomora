# Validation methodology

Simulated data is only useful if we know how far it is from real data. This page defines how
Locomora and projects built on it should measure that, and how models trained on synthetic data
should be evaluated. The analytical checks in 1.1 exist since 0.2; the rest arrives with milestones 0.3 and 0.4.

## 1. Validate the simulator

### 1.1 Analytical checks (unit tests)

The virtual IMU must reproduce cases with known answers: a sensor at rest (gravity only), pure
rotation about a fixed axis (centripetal and tangential acceleration), constant-velocity
translation, and a rigid segment swinging as a pendulum.

### 1.2 Sim-vs-real distribution comparison

For each real dataset compared (always record its name, license and version):

- Stride-time mean, standard deviation and coefficient of variation.
- Signal amplitude and per-axis moments after the same preprocessing on both sides.
- Power spectra around the stride frequency and its harmonics.
- Step regularity and symmetry (autocorrelation based).
- A learned check: train a classifier to tell simulated from real windows. Accuracy near 50 % means
  the two are hard to tell apart; high accuracy shows the gap and (through feature importance)
  where it is.

Report numbers and plots, including the failures.

### 1.3 Sensitivity to nuisance variables

Vary shoes, surface, speed, carried load and sensor mounting in the simulation and in real data
where available. Quantify how much each changes the signal compared with the effect of the
impairment of interest. If nuisance effects are larger, the claim is not supported.

## 2. Validate models trained on synthetic data

These rules apply to any downstream machine-learning work.

1. **Split by subject, never by time window.** Windows from one person must not appear on both
   sides of a split. Window-level splits leak identity and inflate results.
2. **Beat a simple baseline.** Compare against hand-crafted gait features (cadence, step
   regularity, symmetry, amplitude) with a classical classifier. A deep model that does not clearly
   beat it has not earned its complexity.
3. **Test out of distribution.** Unseen people, speeds, shoes and surfaces, and at least one
   external dataset collected by someone else.
4. **Pre-register.** Write hypotheses, metrics and success thresholds down before looking at
   results. Commit the document.
5. **Report uncertainty.** Confidence intervals over subjects (bootstrap by subject), not over
   windows.
6. **Synthetic-only is not enough.** Always evaluate on real recordings, and report how
   performance changes with the amount of real data used for fine-tuning.
7. **Log confounders.** Record shoes, load, surface, slope, time of day and fatigue for real
   recordings. Without them, "anomaly" mostly means "different shoes".

## 3. What simulated asymmetry is not

Induced asymmetries in healthy volunteers (shoe lifts, braces) and simulated impairments are
useful stand-ins, but they are **not** the same as the gait of people with a neurological or
musculoskeletal condition. Conclusions about real patients require data from real patients,
collected with ethics approval. See [DATA_ETHICS.md](DATA_ETHICS.md).
