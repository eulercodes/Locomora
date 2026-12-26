// SPDX-License-Identifier: Apache-2.0
#include <cmath>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <string>

#include "doctest.h"
#include "locomora/dataset.hpp"
#include "locomora/simulation.hpp"
#include "locomora/version.hpp"

using namespace locomora;
namespace fs = std::filesystem;

namespace {

SimulationConfig small_config() {
  SimulationConfig c = default_config();
  c.seed = 77;
  c.walks = 3;
  c.request.duration_s = 6.0;
  return c;
}

std::string slurp(const fs::path& p) {
  std::ifstream f(p, std::ios::binary);
  std::stringstream ss;
  ss << f.rdbuf();
  return ss.str();
}

struct TempDir {
  fs::path path;
  explicit TempDir(const std::string& name)
      : path(fs::temp_directory_path() / ("locomora_test_" + name)) {
    fs::remove_all(path);
  }
  ~TempDir() { fs::remove_all(path); }
};

}  // namespace

TEST_CASE("a walk reproduces exactly from the same config and index") {
  const SimulationConfig c = small_config();
  const WalkRecording a = simulate_walk(c, 1);
  const WalkRecording b = simulate_walk(c, 1);
  REQUIRE(a.sensors.size() == 4U);
  for (std::size_t s = 0; s < a.sensors.size(); ++s) {
    REQUIRE(a.sensors[s].imu.size() == 600U);
    bool same = true;
    for (std::size_t i = 0; i < a.sensors[s].imu.size(); ++i) {
      const Vec3 p = a.sensors[s].imu.accel[i];
      const Vec3 q = b.sensors[s].imu.accel[i];
      same = same && p.x == q.x && p.y == q.y && p.z == q.z;
    }
    CHECK(same);
  }
}

TEST_CASE("walks are independent of how many walks are requested") {
  SimulationConfig c = small_config();
  const WalkRecording a = simulate_walk(c, 2);
  c.walks = 10;
  const WalkRecording b = simulate_walk(c, 2);
  CHECK(a.sensors[0].imu.accel[100].x == b.sensors[0].imu.accel[100].x);
  CHECK(a.diagnostics.stride_time_mean_s == b.diagnostics.stride_time_mean_s);
}

TEST_CASE("different walks and different seeds differ") {
  SimulationConfig c = small_config();
  const WalkRecording w0 = simulate_walk(c, 0);
  const WalkRecording w1 = simulate_walk(c, 1);
  CHECK(w0.sensors[0].imu.accel[100].x != w1.sensors[0].imu.accel[100].x);
  c.seed = 78;
  CHECK(simulate_walk(c, 0).sensors[0].imu.accel[100].x != w0.sensors[0].imu.accel[100].x);
}

TEST_CASE("sensor mounts are jittered per walk, and not at all when sigma is zero") {
  SimulationConfig c = small_config();
  const WalkRecording w0 = simulate_walk(c, 0);
  const WalkRecording w1 = simulate_walk(c, 1);
  CHECK(w0.sensors[0].mount.offset.x != w1.sensors[0].mount.offset.x);
  c.mount_position_sigma_m = 0.0;
  c.mount_angle_sigma_deg = 0.0;
  const WalkRecording w = simulate_walk(c, 0);
  CHECK(w.sensors[0].mount.offset.x == doctest::Approx(c.sensors[0].offset_m.x));
}

TEST_CASE("trunk acceleration has a plausible gait signature") {
  SimulationConfig c = small_config();
  c.imu = ImuSpec::ideal(100.0);
  c.mount_position_sigma_m = 0.0;
  c.mount_angle_sigma_deg = 0.0;
  c.request.walk.stride_time_cv = 0.0;
  c.request.duration_s = 20.0;
  const WalkRecording w = simulate_walk(c, 0);
  const auto& az = w.sensors[0].imu.accel;  // sternum
  double mean = 0.0;
  for (const Vec3& a : az) mean += a.z;
  mean /= static_cast<double>(az.size());
  double rms = 0.0;
  for (const Vec3& a : az) rms += (a.z - mean) * (a.z - mean);
  rms = std::sqrt(rms / static_cast<double>(az.size()));
  CHECK(mean == doctest::Approx(kGravity).epsilon(0.02));
  CHECK(rms > 0.3);
  CHECK(rms < 8.0);

  // The vertical acceleration repeats twice per stride: its strongest low-frequency component
  // must be near 2 / stride_time.
  const double f_stride = 1.0 / w.diagnostics.stride_time_mean_s;
  double best_power = 0.0;
  double best_f = 0.0;
  for (double f = 0.5; f <= 4.0; f += 0.01) {
    double re = 0.0;
    double im = 0.0;
    for (std::size_t i = 0; i < az.size(); ++i) {
      const double ph = 2.0 * kPi * f * static_cast<double>(i) / 100.0;
      re += (az[i].z - mean) * std::cos(ph);
      im += (az[i].z - mean) * std::sin(ph);
    }
    if (re * re + im * im > best_power) {
      best_power = re * re + im * im;
      best_f = f;
    }
  }
  CHECK(best_f == doctest::Approx(2.0 * f_stride).epsilon(0.05));
}

TEST_CASE("out-of-range walk index and unknown backend are rejected") {
  SimulationConfig c = small_config();
  CHECK_THROWS_AS((void)simulate_walk(c, 3), std::out_of_range);
  c.backend = "nope";
  CHECK_THROWS_AS((void)simulate_walk(c, 0), ConfigError);
}

TEST_CASE("the dataset writer produces the documented files") {
  TempDir dir("dataset");
  SimulationConfig c = small_config();
  c.walks = 2;
  run_to_directory(c, dir.path);
  CHECK(fs::exists(dir.path / "manifest.json"));
  CHECK(fs::exists(dir.path / "walk_0000.json"));
  CHECK(fs::exists(dir.path / "walk_0001_lower_back.csv"));

  const std::string csv = slurp(dir.path / "walk_0000_sternum.csv");
  CHECK(csv.rfind("t_s,ax_mps2,ay_mps2,az_mps2,gx_rads,gy_rads,gz_rads\n", 0) == 0);
  std::size_t lines = 0;
  for (const char ch : csv) lines += (ch == '\n');
  CHECK(lines == 601U);  // header + 600 samples

  const std::string manifest = slurp(dir.path / "manifest.json");
  CHECK(manifest.find("\"synthetic\": true") != std::string::npos);
  CHECK(manifest.find(std::string(kVersion)) != std::string::npos);

  // Same config, second directory: byte-identical files.
  TempDir dir2("dataset2");
  run_to_directory(c, dir2.path);
  CHECK(slurp(dir.path / "walk_0001_neck_back.csv") ==
        slurp(dir2.path / "walk_0001_neck_back.csv"));
  CHECK(slurp(dir.path / "manifest.json") == slurp(dir2.path / "manifest.json"));
}

TEST_CASE("an existing dataset is not overwritten without permission") {
  TempDir dir("overwrite");
  SimulationConfig c = small_config();
  c.walks = 1;
  run_to_directory(c, dir.path);
  CHECK_THROWS_AS(run_to_directory(c, dir.path), std::runtime_error);
  CHECK_NOTHROW(run_to_directory(c, dir.path, true));
}
