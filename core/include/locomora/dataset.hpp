// SPDX-License-Identifier: Apache-2.0
#pragma once
/// @file dataset.hpp
/// Writes simulated walks to a directory (format version 1, see docs/DATA_FORMAT.md):
///   manifest.json                 config, version, list of walks
///   walk_0000.json                diagnostics and the sensor placements actually used
///   walk_0000_<sensor>.csv        t_s, ax, ay, az (m/s^2), gx, gy, gz (rad/s), sensor frame

#include <filesystem>
#include <functional>
#include <string>

#include "locomora/simulation.hpp"

namespace locomora {

inline constexpr int kDatasetFormatVersion = 1;

/// File name stem of a walk, for example "walk_0007".
[[nodiscard]] std::string walk_stem(int index);

void write_walk(const std::filesystem::path& dir, const WalkRecording& rec);
void write_manifest(const std::filesystem::path& dir, const SimulationConfig& cfg);

/// Simulate every walk of `cfg` and write the dataset. Refuses to overwrite an existing
/// manifest.json unless `overwrite` is set. `progress` (optional) gets the number of completed
/// walks. Throws std::runtime_error on I/O problems.
void run_to_directory(const SimulationConfig& cfg, const std::filesystem::path& dir,
                      bool overwrite = false, const std::function<void(int)>& progress = {});

}  // namespace locomora
