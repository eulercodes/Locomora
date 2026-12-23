// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <array>
#include <cstddef>
#include <vector>

#include "locomora/math.hpp"
#include "locomora/skeleton.hpp"

namespace locomora {

/// Pose of one segment's local frame in the world frame.
///
/// World frame: x = walking direction, y = left, z = up (right-handed); gravity is -z.
/// Segment frame: same axes as the world frame when the body stands upright facing +x;
/// the origin is the segment's proximal joint (see docs/ARCHITECTURE.md).
struct SegmentPose {
  Vec3 position;
  Quat orientation;  ///< rotates segment-frame vectors into the world frame
};

using Frame = std::array<SegmentPose, kNumSegments>;

/// Motion of the whole skeleton, uniformly sampled.
struct Trajectory {
  double rate_hz = 0.0;  ///< sampling rate of `frames`
  std::vector<Frame> frames;

  [[nodiscard]] std::size_t size() const noexcept { return frames.size(); }
  [[nodiscard]] double duration() const noexcept {
    return frames.empty() ? 0.0 : static_cast<double>(frames.size() - 1) / rate_hz;
  }
  [[nodiscard]] const SegmentPose& pose(std::size_t i, Segment s) const noexcept {
    return frames[i][static_cast<std::size_t>(s)];
  }
};

}  // namespace locomora
