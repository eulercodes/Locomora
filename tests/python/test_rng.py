# SPDX-License-Identifier: Apache-2.0
"""The Python Rng must match the C++ core bit for bit."""

import locomora


def test_matches_pcg32_reference_sequence():
    rng = locomora.Rng(42, 54)
    expected = [0xA15C02B7, 0x7B47F409, 0xBA1D3330, 0x83D2F293, 0xBFA4784B, 0xCBED606E]
    assert [rng.next_u32() for _ in expected] == expected


def test_same_seed_same_stream():
    a, b = locomora.Rng(123), locomora.Rng(123)
    assert [a.next_u32() for _ in range(32)] == [b.next_u32() for _ in range(32)]


def test_split_is_independent_of_consumption():
    parent = locomora.Rng(99, 5)
    before = parent.split(17)
    for _ in range(1000):
        parent.next_u32()
    after = parent.split(17)
    assert [before.next_u32() for _ in range(16)] == [after.next_u32() for _ in range(16)]


def test_uniform_range_and_properties():
    rng = locomora.Rng(1)
    assert rng.seed == 1 and rng.stream == 0
    assert all(0.0 <= rng.uniform() < 1.0 for _ in range(1000))
    assert all(-2.0 <= rng.uniform(-2.0, 3.0) < 3.0 for _ in range(1000))


def test_version_and_backends():
    assert isinstance(locomora.__version__, str) and locomora.__version__.count(".") == 2
    assert locomora.list_backends() == ["kinematic"]
