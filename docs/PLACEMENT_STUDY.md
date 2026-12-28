# Sensor placement study (milestone 0.3)

`python -m locomora.placement` sweeps candidate IMU positions over simulated subjects and
impairments and ranks the positions by how well a simple baseline classifier separates healthy
from impaired walking on subjects it has not seen. The whole study is derived from one seed.

```bash
python -m locomora.placement --subjects 40 --seeds 8 --out placement-report
python -m locomora.placement --subjects 40 --seeds 8 --fixed-sway 0 --out placement-report-no-sway
```

(about two minutes each on a laptop-class CPU; `--seeds 1` gives the single-study table with
standard errors.)

## Method

- **Subjects:** height, walking speed, stride-time variability and trunk-sway scale are drawn per
  subject (see `draw_subjects`). Each subject walks 40 s in every condition.
- **Conditions:** healthy; step-time asymmetry 0.05; step-length asymmetry 0.10; leg-length
  difference 2 cm; drop foot (left swing clearance 0). One severity per condition.
- **Positions** (all simulated together on the same walk, with the default IMU noise and
  per-walk mount jitter): `sternum_low`, `sternum_mid`, `sternum_high`, `upper_back`,
  `neck_back` (trunk segment, placed as fractions of trunk length) and `lower_back` (pelvis).
- **Features** per 10 s window (hop 5 s), 14 in total: RMS of each accelerometer axis and of the
  magnitude, RMS of each gyroscope axis, step frequency, step and stride regularity and their
  difference (autocorrelation), and the harmonic ratio of each accelerometer axis.
- **Classifier:** shrinkage linear discriminant analysis (numpy only), healthy vs each
  impairment, 5-fold cross-validation grouped by subject (four repeats), score = mean balanced
  accuracy over the four tasks. Also reported: a 5-class score and AUC.
- **Integrity check:** with labels shuffled the score must be about 0.5; it is (0.49 to 0.51).
- **Seeds:** the study is repeated with 8 seeds (new subjects each time) and the rankings are
  aggregated. One seed alone is not a stable ranking (see below).

## Results (8 seeds, 40 subjects each)

| position | mean balanced accuracy | SD across seeds | mean rank | best / worst rank | top 3 in |
|---|---|---|---|---|---|
| lower_back | 0.840 | 0.019 | 2.0 | 1 / 6 | 7 of 8 |
| upper_back | 0.830 | 0.011 | 3.1 | 2 / 5 | 4 of 8 |
| sternum_high | 0.832 | 0.012 | 3.6 | 1 / 6 | 4 of 8 |
| sternum_low | 0.826 | 0.015 | 3.9 | 1 / 6 | 3 of 8 |
| neck_back | 0.821 | 0.013 | 4.1 | 2 / 6 | 3 of 8 |
| sternum_mid | 0.824 | 0.019 | 4.2 | 1 / 6 | 3 of 8 |

Ablation with the subjects' trunk sway scale fixed to 0 (no trunk rotation): mean accuracies
0.820 to 0.835, mean ranks 3.0 to 4.0, every position in the top three on 3 to 5 of 8 seeds
(`docs/placement/report-8-seeds-no-sway.md`).

## How to read this

- **The positions are statistically tied.** Mean accuracies span 0.82 to 0.84 while the spread
  across seeds is 0.01 to 0.02, and individual positions reach rank 1 and rank 6 in different
  seeds. For sternum, upper back and neck there is **no ranking to report**: in this model they
  are interchangeable.
- **The lower back is ahead by a small, fragile margin** (top three on 7 of 8 seeds, accuracy 0.84).
  The margin shrinks when trunk sway is held fixed, so it comes at least in part from trunk sway
  adding subject-specific variance to the trunk sensors that the pelvis sensor does not see. That
  is a statement about the model, not about people.
- **Why the positions are so alike:** the 0.2 model treats the whole trunk as one rigid segment
  with a stylised rotation. Sensors on it differ only by lever arms and mounting jitter. A real
  trunk bends, and real sensors move on skin and clothing, so real placements can differ much more.
- **Step-time asymmetry is always found (1.00); drop foot never is (0.36 to 0.59, about chance level)**
  from the trunk and pelvis, because in the model foot clearance does not move the pelvis or
  trunk at all. Whether it does in reality is exactly what 0.4 (real data) must show.
- Step-length asymmetry (about 0.89) and leg-length difference (0.90 to 0.96) sit in between.

## Limits

- One simulated gait model, one severity per condition, one simple classifier. A stronger
  classifier or different severities could change the numbers.
- The cross-validation standard errors in single-seed reports share subjects and are too small;
  use the spread across seeds.
- No real data is involved. Do not use this ranking to place a sensor on a person.

## Exit criterion of milestone 0.3 (placement report)

Met in the sense the roadmap states it: the script produces a ranked report for sternum, upper
back and neck positions and reproduces it from a seed (tested). The honest outcome of that report
is that the model does not separate them. The Qt viewer part of 0.3 is not built yet.
