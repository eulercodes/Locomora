// SPDX-License-Identifier: Apache-2.0
#include "locomora/config.hpp"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <nlohmann/json.hpp>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "locomora/skeleton.hpp"

namespace locomora {
namespace {

using json = nlohmann::json;
using ojson = nlohmann::ordered_json;

// Reads the keys of one JSON object and rejects any key that was not asked for.
class Reader {
 public:
  Reader(const json& value, std::string path) : obj_(value), path_(std::move(path)) {
    if (!value.is_object()) {
      throw ConfigError(label() + ": expected an object");
    }
  }

  void number(const char* key, double& out) {
    if (const json* v = find(key)) {
      if (!v->is_number()) fail(key, "expected a number");
      out = v->get<double>();
    }
  }
  void integer(const char* key, std::int64_t& out) {
    if (const json* v = find(key)) {
      if (!v->is_number_integer()) fail(key, "expected an integer");
      out = v->get<std::int64_t>();
    }
  }
  void unsigned_integer(const char* key, std::uint64_t& out) {
    if (const json* v = find(key)) {
      if (!v->is_number_unsigned()) fail(key, "expected a non-negative integer");
      out = v->get<std::uint64_t>();
    }
  }
  void text(const char* key, std::string& out) {
    if (const json* v = find(key)) {
      if (!v->is_string()) fail(key, "expected a string");
      out = v->get<std::string>();
    }
  }
  void vec3(const char* key, Vec3& out) {
    if (const json* v = find(key)) {
      if (!v->is_array() || v->size() != 3) fail(key, "expected an array of 3 numbers");
      for (const json& e : *v) {
        if (!e.is_number()) fail(key, "expected an array of 3 numbers");
      }
      out = {(*v)[0].get<double>(), (*v)[1].get<double>(), (*v)[2].get<double>()};
    }
  }
  // Returns the child value (or nullptr) and marks the key as known.
  const json* child(const char* key) { return find(key); }

  [[nodiscard]] std::string sub(const char* key) const {
    return path_.empty() ? key : path_ + "." + key;
  }

  void finish() const {
    for (const auto& [key, value] : obj_.items()) {
      (void)value;
      if (!known_.count(key)) {
        throw ConfigError(sub(key.c_str()) + ": unknown key");
      }
    }
  }

 private:
  const json* find(const char* key) {
    known_.insert(key);
    const auto it = obj_.find(key);
    return it == obj_.end() ? nullptr : &*it;
  }
  [[noreturn]] void fail(const char* key, const char* what) const {
    throw ConfigError(sub(key) + ": " + what);
  }
  [[nodiscard]] std::string label() const { return path_.empty() ? "config" : path_; }

