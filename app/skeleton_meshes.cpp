// SPDX-License-Identifier: MIT
#include "skeleton_meshes.hpp"

#include <QByteArray>
#include <QFile>
#include <QString>
#include <cstddef>
#include <exception>
#include <string>

namespace locomora::gui {

std::shared_ptr<const SkeletonMeshes> load_skeleton_meshes(QString* error) {
  auto meshes = std::make_shared<SkeletonMeshes>();
  for (std::size_t i = 0; i < kNumSegments; ++i) {
    const std::string name(segment_name(static_cast<Segment>(i)));
    const QString path =
        QStringLiteral(":/skeleton/") + QString::fromStdString(name) + QStringLiteral(".stl");
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
      if (error != nullptr) {
        *error = QStringLiteral("cannot open ") + path;
      }
      return nullptr;
    }
    const QByteArray data = file.readAll();
    try {
      (*meshes)[i] = parse_binary_stl(data.constData(), static_cast<std::size_t>(data.size()));
    } catch (const std::exception& e) {
      if (error != nullptr) {
        *error = path + QStringLiteral(": ") + QString::fromUtf8(e.what());
      }
      return nullptr;
    }
  }
  return meshes;
}

}  // namespace locomora::gui
