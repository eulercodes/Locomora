// SPDX-License-Identifier: MIT
#pragma once

#include <cstddef>
#include <utility>

#include "locomora/config.hpp"
#include "locomora/simulation.hpp"
#include "locomora/skeleton.hpp"

namespace locomora::gui {

/// One generated walk, ready to replay. Immutable after construction; shared between widgets.
struct Playback {
  SimulationConfig config;
  WalkReplay replay;
  BodyDimensions body;
  int walk_index = 0;

  [[nodiscard]] const Trajectory& trajectory() const noexcept { return replay.trajectory; }
  [[nodiscard]] double duration() const noexcept { return replay.trajectory.duration(); }

  /// Index of the trajectory frame at time `t_s`, clamped to the valid range.
  [[nodiscard]] std::size_t frame_at(double t_s) const noexcept {
    const std::size_t n = replay.trajectory.size();
    if (n == 0 || t_s <= 0.0) {
      return 0;
    }
    const auto i = static_cast<std::size_t>(t_s * replay.trajectory.rate_hz + 0.5);
    return i < n ? i : n - 1;
  }
};

/// Runs the simulation. Throws ConfigError or std::invalid_argument for a bad configuration.
inline Playback make_playback(const SimulationConfig& cfg, int walk_index = 0) {
  Playback pb;
  pb.config = cfg;
  pb.walk_index = walk_index;
  pb.replay = simulate_walk_with_motion(cfg, walk_index);
  // Bone endpoints come from the trajectory; the body is only used for head, foot and sole
  // dimensions, which a leg-length difference does not change.
  pb.body = make_body(cfg.request.height_m);
  return pb;
}

}  // namespace locomora::gui
