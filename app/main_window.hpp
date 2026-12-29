// SPDX-License-Identifier: MIT
#pragma once

#include <QElapsedTimer>
#include <QMainWindow>
#include <QTimer>
#include <memory>

#include "locomora/config.hpp"
#include "playback.hpp"

class QCheckBox;
class QComboBox;
class QLabel;
class QPushButton;
class QSlider;

namespace locomora::gui {

class SignalPlot;
class ViewerWidget;

/// Main window: a 3D stick-figure replay of a simulated walk, the virtual sensor signals under
/// it, and playback controls. A walk is generated from a configuration (the built-in default,
/// or a JSON file from File > Open configuration).
class MainWindow : public QMainWindow {
  Q_OBJECT

 public:
  explicit MainWindow(QWidget* parent = nullptr);

  /// Stops playback and shows time `t_s` (used for screenshots).
  void pause_at(double t_s);

 private slots:
  void show_about();
  void open_config();
  void new_seed();
  void toggle_play();
  void tick();
  void slider_moved(int value);
  void sensor_changed(int index);

 private:
  void build_menus();
  void build_central_widget();
  void load(const SimulationConfig& cfg);
  void set_time(double t_s, bool update_slider);
  void set_playing(bool playing);

  SimulationConfig config_;
  std::shared_ptr<const Playback> playback_;

  ViewerWidget* viewer_ = nullptr;
  SignalPlot* plot_ = nullptr;
  QPushButton* play_button_ = nullptr;
  QSlider* slider_ = nullptr;
  QLabel* time_label_ = nullptr;
  QComboBox* sensor_box_ = nullptr;
  QComboBox* speed_box_ = nullptr;
  QCheckBox* mesh_box_ = nullptr;

  QTimer timer_;
  QElapsedTimer clock_;
  double time_s_ = 0.0;
  bool playing_ = false;
};

}  // namespace locomora::gui
