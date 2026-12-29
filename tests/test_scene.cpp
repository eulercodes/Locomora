// SPDX-License-Identifier: MIT
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>

#include "doctest.h"
#include "locomora/config.hpp"
#include "locomora/scene.hpp"
#include "locomora/simulation.hpp"

using namespace locomora;

namespace {

double length(const Bone& b) { return norm(b.b - b.a); }

const WalkReplay& replay() {
  static const WalkReplay r = [] {
    SimulationConfig cfg = default_config();
    cfg.request.duration_s = 10.0;
    return simulate_walk_with_motion(cfg, 0);
  }();
  return r;
}

}  // namespace

TEST_CASE("simulate_walk_with_motion matches simulate_walk and returns the trajectory") {
  SimulationConfig cfg = default_config();
  cfg.request.duration_s = 6.0;
  const WalkReplay a = simulate_walk_with_motion(cfg, 0);
  const WalkRecording b = simulate_walk(cfg, 0);
  CHECK(a.trajectory.size() > 5000);
  REQUIRE(a.recording.sensors.size() == b.sensors.size());
  CHECK(a.recording.sensors[0].imu.accel.size() == b.sensors[0].imu.accel.size());
  CHECK(a.recording.sensors[0].imu.accel[100].z == b.sensors[0].imu.accel[100].z);
}

TEST_CASE("bone lengths equal the body dimensions in every sampled frame") {
  const BodyDimensions body = make_body(1.75);
  const Trajectory& t = replay().trajectory;
  for (std::size_t i = 0; i < t.size(); i += 250) {
    const std::vector<Bone> bones = skeleton_bones(t.frames[i], body);
    REQUIRE(bones.size() == 13);
    CHECK(length(bones[0]) == doctest::Approx(2.0 * body.hip_half_spacing).epsilon(1e-6));
    CHECK(length(bones[1]) == doctest::Approx(body.trunk_length).epsilon(1e-6));
    CHECK(length(bones[2]) == doctest::Approx(body.head_length).epsilon(1e-6));
    CHECK(length(bones[3]) == doctest::Approx(body.thigh_right).epsilon(1e-3));
    CHECK(length(bones[4]) == doctest::Approx(body.shank_right).epsilon(1e-3));
    CHECK(length(bones[8]) == doctest::Approx(body.thigh_left).epsilon(1e-3));
    CHECK(length(bones[9]) == doctest::Approx(body.shank_left).epsilon(1e-3));
  }
}

TEST_CASE("the feet never go below the ground") {
  const BodyDimensions body = make_body(1.75);
  const Trajectory& t = replay().trajectory;
  double lowest = 1e9;
  for (std::size_t i = 0; i < t.size(); i += 5) {
    for (const Bone& b : skeleton_bones(t.frames[i], body)) {
      if (b.segment == Segment::FootLeft || b.segment == Segment::FootRight) {
        lowest = std::min({lowest, b.a.z, b.b.z});
      }
    }
  }
  CHECK(lowest > -0.005);
  CHECK(lowest < 0.005);  // and they do touch it
}

TEST_CASE("the head ends near the body height without a neck") {
  const BodyDimensions body = make_body(1.75);
  const std::vector<Bone> bones = skeleton_bones(replay().trajectory.frames[0], body);
  const double top = std::max(bones[2].a.z, bones[2].b.z);
  CHECK(top > 1.5);
  CHECK(top < 1.8);
}

TEST_CASE("segment side helpers") {
  CHECK(is_left(Segment::FootLeft));
  CHECK_FALSE(is_left(Segment::FootRight));
  CHECK(is_right(Segment::ThighRight));
  CHECK_FALSE(is_right(Segment::Pelvis));
  CHECK_FALSE(is_left(Segment::Trunk));
}

TEST_CASE("sensor_position follows the segment") {
  const SimulationConfig cfg = default_config();
  const SensorMount m = to_mount(cfg.sensors[0]);  // sternum on the trunk
  const Frame& f = replay().trajectory.frames[100];
  const Vec3 p = sensor_position(f, m);
  const SegmentPose& trunk = f[static_cast<std::size_t>(Segment::Trunk)];
  CHECK(norm(p - trunk.position) == doctest::Approx(norm(m.offset)).epsilon(1e-9));
  CHECK(p.z > 1.0);
}

TEST_CASE("the camera target projects to the view centre") {
  Camera cam;
  const ScreenPoint p = project(cam, cam.target, 800, 600);
  REQUIRE(p.visible);
  CHECK(p.x == doctest::Approx(400.0).epsilon(1e-9));
  CHECK(p.y == doctest::Approx(300.0).epsilon(1e-9));
  CHECK(p.depth == doctest::Approx(cam.distance_m).epsilon(1e-9));
}

TEST_CASE("up is up on screen and the view is not mirrored") {
  Camera cam;
  cam.azimuth_deg = 0.0;  // camera on +x looking toward -x
  cam.elevation_deg = 0.0;
  const Vec3 t = cam.target;
  CHECK(project(cam, t + Vec3{0, 0, 0.3}, 800, 600).y < 300.0);
  // Looking toward -x with z up, the world +y axis points to the screen's right.
  CHECK(project(cam, t + Vec3{0, 0.3, 0}, 800, 600).x > 400.0);
  CHECK(project(cam, t + Vec3{0.3, 0, 0}, 800, 600).depth < cam.distance_m);
}

TEST_CASE("points behind the camera are not visible") {
  Camera cam;
  const Vec3 behind = cam.position() + (cam.position() - cam.target);
  CHECK_FALSE(project(cam, behind, 800, 600).visible);
}

TEST_CASE("orbit and zoom are clamped") {
  Camera cam;
  cam.orbit(0.0, 1000.0);
  CHECK(cam.elevation_deg == doctest::Approx(85.0));
  cam.orbit(0.0, -1000.0);
  CHECK(cam.elevation_deg == doctest::Approx(-85.0));
  cam.zoom(1e-6);
  CHECK(cam.distance_m == doctest::Approx(0.5));
  cam.zoom(1e9);
  CHECK(cam.distance_m == doctest::Approx(50.0));
  // straight down is still projectable
  cam.elevation_deg = 85.0;
  CHECK(project(cam, cam.target, 100, 100).visible);
}
