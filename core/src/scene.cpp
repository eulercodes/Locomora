// SPDX-License-Identifier: MIT
#include "locomora/scene.hpp"

#include <algorithm>
#include <cmath>

namespace locomora {

bool is_left(Segment s) noexcept {
  return s == Segment::ThighLeft || s == Segment::ShankLeft || s == Segment::FootLeft;
}

bool is_right(Segment s) noexcept {
  return s == Segment::ThighRight || s == Segment::ShankRight || s == Segment::FootRight;
}

std::vector<Bone> skeleton_bones(const Frame& f, const BodyDimensions& body) {
  const auto at = [&f](Segment s) -> const SegmentPose& { return f[static_cast<std::size_t>(s)]; };
  std::vector<Bone> out;
  out.reserve(13);

  out.push_back(
      {at(Segment::ThighLeft).position, at(Segment::ThighRight).position, Segment::Pelvis});

  const SegmentPose& trunk = at(Segment::Trunk);
  const SegmentPose& head = at(Segment::Head);
  out.push_back({trunk.position, head.position, Segment::Trunk});
  out.push_back({head.position,
                 head.position + rotate(head.orientation, {0.0, 0.0, body.head_length}),
                 Segment::Head});

  struct Leg {
    Segment thigh, shank, foot;
  };
  for (const Leg& leg : {Leg{Segment::ThighLeft, Segment::ShankLeft, Segment::FootLeft},
                         Leg{Segment::ThighRight, Segment::ShankRight, Segment::FootRight}}) {
    const Vec3 hip = at(leg.thigh).position;
    const Vec3 knee = at(leg.shank).position;
    const SegmentPose& foot = at(leg.foot);
    out.push_back({hip, knee, leg.thigh});
    out.push_back({knee, foot.position, leg.shank});
    const Vec3 heel = foot.position +
                      rotate(foot.orientation, {-body.heel_behind_ankle, 0.0, -body.ankle_height});
    const Vec3 toe = foot.position +
                     rotate(foot.orientation, {body.toe_ahead_of_ankle, 0.0, -body.ankle_height});
    out.push_back({foot.position, heel, leg.foot});
    out.push_back({heel, toe, leg.foot});
    out.push_back({foot.position, toe, leg.foot});
  }
  return out;
}

Vec3 sensor_position(const Frame& frame, const SensorMount& mount) {
  const SegmentPose& p = frame[static_cast<std::size_t>(mount.segment)];
  return p.position + rotate(p.orientation, mount.offset);
}

void Camera::orbit(double d_azimuth_deg, double d_elevation_deg) noexcept {
  azimuth_deg = std::fmod(azimuth_deg + d_azimuth_deg, 360.0);
  elevation_deg = std::clamp(elevation_deg + d_elevation_deg, -85.0, 85.0);
}

void Camera::zoom(double factor) noexcept {
  distance_m = std::clamp(distance_m * factor, 0.5, 50.0);
}

Vec3 Camera::position() const noexcept {
  const double az = deg2rad(azimuth_deg);
  const double el = deg2rad(elevation_deg);
  return target +
         distance_m * Vec3{std::cos(el) * std::cos(az), std::cos(el) * std::sin(az), std::sin(el)};
}

ScreenPoint project(const Camera& cam, Vec3 world, double width_px, double height_px) noexcept {
  const Vec3 eye = cam.position();
  const Vec3 fwd = (cam.target - eye) / norm(cam.target - eye);
  const Vec3 right_raw = cross(fwd, {0.0, 0.0, 1.0});
  const Vec3 right = right_raw / norm(right_raw);  // |elevation| <= 85 deg, so never zero
  const Vec3 up = cross(right, fwd);

  const Vec3 d = world - eye;
  ScreenPoint p;
  p.depth = dot(d, fwd);
  if (p.depth < 0.05) {
    return p;
  }
  const double focal = 0.5 * height_px / std::tan(0.5 * deg2rad(cam.fov_deg));
  p.x = 0.5 * width_px + focal * dot(d, right) / p.depth;
  p.y = 0.5 * height_px - focal * dot(d, up) / p.depth;
  p.visible = true;
  return p;
}

}  // namespace locomora