  const json& obj_;
  std::string path_;
  std::set<std::string> known_;
};

void require(bool ok, const std::string& message) {
  if (!ok) throw ConfigError(message);
}

bool valid_sensor_name(const std::string& n) {
  if (n.empty() || n.size() > 48) return false;
  for (const char c : n) {
    const bool ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
                    c == '_' || c == '-';
    if (!ok) return false;
  }
  return true;
}

SensorConfig parse_sensor(const json& v, const std::string& path) {
  Reader r(v, path);
  SensorConfig s;
  r.text("name", s.name);
  std::string seg = "trunk";
  r.text("segment", seg);
  r.vec3("offset_m", s.offset_m);
  r.vec3("rotation_ypr_deg", s.rotation_ypr_deg);
  r.finish();
  require(valid_sensor_name(s.name), path + ".name: use 1-48 letters, digits, '_' or '-'");
  require(segment_from_name(seg, s.segment), path + ".segment: unknown segment '" + seg + "'");
  return s;
}

void parse_side(const json& v, const std::string& path, SideImpairment& s) {
  Reader r(v, path);
  r.number("swing_clearance_scale", s.swing_clearance_scale);
  r.finish();
}

void parse_imu(const json& v, ImuSpec& s) {
  Reader r(v, "imu");
  r.number("rate_hz", s.rate_hz);
  r.number("accel_noise_density", s.accel_noise_density);
  r.number("gyro_noise_density", s.gyro_noise_density);
  r.number("accel_bias_sigma", s.accel_bias_sigma);
  r.number("gyro_bias_sigma", s.gyro_bias_sigma);
  r.number("accel_bias_walk", s.accel_bias_walk);
  r.number("gyro_bias_walk", s.gyro_bias_walk);
  r.number("scale_factor_sigma", s.scale_factor_sigma);
  r.number("misalignment_sigma_deg", s.misalignment_sigma_deg);
  r.number("accel_range", s.accel_range);
  r.number("gyro_range", s.gyro_range);
  r.number("accel_resolution", s.accel_resolution);
  r.number("gyro_resolution", s.gyro_resolution);
  r.finish();
}

void validate(const SimulationConfig& c) {
  const ImuSpec& i = c.imu;
  require(c.walks >= 1 && c.walks <= 100000, "walks: must be in [1, 100000]");
  require(i.rate_hz >= 1.0 && i.rate_hz <= 2000.0, "imu.rate_hz: must be in [1, 2000]");
  for (const double v :
       {i.accel_noise_density, i.gyro_noise_density, i.accel_bias_sigma, i.gyro_bias_sigma,
        i.accel_bias_walk, i.gyro_bias_walk, i.scale_factor_sigma, i.misalignment_sigma_deg,
        i.accel_range, i.gyro_range, i.accel_resolution, i.gyro_resolution,
        c.mount_position_sigma_m, c.mount_angle_sigma_deg}) {
    require(std::isfinite(v) && v >= 0.0,
            "imu / mount_jitter values must be finite and non-negative");
  }
  const double ratio = c.request.sim_rate_hz / i.rate_hz;
  require(ratio >= 1.0 && std::abs(ratio - std::round(ratio)) < 1e-6,
          "sim_rate_hz must be an integer multiple of imu.rate_hz");
  require(!c.sensors.empty(), "sensors: at least one sensor is required");
  std::set<std::string> names;
  for (const SensorConfig& s : c.sensors) {
    require(names.insert(s.name).second, "sensors: duplicate name '" + s.name + "'");
  }
  require(!c.backend.empty(), "backend: must not be empty");
}

}  // namespace

SensorMount to_mount(const SensorConfig& c) {
  SensorMount m;
  m.name = c.name;
  m.segment = c.segment;
  m.offset = c.offset_m;
  m.rotation = from_ypr(deg2rad(c.rotation_ypr_deg.x), deg2rad(c.rotation_ypr_deg.y),
                        deg2rad(c.rotation_ypr_deg.z));
  return m;
}

std::vector<SensorConfig> default_sensors(double height_m) {
  const BodyDimensions b = make_body(height_m);
  const double l = b.trunk_length;
  auto round_mm = [](double v) { return std::round(v * 1000.0) / 1000.0; };
  return {
      {"sternum", Segment::Trunk, {0.10, 0.0, round_mm(0.75 * l)}, {0, 0, 0}},
      {"neck_back", Segment::Trunk, {-0.06, 0.0, round_mm(1.0 * l)}, {0, 0, 0}},
      {"upper_back", Segment::Trunk, {-0.09, 0.0, round_mm(0.8 * l)}, {0, 0, 0}},
      {"lower_back", Segment::Pelvis, {-0.09, 0.0, 0.05}, {0, 0, 0}},
  };
}

SimulationConfig default_config() {
  SimulationConfig c;
  c.request.duration_s = 20.0;
  c.sensors = default_sensors(c.request.height_m);
  return c;
}

SimulationConfig parse_config(std::string_view text) {
  json doc;
  try {
    doc = json::parse(text);
  } catch (const json::parse_error& e) {
    throw ConfigError(std::string("invalid JSON: ") + e.what());
  }
  SimulationConfig c = default_config();
  bool sensors_given = false;

  Reader root(doc, "");
  root.unsigned_integer("seed", c.seed);
  root.text("backend", c.backend);
  std::int64_t walks = c.walks;
  root.integer("walks", walks);
  require(walks >= 1 && walks <= 100000, "walks: must be in [1, 100000]");
  c.walks = static_cast<int>(walks);
  root.number("sim_rate_hz", c.request.sim_rate_hz);

  if (const json* v = root.child("subject")) {
    Reader r(*v, "subject");
    r.number("height_m", c.request.height_m);
    r.finish();
  }
  if (const json* v = root.child("walk")) {
    Reader r(*v, "walk");
    r.number("duration_s", c.request.duration_s);
    r.number("speed_mps", c.request.walk.speed_mps);
    r.number("cadence_spm", c.request.walk.cadence_spm);
    r.number("stride_time_cv", c.request.walk.stride_time_cv);
    r.number("trunk_sway_scale", c.request.walk.trunk_sway_scale);
    r.finish();
  }
  if (const json* v = root.child("impairment")) {
    Reader r(*v, "impairment");
    r.number("step_time_asymmetry", c.request.impairment.step_time_asymmetry);
    r.number("step_length_asymmetry", c.request.impairment.step_length_asymmetry);
    r.number("leg_length_diff_m", c.request.impairment.leg_length_diff_m);
    if (const json* l = r.child("left"))
      parse_side(*l, "impairment.left", c.request.impairment.left);
    if (const json* rt = r.child("right"))
      parse_side(*rt, "impairment.right", c.request.impairment.right);
    r.finish();
  }
  if (const json* v = root.child("imu")) {
    parse_imu(*v, c.imu);
  }
  if (const json* v = root.child("mount_jitter")) {
    Reader r(*v, "mount_jitter");
    r.number("position_sigma_m", c.mount_position_sigma_m);
    r.number("angle_sigma_deg", c.mount_angle_sigma_deg);
    r.finish();
  }
  if (const json* v = root.child("sensors")) {
    if (!v->is_array()) throw ConfigError("sensors: expected an array");
    c.sensors.clear();
    for (std::size_t k = 0; k < v->size(); ++k) {
      c.sensors.push_back(parse_sensor((*v)[k], "sensors[" + std::to_string(k) + "]"));
    }
    sensors_given = true;
  }
  root.finish();
  if (!sensors_given) {
    c.sensors = default_sensors(c.request.height_m);
  }
  validate(c);
  return c;
}

std::string config_to_json(const SimulationConfig& c) {
  auto v3 = [](Vec3 v) { return ojson::array({v.x, v.y, v.z}); };
  ojson j;
  j["seed"] = c.seed;
  j["backend"] = c.backend;
  j["walks"] = c.walks;
  j["sim_rate_hz"] = c.request.sim_rate_hz;
  j["subject"] = {{"height_m", c.request.height_m}};
  j["walk"] = {{"duration_s", c.request.duration_s},
               {"speed_mps", c.request.walk.speed_mps},
               {"cadence_spm", c.request.walk.cadence_spm},
               {"stride_time_cv", c.request.walk.stride_time_cv},
               {"trunk_sway_scale", c.request.walk.trunk_sway_scale}};
  const Impairment& im = c.request.impairment;
  j["impairment"] = {{"step_time_asymmetry", im.step_time_asymmetry},
                     {"step_length_asymmetry", im.step_length_asymmetry},
                     {"leg_length_diff_m", im.leg_length_diff_m},
                     {"left", {{"swing_clearance_scale", im.left.swing_clearance_scale}}},
                     {"right", {{"swing_clearance_scale", im.right.swing_clearance_scale}}}};
  const ImuSpec& i = c.imu;
  j["imu"] = {{"rate_hz", i.rate_hz},
              {"accel_noise_density", i.accel_noise_density},
              {"gyro_noise_density", i.gyro_noise_density},
              {"accel_bias_sigma", i.accel_bias_sigma},
              {"gyro_bias_sigma", i.gyro_bias_sigma},
              {"accel_bias_walk", i.accel_bias_walk},
              {"gyro_bias_walk", i.gyro_bias_walk},
              {"scale_factor_sigma", i.scale_factor_sigma},
              {"misalignment_sigma_deg", i.misalignment_sigma_deg},
              {"accel_range", i.accel_range},
              {"gyro_range", i.gyro_range},
              {"accel_resolution", i.accel_resolution},
              {"gyro_resolution", i.gyro_resolution}};
  j["mount_jitter"] = {{"position_sigma_m", c.mount_position_sigma_m},
                       {"angle_sigma_deg", c.mount_angle_sigma_deg}};
  ojson sensors = ojson::array();
  for (const SensorConfig& s : c.sensors) {
    sensors.push_back({{"name", s.name},
                       {"segment", std::string(segment_name(s.segment))},
                       {"offset_m", v3(s.offset_m)},
                       {"rotation_ypr_deg", v3(s.rotation_ypr_deg)}});
  }
  j["sensors"] = sensors;
  return j.dump(2) + "\n";
}

}  // namespace locomora
