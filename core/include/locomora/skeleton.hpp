// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <array>
#include <cstddef>
#include <string_view>

#include "locomora/math.hpp"

namespace locomora {

/// Rigid segments of the skeleton model (milestone 0.2: lower body, trunk and head;
/// arms are not modeled yet).
enum class Segment : std::size_t {
  Pelvis = 0,
  Trunk,
  Head,
  ThighLeft,
  ShankLeft,
  FootLeft,
  ThighRight,
  ShankRight,
  FootRight,
};

inline constexpr std::size_t kNumSegments = 9;

/// Stable machine-readable name ("pelvis", "trunk", "thigh_left", ...).
std::string_view segment_name(Segment s) noexcept;

/// Parses a name produced by segment_name(). Returns false if unknown.
bool segment_from_name(std::string_view name, Segment& out) noexcept;

enum class Side { Left, Right };

/// Anthropometric proportions as fractions of body height H.
///
/// These are approximate values in the style of the classic Drillis & Contini /
/// Winter tables. They were NOT verified against the primary sources while this
/// code was written (see docs/ANTHROPOMETRY.md). They are collected in this one
/// struct so they are easy to review and replace.
struct Proportions {
  double hip_height = 0.530;         ///< hip joint centre above ground
  double knee_height = 0.285;        ///< knee joint centre above ground
  double ankle_height = 0.039;       ///< ankle joint centre above ground
  double trunk_length = 0.288;       ///< hip centre to shoulder line, along the trunk
  double head_length = 0.130;        ///< neck joint to top of head
  double foot_length = 0.152;        ///< heel to toe
  double ankle_from_heel = 0.25;     ///< ankle position along the foot, fraction of foot length
  double hip_joint_spacing = 0.100;  ///< distance between the two hip joint centres
};

/// Body dimensions of one simulated person, in metres.
struct BodyDimensions {
  double height = 1.75;
  double thigh_left = 0.0;
  double thigh_right = 0.0;
  double shank_left = 0.0;
  double shank_right = 0.0;
  double ankle_height = 0.0;  ///< ankle joint above the sole
  double foot_length = 0.0;
  double heel_behind_ankle = 0.0;  ///< x distance ankle -> heel (positive = heel is behind)
  double toe_ahead_of_ankle = 0.0;
  double trunk_length = 0.0;
  double head_length = 0.0;
  double hip_half_spacing = 0.0;  ///< each hip joint is this far from the mid-hip point (y)

  [[nodiscard]] double leg_length(Side side) const noexcept {
    return side == Side::Left ? thigh_left + shank_left + ankle_height
                              : thigh_right + shank_right + ankle_height;
  }
};

/// Builds dimensions from body height. `left_leg_scale` multiplies the thigh and shank of the
/// left leg (used for a leg-length difference); 1.0 means symmetric legs.
BodyDimensions make_body(double height_m, double left_leg_scale = 1.0,
                         const Proportions& p = Proportions{});

}  // namespace locomora
