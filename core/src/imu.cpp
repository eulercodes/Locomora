// SPDX-License-Identifier: Apache-2.0
#include "locomora/imu.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <stdexcept>

namespace locomora {
namespace {

Vec3 normal_vec(Rng& rng, double sigma) {
  const double x = rng.normal(0.0, sigma);
  const double y = rng.normal(0.0, sigma);
  const double z = rng.normal(0.0, sigma);
  return {x, y, z};
}

Quat small_rotation(Vec3 v) {
  const double a = norm(v);
  return a > 0.0 ? from_axis_angle(v / a, a) : Quat{1, 0, 0, 0};
}

// Per-run error state of one three-axis sensor (accelerometer or gyroscope).
struct AxisErrors {
  Quat misalignment{1, 0, 0, 0};
  Vec3 gain{1, 1, 1};
  Vec3 bias{0, 0, 0};
  double noise_sigma = 0.0;  // per sample, after decimation
  double walk_step = 0.0;    // per sample
  double range = 0.0;
  double resolution = 0.0;

  AxisErrors(Rng& rng, const ImuSpec& s, double bias_sigma, double density, double walk,
             double range_, double resolution_)
      : misalignment(small_rotation(normal_vec(rng, deg2rad(s.misalignment_sigma_deg)))),
        bias(normal_vec(rng, bias_sigma)),
        noise_sigma(density * std::sqrt(s.rate_hz / 2.0)),
        walk_step(walk * std::sqrt(1.0 / s.rate_hz)),
        range(range_),
        resolution(resolution_) {
    const Vec3 g = normal_vec(rng, s.scale_factor_sigma);
    gain = {1.0 + g.x, 1.0 + g.y, 1.0 + g.z};
  }

  Vec3 apply(Vec3 truth, Rng& rng) {
    if (walk_step > 0.0) {
      bias += normal_vec(rng, walk_step);
    }
    const Vec3 m = rotate(misalignment, truth);
    Vec3 v{gain.x * m.x, gain.y * m.y, gain.z * m.z};
    v += bias;
    if (noise_sigma > 0.0) {
      v += normal_vec(rng, noise_sigma);
    }
    auto finish = [&](double x) {
      if (range > 0.0) x = std::clamp(x, -range, range);
      if (resolution > 0.0) x = std::round(x / resolution) * resolution;
      return x;
    };
    return {finish(v.x), finish(v.y), finish(v.z)};
  }
};

// Body-frame angular rate that takes orientation a to orientation b in time `dt`.
Vec3 angular_rate(Quat a, Quat b, double dt) {
  Quat rel = conjugate(a) * b;
  if (rel.w < 0.0) {
    rel = -1.0 * rel;
  }
  const double s = std::sqrt(rel.x * rel.x + rel.y * rel.y + rel.z * rel.z);
  if (s < 1e-15) {
    return {0, 0, 0};
  }
  const double angle = 2.0 * std::atan2(s, rel.w);
  return Vec3{rel.x, rel.y, rel.z} * (angle / (s * dt));
}

}  // namespace

ImuSpec ImuSpec::ideal(double rate_hz) {
  ImuSpec s;
  s.rate_hz = rate_hz;
  s.accel_noise_density = 0.0;
  s.gyro_noise_density = 0.0;
  s.accel_bias_sigma = 0.0;
  s.gyro_bias_sigma = 0.0;
  s.accel_bias_walk = 0.0;
  s.gyro_bias_walk = 0.0;
  s.scale_factor_sigma = 0.0;
  s.misalignment_sigma_deg = 0.0;
  s.accel_range = 0.0;
  s.gyro_range = 0.0;
  s.accel_resolution = 0.0;
  s.gyro_resolution = 0.0;
  return s;
}

ImuSamples simulate_imu(const Trajectory& traj, const SensorMount& mount, const ImuSpec& spec,
                        Rng rng) {
  if (traj.size() < 3) {
    throw std::invalid_argument("simulate_imu: trajectory needs at least 3 frames");
  }
  if (!(spec.rate_hz > 0.0) || !(traj.rate_hz >= spec.rate_hz)) {
    throw std::invalid_argument("simulate_imu: IMU rate must be positive and <= simulation rate");
  }
  const double ratio_real = traj.rate_hz / spec.rate_hz;
  const auto ratio = static_cast<std::size_t>(std::llround(ratio_real));
  if (ratio == 0 || std::abs(ratio_real - static_cast<double>(ratio)) > 1e-6) {
    throw std::invalid_argument("simulate_imu: simulation rate must be a multiple of IMU rate");
  }

  const double dt = 1.0 / traj.rate_hz;
  const std::size_t n = traj.size();
  const Vec3 g_world{0.0, 0.0, -kGravity};

  Rng rng_acc = rng.split(1);
  Rng rng_gyr = rng.split(2);
  Rng rng_acc_noise = rng.split(3);
  Rng rng_gyr_noise = rng.split(4);
  AxisErrors acc(rng_acc, spec, spec.accel_bias_sigma, spec.accel_noise_density,
                 spec.accel_bias_walk, spec.accel_range, spec.accel_resolution);
  AxisErrors gyr(rng_gyr, spec, spec.gyro_bias_sigma, spec.gyro_noise_density, spec.gyro_bias_walk,
                 spec.gyro_range, spec.gyro_resolution);

  auto sensor_pos = [&](std::size_t i) {
    const SegmentPose& p = traj.pose(i, mount.segment);
    return p.position + rotate(p.orientation, mount.offset);
  };
  auto sensor_rot = [&](std::size_t i) {
    return traj.pose(i, mount.segment).orientation * mount.rotation;
  };

  ImuSamples out;
  out.rate_hz = spec.rate_hz;
  const std::size_t n_out = n / ratio;
  out.accel.reserve(n_out);
  out.gyro.reserve(n_out);

  Vec3 sum_f{0, 0, 0};
  Vec3 sum_w{0, 0, 0};
  std::size_t in_block = 0;
  for (std::size_t i = 0; i < n_out * ratio; ++i) {
    // Central differences; the first and last frames reuse their neighbour's value.
    const std::size_t c = std::clamp<std::size_t>(i, 1, n - 2);
    const Vec3 a_world = (sensor_pos(c + 1) - 2.0 * sensor_pos(c) + sensor_pos(c - 1)) / (dt * dt);
    const Quat r = sensor_rot(c);
    sum_f += rotate_inverse(r, a_world - g_world);
    sum_w += angular_rate(sensor_rot(c - 1), sensor_rot(c + 1), 2.0 * dt);
    if (++in_block == ratio) {
      const double k = 1.0 / static_cast<double>(ratio);
      out.accel.push_back(acc.apply(sum_f * k, rng_acc_noise));
      out.gyro.push_back(gyr.apply(sum_w * k, rng_gyr_noise));
      sum_f = {0, 0, 0};
      sum_w = {0, 0, 0};
      in_block = 0;
    }
  }
  return out;
}

SensorMount jitter_mount(const SensorMount& mount, double position_sigma_m, double angle_sigma_deg,
                         Rng& rng) {
  SensorMount m = mount;
  if (position_sigma_m > 0.0) {
    m.offset += normal_vec(rng, position_sigma_m);
  }
  if (angle_sigma_deg > 0.0) {
    m.rotation = m.rotation * small_rotation(normal_vec(rng, deg2rad(angle_sigma_deg)));
  }
  return m;
}

}  // namespace locomora
