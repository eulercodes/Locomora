// SPDX-License-Identifier: Apache-2.0
#include "locomora/simulation.hpp"

#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <utility>

#include "locomora/backend.hpp"

namespace locomora {

WalkRecording simulate_walk(const SimulationConfig& cfg, int walk_index) {
  if (walk_index < 0 || walk_index >= cfg.walks) {
    throw std::out_of_range("simulate_walk: walk index out of range");
  }
  const auto backend = BackendRegistry::instance().create(cfg.backend);
  if (!backend) {
    throw ConfigError("backend: unknown backend '" + cfg.backend + "'");
  }

  const Rng walk_rng = Rng(cfg.seed).split(static_cast<std::uint64_t>(walk_index));
  const GeneratedWalk motion = backend->generate(cfg.request, walk_rng.split(1));

  WalkRecording rec;
  rec.index = walk_index;
  rec.diagnostics = motion.diagnostics;
  Rng jitter_rng = walk_rng.split(2);
  for (std::size_t k = 0; k < cfg.sensors.size(); ++k) {
    SensorRecording s;
    s.mount = jitter_mount(to_mount(cfg.sensors[k]), cfg.mount_position_sigma_m,
                           cfg.mount_angle_sigma_deg, jitter_rng);
    s.imu = simulate_imu(motion.trajectory, s.mount, cfg.imu, walk_rng.split(100 + k));
    rec.sensors.push_back(std::move(s));
  }
  return rec;
}

}  // namespace locomora
