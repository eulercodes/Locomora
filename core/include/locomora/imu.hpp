// SPDX-License-Identifier: Apache-2.0
#pragma once
/// @file imu.hpp
/// Virtual inertial measurement unit (accelerometer + gyroscope) attached to a body segment.
///
/// The true signals are derived from the segment trajectory:
///   specific force  f = R_s^T (a_world - g),  g = (0, 0, -9.80665)   (reads +g "up" at rest)
///   angular rate    w = body-frame rate of the sensor, from central quaternion differences
/// where the sensor point is p_s = p_segment + R_segment * offset and R_s = R_segment * R_mount.
/// Both are computed at the (high) simulation rate, averaged over each IMU sample period
/// (boxcar, like an anti-alias filter), and then corrupted by a simple error model.

#include <cstddef>
#include <string>
#include <vector>

#include "locomora/math.hpp"
#include "locomora/rng.hpp"
#include "locomora/skeleton.hpp"
#include "locomora/trajectory.hpp"

namespace locomora {

/// Where and how a sensor is attached.
struct SensorMount {
  std::string name;
  Segment segment = Segment::Trunk;
  Vec3 offset{0, 0, 0};       ///< position in the segment frame, metres
  Quat rotation{1, 0, 0, 0};  ///< sensor frame relative to the segment frame
};

/// Sensor characteristics. Zero noise/bias/error terms and zero range/resolution give an ideal
/// sensor; the defaults describe a generic consumer-grade MEMS IMU (not a specific part).
struct ImuSpec {
  double rate_hz = 100.0;
  double accel_noise_density = 1.5e-3;                  ///< m/s^2 / sqrt(Hz)
  double gyro_noise_density = 1.7e-4;                   ///< rad/s / sqrt(Hz)
  double accel_bias_sigma = 0.02;                       ///< per-run constant bias (std), m/s^2
  double gyro_bias_sigma = 0.003;                       ///< rad/s
  double accel_bias_walk = 1e-4;                        ///< m/s^2 / sqrt(s)
  double gyro_bias_walk = 1e-5;                         ///< rad/s / sqrt(s)
  double scale_factor_sigma = 0.002;                    ///< per-axis relative gain error (std)
  double misalignment_sigma_deg = 0.2;                  ///< per-axis rotation error (std)
  double accel_range = 16.0 * kGravity;                 ///< saturation (+-), m/s^2; 0 = unlimited
  double gyro_range = deg2rad(2000.0);                  ///< saturation (+-), rad/s; 0 = unlimited
  double accel_resolution = 16.0 * kGravity / 32768.0;  ///< quantization step; 0 = none
  double gyro_resolution = deg2rad(2000.0) / 32768.0;   ///< quantization step; 0 = none

  /// A noise-free sensor with unlimited range and no quantization.
  static ImuSpec ideal(double rate_hz);
};

struct ImuSamples {
  double rate_hz = 0.0;
  std::vector<Vec3> accel;  ///< specific force, sensor frame, m/s^2
  std::vector<Vec3> gyro;   ///< angular rate, sensor frame, rad/s
  [[nodiscard]] std::size_t size() const noexcept { return accel.size(); }
};

/// Simulate one sensor over a trajectory. The simulation rate must be an integer multiple of
/// the IMU rate and the trajectory needs at least 3 frames. Throws std::invalid_argument
/// otherwise. All randomness comes from `rng`.
[[nodiscard]] ImuSamples simulate_imu(const Trajectory& traj, const SensorMount& mount,
                                      const ImuSpec& spec, Rng rng);

/// Randomly perturb a mount (per-walk placement variability). Offsets and rotation angles are
/// drawn from zero-mean normal distributions with the given standard deviations.
[[nodiscard]] SensorMount jitter_mount(const SensorMount& mount, double position_sigma_m,
                                       double angle_sigma_deg, Rng& rng);

}  // namespace locomora
