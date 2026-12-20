// SPDX-License-Identifier: Apache-2.0
#include "locomora/backend.hpp"

#include <utility>

namespace locomora {

BackendRegistry& BackendRegistry::instance() {
  static BackendRegistry registry;
  return registry;
}

bool BackendRegistry::add(std::string id, Factory factory) {
  if (id.empty() || !factory) {
    return false;
  }
  return factories_.emplace(std::move(id), std::move(factory)).second;
}

std::vector<std::string> BackendRegistry::ids() const {
  std::vector<std::string> out;
  out.reserve(factories_.size());
  for (const auto& entry : factories_) {
    out.push_back(entry.first);  // std::map keeps keys sorted
  }
  return out;
}

std::unique_ptr<MotionBackend> BackendRegistry::create(std::string_view id) const {
  const auto it = factories_.find(id);
  if (it == factories_.end()) {
    return nullptr;
  }
  return it->second();
}

void BackendRegistry::clear() noexcept { factories_.clear(); }

}  // namespace locomora
