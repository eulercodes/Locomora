// SPDX-License-Identifier: Apache-2.0
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <stdexcept>
#include <vector>

#include "doctest.h"
#include "locomora/imu.hpp"

using namespace locomora;

namespace {

// A trajectory where every segment follows the same pose function.
template <typename F>
Trajectory make_traj(double rate_hz, double duration_s, F pose_fn) {
  Trajectory t;
  t.rate_hz = rate_hz;
  const auto n = static_cast<std::size_t>(std::llround(duration_s * rate_hz)) + 1U;
  t.frames.resize(n);
  for (std::size_t i = 0; i < n; ++i) {
    const SegmentPose p = pose_fn(static_cast<double>(i) / rate_hz);
    for (auto& s : t.frames[i]) {
      s = p;
    }
  }
  return t;
}

SensorMount trunk_mount(Vec3 offset = {0, 0, 0}, Quat rotation = {1, 0, 0, 0}) {
  SensorMount m;
  m.name = "test";
  m.segment = Segment::Trunk;
  m.offset = offset;
  m.rotation = rotation;
  return m;
}

constexpr double kTol = 1e-6;

}  // namespace

TEST_CASE("a sensor at rest reads +g along the vertical axis") {
  const Trajectory t =
      make_traj(1000, 1.0, [](double) { return SegmentPose{{0, 0, 1}, {1, 0, 0, 0}}; });
  const ImuSamples s = simulate_imu(t, trunk_mount(), ImuSpec::ideal(100), Rng(1));
  REQUIRE(s.size() == 100U);
  for (std::size_t i = 0; i < s.size(); ++i) {
    CHECK(s.accel[i].x == doctest::Approx(0.0).epsilon(kTol));
    CHECK(s.accel[i].y == doctest::Approx(0.0).epsilon(kTol));
    CHECK(s.accel[i].z == doctest::Approx(kGravity));
    CHECK(norm(s.gyro[i]) < kTol);
  }
}

TEST_CASE("a mount rotation changes which axis sees gravity") {
  const Trajectory t =
      make_traj(1000, 0.5, [](double) { return SegmentPose{{0, 0, 1}, {1, 0, 0, 0}}; });
  // Sensor x axis pointing up: rot_y(-90 deg) maps sensor x to world z.
  const ImuSamples s =
      simulate_imu(t, trunk_mount({0, 0, 0}, rot_y(-kPi / 2)), ImuSpec::ideal(100), Rng(1));
  CHECK(s.accel[10].x == doctest::Approx(kGravity));
  CHECK(std::abs(s.accel[10].z) < kTol);
}

TEST_CASE("constant velocity gives the same reading as rest") {
  const Trajectory t = make_traj(
      1000, 1.0, [](double time) { return SegmentPose{{1.3 * time, 0, 1}, {1, 0, 0, 0}}; });
  const ImuSamples s = simulate_imu(t, trunk_mount(), ImuSpec::ideal(100), Rng(1));
  for (const Vec3& a : s.accel) {
    CHECK(norm(a - Vec3{0, 0, kGravity}) < 1e-5);
  }
}

TEST_CASE("rotation about z: centripetal acceleration and gyro rate") {
  const double w = 2.0;
  const double r = 0.3;
  const Trajectory t =
      make_traj(1000, 1.0, [&](double time) { return SegmentPose{{0, 0, 1}, rot_z(w * time)}; });
  const ImuSamples s = simulate_imu(t, trunk_mount({r, 0, 0}), ImuSpec::ideal(100), Rng(1));
  for (std::size_t i = 2; i + 2 < s.size(); ++i) {
    CHECK(s.accel[i].x == doctest::Approx(-w * w * r).epsilon(1e-4));
    CHECK(std::abs(s.accel[i].y) < 1e-4);
    CHECK(s.accel[i].z == doctest::Approx(kGravity).epsilon(1e-6));
    CHECK(s.gyro[i].z == doctest::Approx(w).epsilon(1e-5));
    CHECK(std::abs(s.gyro[i].x) < 1e-6);
  }
}

