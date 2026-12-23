# SPDX-License-Identifier: Apache-2.0
import json

import numpy as np
import pytest

import locomora


def config(**overrides):
    cfg = json.loads(locomora.default_config_json())
    cfg["walk"]["duration_s"] = 8
    for key, value in overrides.items():
        cfg[key] = value
    return json.dumps(cfg)


def test_default_config_is_valid_json_with_sensors():
    cfg = json.loads(locomora.default_config_json())
    assert cfg["backend"] == "kinematic"
    assert [s["name"] for s in cfg["sensors"]] == [
        "sternum",
        "neck_back",
        "upper_back",
        "lower_back",
    ]


def test_simulate_walk_shapes_and_gravity():
    walk = locomora.simulate_walk(config(), 0)
    sternum = walk["sensors"]["sternum"]
    assert sternum["accel"].shape == (800, 3)
    assert sternum["gyro"].shape == (800, 3)
    assert sternum["t"].shape == (800,)
    assert sternum["rate_hz"] == 100.0
    assert sternum["segment"] == "trunk"
    assert abs(sternum["accel"][:, 2].mean() - 9.80665) < 0.3
    assert walk["diagnostics"]["ik_clamped_fraction"] < 0.01
    assert abs(walk["diagnostics"]["mean_speed_mps"] - 1.3) < 0.05


def test_same_config_same_signal_and_walks_differ():
    a = locomora.simulate_walk(config(walks=2), 1)["sensors"]["sternum"]["accel"]
    b = locomora.simulate_walk(config(walks=2), 1)["sensors"]["sternum"]["accel"]
    c = locomora.simulate_walk(config(walks=2), 0)["sensors"]["sternum"]["accel"]
    assert np.array_equal(a, b)
    assert not np.array_equal(a, c)


def test_invalid_config_raises_value_error():
    with pytest.raises(ValueError, match="unknown key"):
        locomora.simulate_walk('{"nonsense": 1}')
    with pytest.raises(ValueError, match="invalid JSON"):
        locomora.simulate_walk("{")
    with pytest.raises(ValueError, match="speed_mps"):
        bad = json.loads(config())
        bad["walk"]["speed_mps"] = 9.0
        locomora.simulate_walk(json.dumps(bad))


def test_walk_index_out_of_range():
    with pytest.raises(IndexError):
        locomora.simulate_walk(config(walks=2), 5)


def test_run_writes_dataset(tmp_path):
    out = tmp_path / "ds"
    locomora.run(config(walks=2), str(out))
    assert (out / "manifest.json").exists()
    assert (out / "walk_0001_sternum.csv").exists()
    with pytest.raises(RuntimeError):
        locomora.run(config(walks=2), str(out))
    locomora.run(config(walks=2), str(out), overwrite=True)
