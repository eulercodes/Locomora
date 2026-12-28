# Sensor placement study (several seeds)

Synthetic data from Locomora's kinematic model; not a statement about real sensors.

- 8 independent studies, seeds 1..8, each with 40 new subjects
- conditions: healthy, step_time_asym, step_length_asym, leg_length_diff, drop_foot
- ABLATION: trunk sway scale fixed to 0 for every subject
- classifier: shrinkage LDA on 14 gait features, grouped-by-subject cross-validation
- sanity check, labels shuffled: balanced accuracy 0.499 (about 0.5 expected)

| position | mean balanced accuracy | SD across seeds | mean rank | best / worst rank | top 3 in |
|---|---|---|---|---|---|
| lower_back | 0.835 | 0.014 | 3.0 | 1 / 5 | 4 of 8 |
| sternum_low | 0.831 | 0.022 | 3.4 | 1 / 6 | 4 of 8 |
| sternum_mid | 0.834 | 0.012 | 3.4 | 1 / 5 | 4 of 8 |
| sternum_high | 0.829 | 0.018 | 3.4 | 1 / 6 | 5 of 8 |
| neck_back | 0.820 | 0.030 | 3.9 | 1 / 6 | 4 of 8 |
| upper_back | 0.828 | 0.014 | 4.0 | 2 / 6 | 3 of 8 |

Positions whose mean accuracies differ by less than about twice the SD across seeds should
be read as tied.
