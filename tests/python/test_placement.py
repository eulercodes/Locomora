# SPDX-License-Identifier: MIT
import json

import numpy as np
import pytest

from locomora import placement


def small(**kw):
    args = dict(subjects=6, seed=3, duration_s=24, folds=3, repeats=1,
                positions=["sternum_mid", "lower_back"])
    args.update(kw)
    return placement.run_study(**args)


def test_study_is_reproducible_from_the_seed():
    a, b = small(), small()
    assert json.dumps(a, sort_keys=True) == json.dumps(b, sort_keys=True)
    c = small(seed=4)
    assert json.dumps(a, sort_keys=True) != json.dumps(c, sort_keys=True)


def test_study_output_shape_and_sanity():
    res = small()
    assert [r["position"] for r in res["ranking"]] and len(res["ranking"]) == 2
    assert res["settings"]["windows"] == 6 * 5 * 3
    for r in res["ranking"]:
        assert 0.0 <= r["balanced_accuracy"] <= 1.0
        assert set(r["task_balanced_accuracy"]) == {
            "step_time_asym", "step_length_asym", "leg_length_diff", "drop_foot"}
    # clear, strong asymmetry is detectable even in this tiny run
    top = res["ranking"][0]["task_balanced_accuracy"]
    assert top["step_time_asym"] > 0.8


def test_aggregate_and_reports():
    agg = placement.aggregate([small(seed=1), small(seed=2)])
    assert agg["seeds"] == [1, 2]
    assert sorted(r["mean_rank"] for r in agg["ranking"])[0] >= 1.0
    assert "mean rank" in placement.format_multi_report(agg)
    assert "balanced accuracy" in placement.format_report(small())


def test_first_condition_must_be_healthy():
    with pytest.raises(ValueError):
        placement.run_study(subjects=6, folds=3, conditions=["drop_foot", "healthy"])
    with pytest.raises(ValueError):
        placement.run_study(subjects=2, folds=5)


def test_features_of_a_synthetic_gait_signal():
    fs = 100.0
    t = np.arange(0, 10, 1 / fs)
    step_hz = 1.8
    acc = np.stack([0.5 * np.sin(2 * np.pi * step_hz / 2 * t), 0.2 * np.sin(2 * np.pi * step_hz * t),
                    9.8 + 3 * np.sin(2 * np.pi * step_hz * t)], axis=1)
    gyr = np.zeros_like(acc)
    f = placement.window_features(acc, gyr, fs)
    assert f.shape == (placement.FEATURE_COUNT,)
    assert abs(f[7] - step_hz) < 0.15  # step frequency estimate
    assert f[8] > 0.8  # step regularity of a periodic signal


def test_auc_and_lda_helpers():
    score = np.array([0.1, 0.2, 0.8, 0.9])
    assert placement._auc(score, np.array([False, False, True, True])) == 1.0
    assert placement._auc(score[::-1], np.array([False, False, True, True])) == 0.0
    rng = np.random.default_rng(0)
    x = np.vstack([rng.normal(0, 1, (100, 3)), rng.normal(3, 1, (100, 3))])
    y = np.array([0] * 100 + [1] * 100)
    model = placement._fit_lda(x, y)
    pred = model[0][np.argmax(placement._scores(model, x), axis=1)]
    assert (pred == y).mean() > 0.95
