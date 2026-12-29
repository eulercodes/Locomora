// SPDX-License-Identifier: MIT
#pragma once

#include <QWidget>
#include <cstddef>
#include <memory>

#include "playback.hpp"

namespace locomora::gui {

/// Accelerometer traces (sensor frame, x/y/z) of one virtual sensor over the whole walk, with a
/// cursor at the current replay time.
class SignalPlot : public QWidget {
  Q_OBJECT

 public:
  explicit SignalPlot(QWidget* parent = nullptr);

  void set_playback(std::shared_ptr<const Playback> playback);
  void set_sensor(std::size_t index);
  void set_time(double t_s);

  [[nodiscard]] QSize sizeHint() const override { return {720, 160}; }

 protected:
  void paintEvent(QPaintEvent* event) override;

 private:
  std::shared_ptr<const Playback> playback_;
  std::size_t sensor_ = 0;
  double time_s_ = 0.0;
};

}  // namespace locomora::gui
