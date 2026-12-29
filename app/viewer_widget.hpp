// SPDX-License-Identifier: MIT
#pragma once

#include <QPointF>
class QPainter;
#include <QWidget>
#include <memory>

#include "locomora/mesh.hpp"
#include "locomora/scene.hpp"
#include "playback.hpp"

namespace locomora::gui {

/// Draws the skeleton as a 3D stick figure with an orbit camera, using plain QPainter
/// (no OpenGL, so it works everywhere Qt Widgets does). Left leg blue, right leg orange,
/// sensors as red dots. Drag to orbit, wheel to zoom.
class ViewerWidget : public QWidget {
  Q_OBJECT

 public:
  explicit ViewerWidget(QWidget* parent = nullptr);

  void set_playback(std::shared_ptr<const Playback> playback);
  void set_time(double t_s);
  /// Skeleton meshes to draw instead of the stick figure (null: stick figure only).
  void set_meshes(std::shared_ptr<const SkeletonMeshes> meshes);
  void set_mesh_visible(bool visible);

  [[nodiscard]] QSize sizeHint() const override { return {720, 420}; }

 protected:
  void paintEvent(QPaintEvent* event) override;
  void mousePressEvent(QMouseEvent* event) override;
  void mouseMoveEvent(QMouseEvent* event) override;
  void wheelEvent(QWheelEvent* event) override;

 private:
  void draw_stick_figure(QPainter& painter, const Camera& cam, const Frame& frame, double w,
                         double h) const;
  void draw_meshes(QPainter& painter, const Camera& cam, const Frame& frame, double w,
                   double h) const;

  std::shared_ptr<const Playback> playback_;
  std::shared_ptr<const SkeletonMeshes> meshes_;
  bool mesh_visible_ = true;
  double time_s_ = 0.0;
  Camera camera_;
  QPointF last_mouse_;
};

}  // namespace locomora::gui