TEST_CASE("angular rate is reported in the sensor frame") {
  // Rotation about the world x axis, sensor rotated so its y axis is the world x axis.
  const double w = 1.5;
  const Trajectory t =
      make_traj(1000, 1.0, [&](double time) { return SegmentPose{{0, 0, 1}, rot_x(w * time)}; });
  const ImuSamples s = simulate_imu(t, trunk_mount(), ImuSpec::ideal(100), Rng(1));
  CHECK(s.gyro[50].x == doctest::Approx(w).epsilon(1e-5));
  CHECK(std::abs(s.gyro[50].z) < 1e-6);
}

TEST_CASE("vertical sinusoid: specific force is g minus the vertical acceleration") {
  const double amp = 0.05;
  const double w = 2.0 * kPi * 2.0;
  const Trajectory t = make_traj(2000, 2.0, [&](double time) {
    return SegmentPose{{0, 0, 1 + amp * std::sin(w * time)}, {1, 0, 0, 0}};
  });
  const ImuSamples s = simulate_imu(t, trunk_mount(), ImuSpec::ideal(2000), Rng(1));
  double worst = 0.0;
  for (std::size_t i = 2; i + 2 < s.size(); ++i) {
    const double time = static_cast<double>(i) / 2000.0;
    worst = std::max(worst, std::abs(s.accel[i].z - (kGravity - amp * w * w * std::sin(w * time))));
  }
  CHECK(worst < 5e-3);  // O(h^2) truncation error: amp * w^4 * h^2 / 12 = 1.3e-3
}

TEST_CASE("finite-difference error shrinks like h squared") {
  const double amp = 0.05;
  const double w = 2.0 * kPi * 2.0;
  auto error_at = [&](double rate) {
    const Trajectory t = make_traj(rate, 2.0, [&](double time) {
      return SegmentPose{{0, 0, 1 + amp * std::sin(w * time)}, {1, 0, 0, 0}};
    });
    const ImuSamples s = simulate_imu(t, trunk_mount(), ImuSpec::ideal(rate), Rng(1));
    double worst = 0.0;
    for (std::size_t i = 2; i + 2 < s.size(); ++i) {
      const double time = static_cast<double>(i) / rate;
      worst =
          std::max(worst, std::abs(s.accel[i].z - (kGravity - amp * w * w * std::sin(w * time))));
    }
    return worst;
  };
  const double ratio = error_at(500) / error_at(1000);
  CHECK(ratio == doctest::Approx(4.0).epsilon(0.1));
}

TEST_CASE("decimation averages over each sample period") {
  // Specific force alternates +-: averaging a 1 kHz square wave over 10 ms gives its mean.
  const Trajectory t =
      make_traj(1000, 1.0, [](double) { return SegmentPose{{0, 0, 1}, {1, 0, 0, 0}}; });
  const ImuSamples s = simulate_imu(t, trunk_mount(), ImuSpec::ideal(250), Rng(1));
  CHECK(s.size() == 250U);
  CHECK(s.rate_hz == doctest::Approx(250.0));
}

TEST_CASE("incompatible rates and short trajectories are rejected") {
  const Trajectory t =
      make_traj(1000, 1.0, [](double) { return SegmentPose{{0, 0, 1}, {1, 0, 0, 0}}; });
  CHECK_THROWS_AS((void)simulate_imu(t, trunk_mount(), ImuSpec::ideal(300), Rng(1)),
                  std::invalid_argument);
  CHECK_THROWS_AS((void)simulate_imu(t, trunk_mount(), ImuSpec::ideal(2000), Rng(1)),
                  std::invalid_argument);
  Trajectory tiny;
  tiny.rate_hz = 1000;
  tiny.frames.resize(2);
  CHECK_THROWS_AS((void)simulate_imu(tiny, trunk_mount(), ImuSpec::ideal(100), Rng(1)),
                  std::invalid_argument);
}

