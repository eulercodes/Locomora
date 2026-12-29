// SPDX-License-Identifier: MIT
#pragma once

/// @file scene.hpp
/// Geometry for drawing the skeleton: bones from a trajectory frame, sensor positions and a
/// simple orbit camera. No GUI code here, so it is unit tested without Qt.

#include <vector>

#include "locomora/imu.hpp"
#include "locomora/skeleton.hpp"
#include "locomora/trajectory.hpp"

namespace locomora {

/// A straight piece of the stick figure, in world coordinates (metres).
struct Bone {
  Vec3 a;
  Vec3 b;
  Segment segment;
};

/// True for the left leg segments.
[[nodiscard]] bool is_left(Segment s) noexcept;
/// True for the right leg segments.
[[nodiscard]] bool is_right(Segment s) noexcept;

/// Bones of the stick figure for one frame: pelvis (hip to hip), trunk, head, thighs, shanks and
/// for each foot ankle-heel, heel-toe and ankle-toe. Heel and toe lie on the sole.
[[nodiscard]] std::vector<Bone> skeleton_bones(const Frame& frame, const BodyDimensions& body);

/// World position of a sensor mounted on `mount.segment` in this frame.
[[nodiscard]] Vec3 sensor_position(const Frame& frame, const SensorMount& mount);

/// Pinhole camera orbiting a target point. World z is up.
struct Camera {
  double azimuth_deg = -35.0;   ///< angle around the vertical axis, 0 = looking from +x
  double elevation_deg = 15.0;  ///< above the horizon, limited to [-85, 85]
  double distance_m = 4.0;      ///< from the target
  double fov_deg = 40.0;        ///< vertical field of view
  Vec3 target{0.0, 0.0, 0.9};

  void orbit(double d_azimuth_deg, double d_elevation_deg) noexcept;
  void zoom(double factor) noexcept;  ///< factor < 1 moves closer; distance stays in [0.5, 50]
  [[nodiscard]] Vec3 position() const noexcept;
};

struct ScreenPoint {
  double x = 0.0;        ///< pixels, right
  double y = 0.0;        ///< pixels, down
  double depth = 0.0;    ///< metres along the view direction
  bool visible = false;  ///< false if the point is behind (or too close to) the camera
};

/// Projects a world point to a view of `width_px` x `height_px` pixels.
[[nodiscard]] ScreenPoint project(const Camera& cam, Vec3 world, double width_px,
                                  double height_px) noexcept;

}  // namespace locomora
