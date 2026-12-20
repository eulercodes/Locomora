# SPDX-License-Identifier: Apache-2.0
"""Locomora: synthetic gait and wearable-sensor simulation.

This package exposes the native C++ core. In milestone 0.1 that is the
deterministic random number generator and the backend registry; trajectories,
virtual IMUs and dataset export arrive with later milestones.
"""

from ._locomora import Rng, __version__, list_backends

__all__ = ["Rng", "__version__", "list_backends"]
