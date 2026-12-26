// SPDX-License-Identifier: Apache-2.0
#include "locomora/skeleton.hpp"

#include <array>
#include <cstddef>
#include <string_view>

namespace locomora {
namespace {

constexpr std::array<std::string_view, kNumSegments> kNames = {
    "pelvis",    "trunk",       "head",        "thigh_left", "shank_left",
    "foot_left", "thigh_right", "shank_right", "foot_right"};

}  // namespace

std::string_view segment_name(Segment s) noexcept { return kNames[static_cast<std::size_t>(s)]; }

bool segment_from_name(std::string_view name, Segment& out) noexcept {
  for (std::size_t i = 0; i < kNames.size(); ++i) {
    if (kNames[i] == name) {
      out = static_cast<Segment>(i);
      return true;
    }
  }
  return false;
}

BodyDimensions make_body(double height_m, double left_leg_scale, const Proportions& p) {
  BodyDimensions b;
  b.height = height_m;
  const double thigh = (p.hip_height - p.knee_height) * height_m;
  const double shank = (p.knee_height - p.ankle_height) * height_m;
  b.thigh_left = thigh * left_leg_scale;
  b.thigh_right = thigh;
  b.shank_left = shank * left_leg_scale;
  b.shank_right = shank;
  b.ankle_height = p.ankle_height * height_m;
  b.foot_length = p.foot_length * height_m;
  b.heel_behind_ankle = p.ankle_from_heel * b.foot_length;
  b.toe_ahead_of_ankle = (1.0 - p.ankle_from_heel) * b.foot_length;
  b.trunk_length = p.trunk_length * height_m;
  b.head_length = p.head_length * height_m;
  b.hip_half_spacing = 0.5 * p.hip_joint_spacing * height_m;
  return b;
}

}  // namespace locomora
