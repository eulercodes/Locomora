// SPDX-License-Identifier: MIT
#pragma once
/// @file simulation.hpp
/// Runs one walk of a configuration: motion backend -> sensor placement jitter -> virtual IMUs.
/// Walk `i` only depends on (config, i): the base seed is split by `i`, so any subset of walks
/// can be regenerated independently and in any order.

#include <vector>

#include "locomora/config.hpp"

namespace locomora {

struct SensorRecording {
  SensorMount mount;  ///< the placement actually used (after per-walk jitter)
  ImuSamples imu;
};

struct WalkRecording {
  int index = 0;
  WalkDiagnostics diagnostics;
  std::vector<SensorRecording> sensors;
};

/// A walk together with the body motion it was measured on (the viewer replays the motion).
struct WalkReplay {
  WalkRecording recording;
  Trajectory trajectory;
};

/// Same as simulate_walk() but also returns the trajectory. The recording is identical.
[[nodiscard]] WalkReplay simulate_walk_with_motion(const SimulationConfig& cfg, int walk_index);

/// Throws ConfigError for an unknown backend and std::invalid_argument for invalid walk
/// parameters (reported by the backend).
[[nodiscard]] WalkRecording simulate_walk(const SimulationConfig& cfg, int walk_index);

}  // namespace locomora
