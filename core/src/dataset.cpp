// SPDX-License-Identifier: Apache-2.0
#include "locomora/dataset.hpp"

#include <cstddef>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <functional>
#include <nlohmann/json.hpp>
#include <stdexcept>
#include <string>
#include <system_error>

#include "locomora/version.hpp"

namespace locomora {
namespace {

using ojson = nlohmann::ordered_json;
namespace fs = std::filesystem;

void write_text(const fs::path& path, const std::string& text) {
  std::ofstream f(path, std::ios::binary);
  if (!f) throw std::runtime_error("cannot open for writing: " + path.string());
  f << text;
  if (!f) throw std::runtime_error("write failed: " + path.string());
}

void write_csv(const fs::path& path, const ImuSamples& s) {
  std::ofstream f(path, std::ios::binary);
  if (!f) throw std::runtime_error("cannot open for writing: " + path.string());
  f << "t_s,ax_mps2,ay_mps2,az_mps2,gx_rads,gy_rads,gz_rads\n";
  char line[256];
  for (std::size_t i = 0; i < s.size(); ++i) {
    const int len = std::snprintf(line, sizeof line, "%.6f,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g\n",
                                  static_cast<double>(i) / s.rate_hz, s.accel[i].x, s.accel[i].y,
                                  s.accel[i].z, s.gyro[i].x, s.gyro[i].y, s.gyro[i].z);
    if (len <= 0 || static_cast<std::size_t>(len) >= sizeof line) {
      throw std::runtime_error("formatting failed: " + path.string());
    }
    f.write(line, len);
  }
  f.close();
  if (!f) throw std::runtime_error("write failed: " + path.string());
}

}  // namespace

std::string walk_stem(int index) {
  char buf[32];
  std::snprintf(buf, sizeof buf, "walk_%04d", index);
  return buf;
}

void write_walk(const fs::path& dir, const WalkRecording& rec) {
  const std::string stem = walk_stem(rec.index);
  const WalkDiagnostics& d = rec.diagnostics;
  ojson j;
  j["walk"] = rec.index;
  j["diagnostics"] = {{"stride_time_mean_s", d.stride_time_mean_s},
                      {"stride_time_cv", d.stride_time_cv},
                      {"stride_count", d.stride_count},
                      {"mean_speed_mps", d.mean_speed_mps},
                      {"contact_slip_speed_mps", d.contact_slip_speed_mps},
                      {"pelvis_vertical_range_m", d.pelvis_vertical_range_m},
                      {"min_swing_clearance_m", d.min_swing_clearance_m},
                      {"ik_clamped_fraction", d.ik_clamped_fraction}};
  ojson sensors = ojson::array();
  for (const SensorRecording& s : rec.sensors) {
    const std::string file = stem + "_" + s.mount.name + ".csv";
    write_csv(dir / file, s.imu);
    sensors.push_back(
        {{"name", s.mount.name},
         {"segment", std::string(segment_name(s.mount.segment))},
         {"offset_m", ojson::array({s.mount.offset.x, s.mount.offset.y, s.mount.offset.z})},
         {"rotation_wxyz", ojson::array({s.mount.rotation.w, s.mount.rotation.x, s.mount.rotation.y,
                                         s.mount.rotation.z})},
         {"rate_hz", s.imu.rate_hz},
         {"samples", s.imu.size()},
         {"file", file}});
  }
  j["sensors"] = sensors;
  write_text(dir / (stem + ".json"), j.dump(2) + "\n");
}

void write_manifest(const fs::path& dir, const SimulationConfig& cfg) {
  ojson j;
  j["format_version"] = kDatasetFormatVersion;
  j["locomora_version"] = std::string(kVersion);
  j["synthetic"] = true;
  j["walks"] = cfg.walks;
  j["config"] = ojson::parse(config_to_json(cfg));
  ojson files = ojson::array();
  for (int i = 0; i < cfg.walks; ++i) files.push_back(walk_stem(i) + ".json");
  j["walk_files"] = files;
  write_text(dir / "manifest.json", j.dump(2) + "\n");
}

void run_to_directory(const SimulationConfig& cfg, const fs::path& dir, bool overwrite,
                      const std::function<void(int)>& progress) {
  std::error_code ec;
  if (!overwrite && fs::exists(dir / "manifest.json", ec)) {
    throw std::runtime_error("output directory already holds a dataset (manifest.json): " +
                             dir.string());
  }
  fs::create_directories(dir, ec);
  if (ec) throw std::runtime_error("cannot create directory " + dir.string() + ": " + ec.message());
  for (int i = 0; i < cfg.walks; ++i) {
    write_walk(dir, simulate_walk(cfg, i));
    if (progress) progress(i + 1);
  }
  write_manifest(dir, cfg);  // written last: its presence marks a complete dataset
}

}  // namespace locomora