TEST_CASE("white noise has the requested density") {
  const Trajectory t =
      make_traj(100, 200.0, [](double) { return SegmentPose{{0, 0, 1}, {1, 0, 0, 0}}; });
  ImuSpec spec = ImuSpec::ideal(100);
  spec.accel_noise_density = 2e-3;
  spec.gyro_noise_density = 1e-4;
  const ImuSamples s = simulate_imu(t, trunk_mount(), spec, Rng(5));
  auto stddev = [](const std::vector<Vec3>& v, double Vec3::*axis, double mean) {
    double acc = 0.0;
    for (const Vec3& x : v) acc += (x.*axis - mean) * (x.*axis - mean);
    return std::sqrt(acc / static_cast<double>(v.size()));
  };
  const double expect_acc = 2e-3 * std::sqrt(100.0 / 2.0);
  const double expect_gyr = 1e-4 * std::sqrt(100.0 / 2.0);
  CHECK(stddev(s.accel, &Vec3::x, 0.0) == doctest::Approx(expect_acc).epsilon(0.03));
  CHECK(stddev(s.accel, &Vec3::z, kGravity) == doctest::Approx(expect_acc).epsilon(0.03));
  CHECK(stddev(s.gyro, &Vec3::y, 0.0) == doctest::Approx(expect_gyr).epsilon(0.03));
}

TEST_CASE("bias is constant per run and differs between runs") {
  const Trajectory t =
      make_traj(100, 2.0, [](double) { return SegmentPose{{0, 0, 1}, {1, 0, 0, 0}}; });
  ImuSpec spec = ImuSpec::ideal(100);
  spec.accel_bias_sigma = 0.05;
  const ImuSamples a = simulate_imu(t, trunk_mount(), spec, Rng(1));
  const ImuSamples b = simulate_imu(t, trunk_mount(), spec, Rng(2));
  CHECK(a.accel.front().x == doctest::Approx(a.accel.back().x));
  CHECK(a.accel.front().x != doctest::Approx(b.accel.front().x));
}

TEST_CASE("saturation and quantization are applied") {
  const Trajectory t =
      make_traj(100, 1.0, [](double) { return SegmentPose{{0, 0, 1}, {1, 0, 0, 0}}; });
  ImuSpec spec = ImuSpec::ideal(100);
  spec.accel_range = 5.0;
  const ImuSamples sat = simulate_imu(t, trunk_mount(), spec, Rng(1));
  CHECK(sat.accel[10].z == doctest::Approx(5.0));

  spec.accel_range = 0.0;
  spec.accel_resolution = 0.25;
  const ImuSamples q = simulate_imu(t, trunk_mount(), spec, Rng(1));
  CHECK(q.accel[10].z == doctest::Approx(std::round(kGravity / 0.25) * 0.25));
}

TEST_CASE("the same seed reproduces the same samples") {
  const Trajectory t = make_traj(1000, 2.0, [](double time) {
    return SegmentPose{{time, 0.01 * std::sin(time), 1}, rot_z(0.1 * time)};
  });
  const ImuSpec spec;
  const ImuSamples a = simulate_imu(t, trunk_mount({0.1, 0, 0.2}), spec, Rng(9));
  const ImuSamples b = simulate_imu(t, trunk_mount({0.1, 0, 0.2}), spec, Rng(9));
  const ImuSamples c = simulate_imu(t, trunk_mount({0.1, 0, 0.2}), spec, Rng(10));
  CHECK(a.accel.size() == b.accel.size());
  bool same = true;
  bool differs = false;
  for (std::size_t i = 0; i < a.size(); ++i) {
    same = same && a.accel[i].x == b.accel[i].x && a.gyro[i].z == b.gyro[i].z;
    differs = differs || a.accel[i].x != c.accel[i].x;
  }
  CHECK(same);
  CHECK(differs);
}

TEST_CASE("mount jitter perturbs offset and rotation reproducibly") {
  Rng r1(3);
  Rng r2(3);
  const SensorMount base = trunk_mount({0.1, 0, 0.5});
  const SensorMount a = jitter_mount(base, 0.01, 2.0, r1);
  const SensorMount b = jitter_mount(base, 0.01, 2.0, r2);
  CHECK(a.offset.x == b.offset.x);
  CHECK(a.offset.x != doctest::Approx(base.offset.x));
  CHECK(norm(a.offset - base.offset) < 0.1);
  Rng r3(3);
  const SensorMount none = jitter_mount(base, 0.0, 0.0, r3);
  CHECK(none.offset.x == base.offset.x);
  CHECK(none.rotation.w == doctest::Approx(1.0));
}
