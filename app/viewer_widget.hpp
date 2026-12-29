// SPDX-License-Identifier: MIT
#pragma once

#include <QPointF>
#include <QWidget>
#include <memory>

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

  [[nodiscard]] QSize sizeHint() const override { return {720, 420}; }

 protected:
  void paintEvent(QPaintEvent* event) override;
  void mousePressEvent(QMouseEvent* event) override;
  void mouseMoveEvent(QMouseEvent* event) override;
  void wheelEvent(QWheelEvent* event) override;

 private:
  std::shared_ptr<const Playback> playback_;
  double time_s_ = 0.0;
  Camera camera_;
  QPointF last_mouse_;
};

}  // namespace locomora::gui
