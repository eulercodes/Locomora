# Sensor placement study (several seeds)

Synthetic data from Locomora's kinematic model; not a statement about real sensors.

- 8 independent studies, seeds 1..8, each with 40 new subjects
- conditions: healthy, step_time_asym, step_length_asym, leg_length_diff, drop_foot
- classifier: shrinkage LDA on 14 gait features, grouped-by-subject cross-validation
- sanity check, labels shuffled: balanced accuracy 0.499 (about 0.5 expected)

| position | mean balanced accuracy | SD across seeds | mean rank | best / worst rank | top 3 in |
|---|---|---|---|---|---|
| lower_back | 0.840 | 0.019 | 2.0 | 1 / 6 | 7 of 8 |
| upper_back | 0.830 | 0.011 | 3.1 | 2 / 5 | 4 of 8 |
| sternum_high | 0.832 | 0.012 | 3.6 | 1 / 6 | 4 of 8 |
| sternum_low | 0.826 | 0.015 | 3.9 | 1 / 6 | 3 of 8 |
| neck_back | 0.821 | 0.013 | 4.1 | 2 / 6 | 3 of 8 |
| sternum_mid | 0.824 | 0.019 | 4.2 | 1 / 6 | 3 of 8 |

Positions whose mean accuracies differ by less than about twice the SD across seeds should
be read as tied.
