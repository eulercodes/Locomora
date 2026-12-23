# SPDX-License-Identifier: Apache-2.0
"""Locomora: synthetic gait and wearable-sensor simulation.

Simulate walks from a JSON configuration and get virtual IMU signals back as numpy arrays::

    import json, locomora
    cfg = json.loads(locomora.default_config_json())
    cfg["walk"]["speed_mps"] = 1.0
    walk = locomora.simulate_walk(json.dumps(cfg), walk_index=0)
    walk["sensors"]["sternum"]["accel"]   # (N, 3) array, m/s^2

The same configuration also works with ``locomora run`` on the command line.
"""

from ._locomora import (
    Rng,
    __version__,
    default_config_json,
    list_backends,
    run,
    simulate_walk,
)

__all__ = [
    "Rng",
    "__version__",
    "default_config_json",
    "list_backends",
    "run",
    "simulate_walk",
]
