// SPDX-License-Identifier: Apache-2.0
#include <string>

#include "doctest.h"
#include "locomora/config.hpp"

using namespace locomora;

namespace {
std::string error_of(const std::string& json) {
  try {
    (void)parse_config(json);
  } catch (const ConfigError& e) {
    return e.what();
  }
  return "";
}
}  // namespace

TEST_CASE("an empty object gives the default config") {
  const SimulationConfig c = parse_config("{}");
  CHECK(c.seed == 1U);
  CHECK(c.walks == 1);
  CHECK(c.backend == "kinematic");
  REQUIRE(c.sensors.size() == 4U);
  CHECK(c.sensors[0].name == "sternum");
  CHECK(config_to_json(c) == config_to_json(default_config()));
}

TEST_CASE("serialization round trips") {
  SimulationConfig c = default_config();
  c.seed = 12345;
  c.walks = 7;
  c.request.walk.speed_mps = 0.9;
  c.request.impairment.step_length_asymmetry = 0.1;
  c.request.impairment.left.swing_clearance_scale = 0.4;
  c.imu.rate_hz = 50.0;
  c.sensors.push_back({"left_ankle", Segment::ShankLeft, {0, 0, 0.05}, {0, 10, 0}});
  const std::string text = config_to_json(c);
  const SimulationConfig d = parse_config(text);
  CHECK(config_to_json(d) == text);
  CHECK(d.seed == 12345U);
  CHECK(d.sensors.back().segment == Segment::ShankLeft);
}

TEST_CASE("values override defaults") {
  const SimulationConfig c = parse_config(R"({
    "seed": 9, "walks": 3,
    "subject": {"height_m": 1.6},
    "walk": {"speed_mps": 1.0, "duration_s": 5},
    "impairment": {"leg_length_diff_m": 0.02, "left": {"swing_clearance_scale": 0.5}},
    "imu": {"rate_hz": 200},
    "sensors": [{"name": "a", "segment": "pelvis", "offset_m": [0, 0, 0.1]}]
  })");
  CHECK(c.seed == 9U);
  CHECK(c.walks == 3);
  CHECK(c.request.height_m == doctest::Approx(1.6));
  CHECK(c.request.walk.speed_mps == doctest::Approx(1.0));
  CHECK(c.request.impairment.left.swing_clearance_scale == doctest::Approx(0.5));
  CHECK(c.imu.rate_hz == doctest::Approx(200.0));
  REQUIRE(c.sensors.size() == 1U);
  CHECK(c.sensors[0].segment == Segment::Pelvis);
}

TEST_CASE("errors name the offending key") {
  CHECK(error_of("{").find("invalid JSON") == 0);
  CHECK(error_of("[]").find("config: expected an object") == 0);
  CHECK(error_of(R"({"sed": 1})") == "sed: unknown key");
  CHECK(error_of(R"({"walk": {"speed": 1}})") == "walk.speed: unknown key");
  CHECK(error_of(R"({"walk": {"speed_mps": "fast"}})") == "walk.speed_mps: expected a number");
  CHECK(error_of(R"({"seed": -1})") == "seed: expected a non-negative integer");
  CHECK(error_of(R"({"walks": 0})") == "walks: must be in [1, 100000]");
  CHECK(error_of(R"({"imu": {"rate_hz": 300}})") ==
        "sim_rate_hz must be an integer multiple of imu.rate_hz");
  CHECK(error_of(R"({"sensors": []})") == "sensors: at least one sensor is required");
  CHECK(error_of(R"({"sensors": [{"name": "a b", "segment": "trunk"}]})") ==
        "sensors[0].name: use 1-48 letters, digits, '_' or '-'");
  CHECK(error_of(R"({"sensors": [{"name": "a", "segment": "hat"}]})") ==
        "sensors[0].segment: unknown segment 'hat'");
  CHECK(error_of(R"({"sensors": [{"name": "a", "offset_m": [1, 2]}]})") ==
        "sensors[0].offset_m: expected an array of 3 numbers");
  CHECK(error_of(R"({"sensors": [{"name": "a"}, {"name": "a"}]})") ==
        "sensors: duplicate name 'a'");
}

TEST_CASE("default sensors scale with height") {
  const auto a = default_sensors(1.5);
  const auto b = default_sensors(1.9);
  CHECK(b[0].offset_m.z > a[0].offset_m.z);
}
