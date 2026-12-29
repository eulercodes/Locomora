// SPDX-License-Identifier: MIT
#include "signal_plot.hpp"

#include <QPainter>
#include <QPalette>
#include <QPen>
#include <QPolygonF>
#include <QString>
#include <algorithm>
#include <array>
#include <cmath>
#include <utility>

namespace locomora::gui {

SignalPlot::SignalPlot(QWidget* parent) : QWidget(parent) { setMinimumHeight(110); }

void SignalPlot::set_playback(std::shared_ptr<const Playback> playback) {
  playback_ = std::move(playback);
  sensor_ = 0;
  update();
}

void SignalPlot::set_sensor(std::size_t index) {
  sensor_ = index;
  update();
}

void SignalPlot::set_time(double t_s) {
  time_s_ = t_s;
  update();
}

void SignalPlot::paintEvent(QPaintEvent* /*event*/) {
  QPainter painter(this);
  painter.setRenderHint(QPainter::Antialiasing, true);
  painter.fillRect(rect(), palette().color(QPalette::Base));
  const QColor text = palette().color(QPalette::Text);

  const bool have_data = playback_ && sensor_ < playback_->replay.recording.sensors.size() &&
                         playback_->replay.recording.sensors[sensor_].imu.size() > 1;
  if (!have_data) {
    painter.setPen(text);
    painter.drawText(rect(), Qt::AlignCenter, tr("No sensor data"));
    return;
  }

  const SensorRecording& sensor = playback_->replay.recording.sensors[sensor_];
  const ImuSamples& imu = sensor.imu;
  const double duration = static_cast<double>(imu.size() - 1) / imu.rate_hz;

  const int left = 48;
  const int right = 12;
  const int top = 22;
  const int bottom = 20;
  const QRectF plot(left, top, std::max(10, width() - left - right),
                    std::max(10, height() - top - bottom));

  double lo = 0.0;
  double hi = 0.0;
  for (const Vec3& a : imu.accel) {
    lo = std::min({lo, a.x, a.y, a.z});
    hi = std::max({hi, a.x, a.y, a.z});
  }
  const double pad = 0.05 * (hi - lo) + 1e-9;
  lo -= pad;
  hi += pad;
  const auto y_of = [&](double v) { return plot.bottom() - (v - lo) / (hi - lo) * plot.height(); };
  const auto x_of = [&](double t) { return plot.left() + t / duration * plot.width(); };

  // Frame, zero line and axis labels.
  painter.setPen(QPen(palette().color(QPalette::Mid), 1.0));
  painter.drawRect(plot);
  painter.drawLine(QPointF(plot.left(), y_of(0.0)), QPointF(plot.right(), y_of(0.0)));
  painter.setPen(text);
  painter.drawText(QPointF(4.0, plot.top() + 10.0), QString::number(hi, 'f', 0));
  painter.drawText(QPointF(4.0, plot.bottom()), QString::number(lo, 'f', 0));
  painter.drawText(QPointF(plot.left(), plot.bottom() + 15.0), QStringLiteral("0 s"));
  painter.drawText(QPointF(plot.right() - 40.0, plot.bottom() + 15.0),
                   QStringLiteral("%1 s").arg(duration, 0, 'f', 0));
  painter.drawText(QPointF(plot.left(), 14.0), tr("Accelerometer, sensor frame (m/s^2), sensor: %1")
                                                   .arg(QString::fromStdString(sensor.mount.name)));

  // Traces. Draw at most about two points per pixel.
  const std::size_t n = imu.size();
  const std::size_t stride =
      std::max<std::size_t>(1, n / static_cast<std::size_t>(std::max(1.0, 2.0 * plot.width())));
  const std::array<QColor, 3> colors{QColor(200, 60, 60), QColor(50, 150, 70),
                                     QColor(60, 100, 210)};
  for (int axis = 0; axis < 3; ++axis) {
    QPolygonF line;
    for (std::size_t i = 0; i < n; i += stride) {
      const Vec3& a = imu.accel[i];
      const double v = axis == 0 ? a.x : (axis == 1 ? a.y : a.z);
      line << QPointF(x_of(static_cast<double>(i) / imu.rate_hz), y_of(v));
    }
    painter.setPen(QPen(colors[static_cast<std::size_t>(axis)], 1.2));
    painter.drawPolyline(line);
  }

  // Legend.
  const char* names[3] = {"x", "y", "z"};
  for (int axis = 0; axis < 3; ++axis) {
    const double lx = plot.right() - 90.0 + 30.0 * axis;
    painter.setPen(QPen(colors[static_cast<std::size_t>(axis)], 2.0));
    painter.drawLine(QPointF(lx, 10.0), QPointF(lx + 10.0, 10.0));
    painter.setPen(text);
    painter.drawText(QPointF(lx + 13.0, 14.0), QString::fromLatin1(names[axis]));
  }

  // Cursor.
  const double t = std::clamp(time_s_, 0.0, duration);
  painter.setPen(QPen(text, 1.5));
  painter.drawLine(QPointF(x_of(t), plot.top()), QPointF(x_of(t), plot.bottom()));
}

}  // namespace locomora::gui
