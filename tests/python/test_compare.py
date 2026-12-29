# SPDX-License-Identifier: MIT
import json

import numpy as np
import pytest

from locomora import compare, default_config_json, simulate_walk


def _config(seed=3, speed=None, duration=40):
    c = json.loads(default_config_json())
    c["seed"] = seed
    c["walk"]["duration_s"] = duration
    if speed is not None:
        c["walk"]["speed_mps"] = speed
        c["walk"]["cadence_spm"] = 96
    return json.dumps(c)


def _rotation(seed):
    q, _ = np.linalg.qr(np.random.default_rng(seed).normal(size=(3, 3)))
    return q * np.sign(np.linalg.det(q))


def _write(path, cfg, rot=None, unit_time=1e3, t0=5000, accel_g=True):
    w = simulate_walk(cfg, 0)["sensors"]["sternum"]
    acc, gyr = np.asarray(w["accel"]), np.asarray(w["gyro"])
    if rot is not None:
        acc, gyr = acc @ rot.T, gyr @ rot.T
    if accel_g:
        acc, gyr = acc / 9.80665, np.degrees(gyr)
    t = np.arange(len(acc)) * (unit_time / 100.0) + t0
    with open(path, "w") as f:
        f.write("timestamp,Ax,Ay,Az,Gx,Gy,Gz\n")
        for i in range(len(acc)):
            f.write(f"{t[i]:.6f},{','.join(f'{v:.6f}' for v in (*acc[i], *gyr[i]))}\n")


@pytest.mark.parametrize("unit_time,unit", [(1.0, "s"), (1e3, "ms"), (1e6, "us")])
def test_time_unit_detection(tmp_path, unit_time, unit):
    p = tmp_path / "w.csv"
    _write(p, _config(), unit_time=unit_time, t0=0)
    rec = compare.load_imu_csv(p, accel_unit="g", gyro_unit="deg/s")
    assert rec["rate_hz"] == pytest.approx(100.0, rel=1e-6)
    explicit = compare.load_imu_csv(p, accel_unit="g", gyro_unit="deg/s", time_unit=unit)
    assert explicit["rate_hz"] == pytest.approx(100.0, rel=1e-6)


def test_loader_converts_units(tmp_path):
    p = tmp_path / "w.csv"
    _write(p, _config())
    rec = compare.load_imu_csv(p, accel_unit="g", gyro_unit="deg/s")
    # at rest-ish walking the mean specific force magnitude is about g
    assert np.mean(np.linalg.norm(rec["accel"], axis=1)) == pytest.approx(9.8, abs=0.8)


def test_reads_locomora_dataset_csv(tmp_path):
    from locomora import run

    out = tmp_path / "ds"
    run(_config(duration=12), str(out))
    csv = next(out.glob("walk_0000_sternum.csv"))
    rec = compare.load_imu_csv(csv)
    assert rec["rate_hz"] > 10
    assert rec["accel"].shape[1] == 3


def test_features_are_orientation_invariant():
    w = simulate_walk(_config(), 0)["sensors"]["sternum"]
    acc, gyr = np.asarray(w["accel"]), np.asarray(w["gyro"])
    rec = dict(t=np.arange(len(acc)) / 100.0, accel=acc[::10], gyro=gyr[::10], rate_hz=100.0)
    rec["t"] = rec["t"][: len(rec["accel"])]
    rot = _rotation(1)
    rec2 = dict(rec, accel=rec["accel"] @ rot.T, gyro=rec["gyro"] @ rot.T)
    a = compare.record_features(rec)[0]
    b = compare.record_features(rec2)[0]
    for ra, rb in zip(a, b):
        for k in compare.FEATURES:
            assert ra[k] == pytest.approx(rb[k], rel=1e-2, abs=1e-3), k


def test_ks_and_effect_size():
    a = np.linspace(0, 1, 50)
    assert compare.ks_distance(a, a) == 0.0
    assert compare.ks_distance(a, a + 10) == 1.0
    assert compare.effect_size(a, a) == 0.0
    assert compare.effect_size(a + 1, a) > 0


def test_same_config_is_mostly_close(tmp_path):
    cfg = _config()
    p = tmp_path / "real.csv"
    _write(p, _config(seed=9), rot=_rotation(2))
    res = compare.compare([p], cfg, "sternum", walks=4, accel_unit="g", gyro_unit="deg/s")
    bad = [f["feature"] for f in res["features"] if f["verdict"] == "large gap"]
    assert len(bad) <= 1, bad
    assert res["spectrum"]["log_spectral_distance_db"] < 6


def test_slow_walk_is_flagged(tmp_path):
    p = tmp_path / "slow.csv"
    _write(p, _config(seed=9, speed=0.8), rot=_rotation(2))
    res = compare.compare([p], _config(), "sternum", walks=4, accel_unit="g", gyro_unit="deg/s")
    verdicts = {f["feature"]: f["verdict"] for f in res["features"]}
    assert verdicts["vertical_rms"] == "large gap"
    assert verdicts["step_frequency_hz"] != "close"
    assert sum(v != "close" for v in verdicts.values()) >= 8
    text = compare.format_report(res)
    assert "vertical_rms" in text and "large gap" in text


def test_bad_timestamps_rejected(tmp_path):
    p = tmp_path / "bad.csv"
    p.write_text("t,ax,ay,az,gx,gy,gz\n0,0,0,9.8,0,0,0\n0,0,0,9.8,0,0,0\n1,0,0,9.8,0,0,0\n")
    with pytest.raises(ValueError):
        compare.load_imu_csv(p)
