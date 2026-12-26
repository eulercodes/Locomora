// SPDX-License-Identifier: Apache-2.0
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <stdexcept>

#include "doctest.h"
#include "locomora/kinematic.hpp"

using namespace locomora;

namespace {

GeneratedWalk make(const WalkRequest& r, std::uint64_t seed = 42) {
  return KinematicBackend{}.generate(r, Rng(seed));
}

WalkRequest base() {
  WalkRequest r;
  r.duration_s = 12.0;
  return r;
}

double dist(const Trajectory& t, std::size_t i, Segment a, Segment b) {
  return norm(t.pose(i, a).position - t.pose(i, b).position);
}

}  // namespace

TEST_CASE("from_axes reproduces a rotation about z") {
  const Quat q = from_axes({0, 1, 0}, {-1, 0, 0}, {0, 0, 1});
  const Vec3 v = rotate(q, {1, 0, 0});
  CHECK(v.x == doctest::Approx(0.0).epsilon(1e-12));
  CHECK(v.y == doctest::Approx(1.0));
  CHECK(v.z == doctest::Approx(0.0).epsilon(1e-12));
}

TEST_CASE("kinematic backend is registered and not physics based") {
  const BackendInfo info = KinematicBackend{}.info();
  CHECK(info.id == "kinematic");
  CHECK_FALSE(info.physics_based);
}

TEST_CASE("generation is deterministic for a seed and differs between seeds") {
  const WalkRequest r = base();
  const auto a = make(r, 7);
  const auto b = make(r, 7);
  const auto c = make(r, 8);
  REQUIRE(a.trajectory.size() == b.trajectory.size());
  bool identical = true;
  bool differs = false;
  for (std::size_t i = 0; i < a.trajectory.size(); i += 17) {
    for (std::size_t s = 0; s < kNumSegments; ++s) {
      const Vec3 pa = a.trajectory.frames[i][s].position;
      const Vec3 pb = b.trajectory.frames[i][s].position;
      const Vec3 pc = c.trajectory.frames[i][s].position;
      identical = identical && pa.x == pb.x && pa.y == pb.y && pa.z == pb.z;
      differs = differs || pa.x != pc.x || pa.z != pc.z;
    }
  }
  CHECK(identical);
  CHECK(differs);
}

TEST_CASE("invalid requests are rejected") {
  auto throws = [](auto mutate) {
    WalkRequest r = base();
    mutate(r);
    return KinematicBackend{}.generate(r, Rng(1));
  };
  CHECK_THROWS_AS(throws([](WalkRequest& r) { r.height_m = 0.5; }), std::invalid_argument);
  CHECK_THROWS_AS(throws([](WalkRequest& r) { r.duration_s = 0.0; }), std::invalid_argument);
  CHECK_THROWS_AS(throws([](WalkRequest& r) { r.sim_rate_hz = 10.0; }), std::invalid_argument);
  CHECK_THROWS_AS(throws([](WalkRequest& r) { r.walk.speed_mps = 5.0; }), std::invalid_argument);
  CHECK_THROWS_AS(throws([](WalkRequest& r) { r.walk.cadence_spm = 10.0; }), std::invalid_argument);
  CHECK_THROWS_AS(throws([](WalkRequest& r) { r.walk.stride_time_cv = 0.5; }),
                  std::invalid_argument);
  CHECK_THROWS_AS(throws([](WalkRequest& r) { r.impairment.step_length_asymmetry = 0.9; }),
                  std::invalid_argument);
  CHECK_THROWS_AS(throws([](WalkRequest& r) { r.impairment.left.swing_clearance_scale = 3.0; }),
                  std::invalid_argument);
}

TEST_CASE("default walk matches the requested speed and cadence") {
  const auto w = make(base());
  const auto& d = w.diagnostics;
  CHECK(d.mean_speed_mps == doctest::Approx(1.3).epsilon(0.01));
  CHECK(d.stride_time_mean_s == doctest::Approx(120.0 / 112.0).epsilon(0.03));
  CHECK(d.stride_count >= 8);
  CHECK(w.trajectory.rate_hz == doctest::Approx(1000.0));
  CHECK(w.trajectory.size() == 12001U);
}

TEST_CASE("an explicit cadence sets the stride time") {
  WalkRequest r = base();
  r.walk.cadence_spm = 90.0;
  r.walk.stride_time_cv = 0.0;
  const auto w = make(r);
  CHECK(w.diagnostics.stride_time_mean_s == doctest::Approx(120.0 / 90.0).epsilon(0.005));
  CHECK(w.diagnostics.stride_time_cv < 1e-3);
}

TEST_CASE("stride time variability follows the request") {
  WalkRequest r = base();
  r.duration_s = 120.0;
  r.walk.stride_time_cv = 0.04;
  const auto w = make(r);
  CHECK(w.diagnostics.stride_time_cv > 0.015);
  CHECK(w.diagnostics.stride_time_cv < 0.08);
}

TEST_CASE("segment lengths are preserved by the leg solver") {
  const WalkRequest r = base();
  const BodyDimensions body = make_body(r.height_m);
  const auto w = make(r);
  double worst = 0.0;
  for (std::size_t i = 0; i < w.trajectory.size(); i += 7) {
    worst = std::max(worst, std::abs(dist(w.trajectory, i, Segment::ThighLeft, Segment::ShankLeft) -
                                     body.thigh_left));
    worst =
        std::max(worst, std::abs(dist(w.trajectory, i, Segment::ShankRight, Segment::FootRight) -
                                 body.shank_right));
  }
  CHECK(worst < 1e-6);
}

