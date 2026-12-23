// SPDX-License-Identifier: Apache-2.0
#pragma once
/// @file config.hpp
/// Simulation configuration: a plain struct plus strict JSON (de)serialization.
/// Unknown keys, wrong types and out-of-range values are rejected with a message that names
/// the offending key (for example "walk.speed_mps: expected a number").

#include <cstdint>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "locomora/imu.hpp"
#include "locomora/walk.hpp"

namespace locomora {

class ConfigError : public std::runtime_error {
 public:
  using std::runtime_error::runtime_error;
};

/// A sensor placement as written in a config file.
struct SensorConfig {
  std::string name;  ///< letters, digits, '_' and '-' only (it becomes part of a file name)
  Segment segment = Segment::Trunk;
  Vec3 offset_m{0, 0, 0};          ///< in the segment frame
  Vec3 rotation_ypr_deg{0, 0, 0};  ///< yaw, pitch, roll of the sensor relative to the segment
};

[[nodiscard]] SensorMount to_mount(const SensorConfig& c);

struct SimulationConfig {
  std::uint64_t seed = 1;
  std::string backend = "kinematic";
  int walks = 1;  ///< number of independent walks (each has its own random stream)
  WalkRequest request;
  std::vector<SensorConfig> sensors;
  ImuSpec imu;
  double mount_position_sigma_m = 0.01;  ///< per-walk placement jitter
  double mount_angle_sigma_deg = 2.0;
};

/// Sternum, upper back, neck and lower back, placed from the body proportions.
[[nodiscard]] std::vector<SensorConfig> default_sensors(double height_m);

[[nodiscard]] SimulationConfig default_config();

/// Parse and validate a JSON document. Missing keys keep their defaults. Throws ConfigError.
[[nodiscard]] SimulationConfig parse_config(std::string_view json_text);

/// Pretty-printed JSON that parse_config() accepts and turns back into the same config.
[[nodiscard]] std::string config_to_json(const SimulationConfig& cfg);

}  // namespace locomora
