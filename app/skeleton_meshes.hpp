// SPDX-License-Identifier: MIT
#pragma once

#include <QString>
#include <memory>

#include "locomora/mesh.hpp"

namespace locomora::gui {

/// Loads the low-poly skeleton meshes embedded in the executable (Qt resources). Returns null
/// and fills `error` if any is missing or malformed.
std::shared_ptr<const SkeletonMeshes> load_skeleton_meshes(QString* error);

}  // namespace locomora::gui