TEST_CASE("stance feet are planted, swing feet clear the ground, legs stay in reach") {
  const auto w = make(base());
  const auto& d = w.diagnostics;
  CHECK(d.contact_slip_speed_mps < 0.01);
  CHECK(d.min_swing_clearance_m > 0.012);
  CHECK(d.ik_clamped_fraction < 0.01);
  CHECK(d.pelvis_vertical_range_m > 0.02);
  CHECK(d.pelvis_vertical_range_m < 0.10);
}

TEST_CASE("feet never sink below the floor by more than a few millimetres") {
  const WalkRequest r = base();
  const BodyDimensions body = make_body(r.height_m);
  const auto w = make(r);
  double lowest = 1.0;
  for (std::size_t i = 0; i < w.trajectory.size(); i += 3) {
    for (const Segment s : {Segment::FootLeft, Segment::FootRight}) {
      const SegmentPose& p = w.trajectory.pose(i, s);
      for (const double lx : {-body.heel_behind_ankle, body.toe_ahead_of_ankle}) {
        lowest =
            std::min(lowest, (p.position + rotate(p.orientation, {lx, 0, -body.ankle_height})).z);
      }
    }
  }
  CHECK(lowest > -0.003);
}

TEST_CASE("knee flexion stays within a plausible range") {
  const auto w = make(base());
  double lo = 1e9;
  double hi = -1e9;
  for (std::size_t i = 0; i < w.trajectory.size(); i += 5) {
    const Vec3 h = w.trajectory.pose(i, Segment::ThighRight).position;
    const Vec3 k = w.trajectory.pose(i, Segment::ShankRight).position;
    const Vec3 a = w.trajectory.pose(i, Segment::FootRight).position;
    const double flex = rad2deg(
        std::acos(std::clamp(dot((k - h) / norm(k - h), (a - k) / norm(a - k)), -1.0, 1.0)));
    lo = std::min(lo, flex);
    hi = std::max(hi, flex);
  }
  CHECK(lo >= 0.0);
  CHECK(lo < 15.0);
  CHECK(hi > 45.0);
  CHECK(hi < 90.0);
}

TEST_CASE("the walk advances along +x and the trunk stays above the pelvis") {
  const auto w = make(base());
  const auto& t = w.trajectory;
  CHECK(t.pose(t.size() - 1, Segment::Pelvis).position.x > 10.0);
  for (std::size_t i = 0; i < t.size(); i += 100) {
    CHECK(t.pose(i, Segment::Head).position.z > t.pose(i, Segment::Pelvis).position.z + 0.4);
  }
}

TEST_CASE("leg length difference lengthens the left leg") {
  WalkRequest r = base();
  r.impairment.leg_length_diff_m = 0.03;
  const auto w = make(r);
  const double left = dist(w.trajectory, 0, Segment::ThighLeft, Segment::ShankLeft) +
                      dist(w.trajectory, 0, Segment::ShankLeft, Segment::FootLeft);
  const double right = dist(w.trajectory, 0, Segment::ThighRight, Segment::ShankRight) +
                       dist(w.trajectory, 0, Segment::ShankRight, Segment::FootRight);
  CHECK(left - right == doctest::Approx(0.03).epsilon(0.05));
  CHECK(w.diagnostics.contact_slip_speed_mps < 0.01);
}

TEST_CASE("impairments keep the walk valid and change it") {
  const auto ref = make(base());
  WalkRequest r = base();
  r.impairment.step_length_asymmetry = 0.15;
  r.impairment.step_time_asymmetry = 0.05;
  r.impairment.left.swing_clearance_scale = 0.0;
  const auto w = make(r);
  CHECK(w.diagnostics.mean_speed_mps == doctest::Approx(1.3).epsilon(0.01));
  CHECK(w.diagnostics.contact_slip_speed_mps < 0.01);
  CHECK(w.diagnostics.ik_clamped_fraction < 0.10);
  CHECK(w.diagnostics.min_swing_clearance_m < ref.diagnostics.min_swing_clearance_m);
  CHECK(w.diagnostics.min_swing_clearance_m > -0.003);
}

TEST_CASE("step-time asymmetry keeps the pelvis motion smooth") {
  WalkRequest r = base();
  r.walk.stride_time_cv = 0.0;
  r.impairment.step_time_asymmetry = 0.06;
  const auto w = make(r);
  const auto& t = w.trajectory;
  const double dt = 1.0 / t.rate_hz;
  auto az = [&](std::size_t i) {
    return (t.pose(i + 1, Segment::Pelvis).position.z -
            2.0 * t.pose(i, Segment::Pelvis).position.z +
            t.pose(i - 1, Segment::Pelvis).position.z) /
           (dt * dt);
  };
  double worst_jump = 0.0;
  for (std::size_t i = 2; i + 2 < t.size(); ++i) {
    worst_jump = std::max(worst_jump, std::abs(az(i + 1) - az(i)));
  }
  CHECK(worst_jump < 1.0);  // an uncancelled edge of the old profile gave about 5 m/s^2
  CHECK(w.diagnostics.ik_clamped_fraction < 0.01);
}

TEST_CASE("a leg-length difference keeps the reach errors small") {
  WalkRequest r = base();
  r.impairment.leg_length_diff_m = 0.03;
  const auto w = make(r);
  // Known limitation: about 3 % of frames miss the target by more than 2 mm (see
  // docs/ANTHROPOMETRY.md). The threshold guards against it getting worse.
  CHECK(w.diagnostics.ik_clamped_fraction < 0.05);
}
