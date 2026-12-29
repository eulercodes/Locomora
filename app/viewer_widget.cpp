// SPDX-License-Identifier: MIT
#include "viewer_widget.hpp"

#include <QColor>
#include <QFont>
#include <QFontMetricsF>
#include <QMouseEvent>
#include <QPainter>
#include <QPalette>
#include <QPen>
#include <QString>
#include <QWheelEvent>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <utility>
#include <vector>

namespace locomora::gui {

namespace {

constexpr double kLimbThicknessM = 0.045;

QPointF to_qpoint(const ScreenPoint& p) { return {p.x, p.y}; }

}  // namespace

ViewerWidget::ViewerWidget(QWidget* parent) : QWidget(parent) {
  setMinimumSize(320, 240);
  setMouseTracking(false);
  setCursor(Qt::OpenHandCursor);
}

void ViewerWidget::set_playback(std::shared_ptr<const Playback> playback) {
  playback_ = std::move(playback);
  update();
}

void ViewerWidget::set_time(double t_s) {
  time_s_ = t_s;
  update();
}

void ViewerWidget::set_meshes(std::shared_ptr<const SkeletonMeshes> meshes) {
  meshes_ = std::move(meshes);
  update();
}

void ViewerWidget::set_mesh_visible(bool visible) {
  mesh_visible_ = visible;
  update();
}

void ViewerWidget::paintEvent(QPaintEvent* /*event*/) {
  QPainter painter(this);
  painter.setRenderHint(QPainter::Antialiasing, true);
  painter.fillRect(rect(), palette().color(QPalette::Base));

  const double w = width();
  const double h = height();

  if (!playback_ || playback_->trajectory().size() == 0) {
    painter.setPen(palette().color(QPalette::Text));
    painter.drawText(rect(), Qt::AlignCenter, tr("No walk loaded"));
    return;
  }

  const Frame& frame = playback_->trajectory().frames[playback_->frame_at(time_s_)];

  // Follow the pelvis along the walking direction so the figure stays in view.
  Camera cam = camera_;
  const Vec3 pelvis = frame[static_cast<std::size_t>(Segment::Pelvis)].position;
  cam.target = {pelvis.x, pelvis.y, 0.5 * playback_->body.height};

  // Ground grid, 0.5 m cells, snapped to the world so it appears to move under the figure.
  QPen grid_pen(palette().color(QPalette::Mid));
  grid_pen.setWidthF(1.0);
  painter.setPen(grid_pen);
  const double step = 0.5;
  const double x0 = std::floor(cam.target.x / step) * step;
  const double half = 4.0;
  const double y_half = 2.0;
  for (double x = x0 - half; x <= x0 + half + 1e-9; x += step) {
    const ScreenPoint a = project(cam, {x, -y_half, 0.0}, w, h);
    const ScreenPoint b = project(cam, {x, y_half, 0.0}, w, h);
    if (a.visible && b.visible) {
      painter.drawLine(to_qpoint(a), to_qpoint(b));
    }
  }
  for (double y = -y_half; y <= y_half + 1e-9; y += step) {
    const ScreenPoint a = project(cam, {x0 - half, y, 0.0}, w, h);
    const ScreenPoint b = project(cam, {x0 + half, y, 0.0}, w, h);
    if (a.visible && b.visible) {
      painter.drawLine(to_qpoint(a), to_qpoint(b));
    }
  }

  const bool use_meshes = mesh_visible_ && meshes_ != nullptr;
  if (use_meshes) {
    draw_meshes(painter, cam, frame, w, h);
  } else {
    draw_stick_figure(painter, cam, frame, w, h);
  }

  // Sensors.
  painter.setRenderHint(QPainter::Antialiasing, true);
  QFont label_font = painter.font();
  label_font.setPointSizeF(std::max(8.0, label_font.pointSizeF() - 1.0));
  painter.setFont(label_font);
  struct Marker {
    ScreenPoint p;
    QString name;
  };
  std::vector<Marker> markers;
  for (const SensorRecording& sensor : playback_->replay.recording.sensors) {
    const ScreenPoint p = project(cam, sensor_position(frame, sensor.mount), w, h);
    if (p.visible) {
      markers.push_back({p, QString::fromStdString(sensor.mount.name)});
    }
  }
  for (const Marker& m : markers) {
    painter.setPen(QPen(QColor(255, 255, 255), 1.5));
    painter.setBrush(QColor(210, 40, 60));
    painter.drawEllipse(to_qpoint(m.p), 5.0, 5.0);
  }
  // Labels go to the right of the body, top to bottom, at least one text line apart, so close
  // sensors (neck and upper back) do not overprint each other.
  std::sort(markers.begin(), markers.end(),
            [](const Marker& l, const Marker& r) { return l.p.y < r.p.y; });
  const double line_height = QFontMetricsF(painter.font()).height();
  double next_free = -1e9;
  painter.setPen(palette().color(QPalette::Text));
  for (const Marker& m : markers) {
    const double y = std::max(m.p.y + 4.0, next_free);
    painter.drawText(QPointF(m.p.x + 16.0, y), m.name);
    next_free = y + line_height;
  }

  painter.setPen(palette().color(QPalette::PlaceholderText));
  painter.drawText(QPointF(10.0, h - 10.0),
                   use_meshes
                       ? tr("Drag to rotate, wheel to zoom. Left leg blue, right leg orange.")
                       : tr("Drag to rotate, wheel to zoom. Stick figure: left leg blue, "
                            "right leg orange."));
}

void ViewerWidget::draw_stick_figure(QPainter& painter, const Camera& cam, const Frame& frame,
                                     double w, double h) const {
  const double focal = 0.5 * h / std::tan(0.5 * deg2rad(cam.fov_deg));

  // Far bones first so near limbs cover far ones.
  std::vector<Bone> bones = skeleton_bones(frame, playback_->body);
  const auto mid_depth = [&](const Bone& b) {
    return 0.5 * (project(cam, b.a, w, h).depth + project(cam, b.b, w, h).depth);
  };
  std::sort(bones.begin(), bones.end(),
            [&](const Bone& l, const Bone& r) { return mid_depth(l) > mid_depth(r); });

  const QColor left_color(40, 120, 220);
  const QColor right_color(230, 120, 30);
  const QColor body_color = palette().color(QPalette::Text);
  for (const Bone& bone : bones) {
    const ScreenPoint a = project(cam, bone.a, w, h);
    const ScreenPoint b = project(cam, bone.b, w, h);
    if (!a.visible || !b.visible) {
      continue;
    }
    QColor color = body_color;
    if (is_left(bone.segment)) {
      color = left_color;
    } else if (is_right(bone.segment)) {
      color = right_color;
    }
    const double depth = 0.5 * (a.depth + b.depth);
    const double px = std::clamp(kLimbThicknessM * focal / depth, 2.0, 16.0);
    painter.setPen(QPen(color, px, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    painter.drawLine(to_qpoint(a), to_qpoint(b));
  }
}

void ViewerWidget::draw_meshes(QPainter& painter, const Camera& cam, const Frame& frame, double w,
                               double h) const {
  const double scale = playback_->body.height / kMeshFitHeightM;
  std::vector<ShadedTriangle> triangles;
  for (std::size_t i = 0; i < kNumSegments; ++i) {
    project_mesh((*meshes_)[i], frame[i], scale, static_cast<Segment>(i), cam, w, h, triangles);
  }
  sort_far_to_near(triangles);

  // Left and right legs are tinted so asymmetries are easy to see; the rest is bone coloured.
  const std::array<int, 3> left_base{150, 185, 235};
  const std::array<int, 3> right_base{240, 185, 140};
  const std::array<int, 3> bone_base{225, 220, 205};

  // Antialiased edges would show seams between neighbouring triangles, and are slow.
  painter.setRenderHint(QPainter::Antialiasing, false);
  for (const ShadedTriangle& t : triangles) {
    const std::array<int, 3>& base =
        is_left(t.segment) ? left_base : (is_right(t.segment) ? right_base : bone_base);
    const QColor color(static_cast<int>(base[0] * t.shade), static_cast<int>(base[1] * t.shade),
                       static_cast<int>(base[2] * t.shade));
    painter.setBrush(color);
    painter.setPen(QPen(color, 0.6));  // same colour as the fill: hides hairline gaps
    const QPointF points[3] = {{t.x[0], t.y[0]}, {t.x[1], t.y[1]}, {t.x[2], t.y[2]}};
    painter.drawPolygon(points, 3);
  }
}

void ViewerWidget::mousePressEvent(QMouseEvent* event) {
  last_mouse_ = event->position();
  setCursor(Qt::ClosedHandCursor);
}

void ViewerWidget::mouseMoveEvent(QMouseEvent* event) {
  if (!(event->buttons() & Qt::LeftButton)) {
    return;
  }
  const QPointF pos = event->position();
  const QPointF d = pos - last_mouse_;
  last_mouse_ = pos;
  camera_.orbit(-0.5 * d.x(), 0.5 * d.y());
  update();
}

void ViewerWidget::wheelEvent(QWheelEvent* event) {
  const double notches = event->angleDelta().y() / 120.0;
  camera_.zoom(std::pow(0.9, notches));
  update();
  event->accept();
}

}  // namespace locomora::gui
