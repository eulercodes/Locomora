// SPDX-License-Identifier: MIT
#include "main_window.hpp"

#include <QAction>
#include <QApplication>
#include <QByteArray>
#include <QCheckBox>
#include <QComboBox>
#include <QFile>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QKeySequence>
#include <QLabel>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSlider>
#include <QSplitter>
#include <QStatusBar>
#include <QString>
#include <QVBoxLayout>
#include <QWidget>
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <exception>
#include <memory>
#include <string_view>
#include <utility>

#include "locomora/version.hpp"
#include "signal_plot.hpp"
#include "skeleton_meshes.hpp"
#include "viewer_widget.hpp"

namespace locomora::gui {

namespace {

QString version_string() {
  return QString::fromUtf8(locomora::kVersion.data(),
                           static_cast<qsizetype>(locomora::kVersion.size()));
}

constexpr int kSliderStepsPerSecond = 1000;

}  // namespace

MainWindow::MainWindow(QWidget* parent) : QMainWindow(parent) {
  setWindowTitle(QStringLiteral("Locomora"));
  resize(1000, 700);
  build_menus();
  build_central_widget();

  timer_.setInterval(16);
  connect(&timer_, &QTimer::timeout, this, &MainWindow::tick);

  config_ = default_config();
  config_.walks = 1;
  load(config_);
  set_playing(true);
}

void MainWindow::build_menus() {
  auto* file_menu = menuBar()->addMenu(tr("&File"));
  auto* open_action = file_menu->addAction(tr("&Open configuration..."));
  open_action->setShortcut(QKeySequence::Open);
  connect(open_action, &QAction::triggered, this, &MainWindow::open_config);
  file_menu->addSeparator();
  auto* quit_action = file_menu->addAction(tr("&Quit"));
  quit_action->setShortcut(QKeySequence::Quit);
  connect(quit_action, &QAction::triggered, qApp, &QApplication::quit);

  auto* walk_menu = menuBar()->addMenu(tr("&Walk"));
  auto* seed_action = walk_menu->addAction(tr("&New random seed"));
  seed_action->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_R));
  connect(seed_action, &QAction::triggered, this, &MainWindow::new_seed);
  auto* play_action = walk_menu->addAction(tr("&Play / pause"));
  play_action->setShortcut(QKeySequence(Qt::Key_Space));
  connect(play_action, &QAction::triggered, this, &MainWindow::toggle_play);

  auto* help_menu = menuBar()->addMenu(tr("&Help"));
  auto* about_action = help_menu->addAction(tr("&About Locomora"));
  connect(about_action, &QAction::triggered, this, &MainWindow::show_about);
}

void MainWindow::build_central_widget() {
  viewer_ = new ViewerWidget(this);
  plot_ = new SignalPlot(this);

  auto* splitter = new QSplitter(Qt::Vertical, this);
  splitter->addWidget(viewer_);
  splitter->addWidget(plot_);
  splitter->setStretchFactor(0, 3);
  splitter->setStretchFactor(1, 1);
  splitter->setChildrenCollapsible(false);

  play_button_ = new QPushButton(tr("Pause"), this);
  connect(play_button_, &QPushButton::clicked, this, &MainWindow::toggle_play);

  slider_ = new QSlider(Qt::Horizontal, this);
  slider_->setRange(0, 0);
  connect(slider_, &QSlider::valueChanged, this, &MainWindow::slider_moved);

  time_label_ = new QLabel(QStringLiteral("0.0 / 0.0 s"), this);
  time_label_->setMinimumWidth(110);

  speed_box_ = new QComboBox(this);
  speed_box_->addItem(QStringLiteral("0.25x"), 0.25);
  speed_box_->addItem(QStringLiteral("0.5x"), 0.5);
  speed_box_->addItem(QStringLiteral("1x"), 1.0);
  speed_box_->addItem(QStringLiteral("2x"), 2.0);
  speed_box_->setCurrentIndex(2);

  sensor_box_ = new QComboBox(this);
  connect(sensor_box_, qOverload<int>(&QComboBox::currentIndexChanged), this,
          &MainWindow::sensor_changed);

  mesh_box_ = new QCheckBox(tr("Skeleton"), this);
  QString mesh_error;
  const auto meshes = load_skeleton_meshes(&mesh_error);
  if (meshes) {
    viewer_->set_meshes(meshes);
    mesh_box_->setChecked(true);
    connect(mesh_box_, &QCheckBox::toggled, viewer_, &ViewerWidget::set_mesh_visible);
  } else {
    mesh_box_->setEnabled(false);
    mesh_box_->setToolTip(mesh_error);
  }

  auto* controls = new QHBoxLayout;
  controls->addWidget(play_button_);
  controls->addWidget(slider_, 1);
  controls->addWidget(time_label_);
  controls->addWidget(mesh_box_);
  controls->addWidget(new QLabel(tr("Speed"), this));
  controls->addWidget(speed_box_);
  controls->addWidget(new QLabel(tr("Sensor"), this));
  controls->addWidget(sensor_box_);

  auto* central = new QWidget(this);
  auto* layout = new QVBoxLayout(central);
  layout->addWidget(splitter, 1);
  layout->addLayout(controls);
  setCentralWidget(central);
}

void MainWindow::load(const SimulationConfig& cfg) {
  try {
    auto pb = std::make_shared<const Playback>(make_playback(cfg, 0));
    config_ = cfg;
    playback_ = std::move(pb);
  } catch (const std::exception& e) {
    QMessageBox::critical(this, tr("Cannot generate walk"), QString::fromUtf8(e.what()));
    return;
  }

  viewer_->set_playback(playback_);
  plot_->set_playback(playback_);

  {
    const QSignalBlocker block_sensor(sensor_box_);
    sensor_box_->clear();
    for (const SensorConfig& s : config_.sensors) {
      sensor_box_->addItem(QString::fromStdString(s.name));
    }
  }
  {
    const QSignalBlocker block_slider(slider_);
    slider_->setRange(0, static_cast<int>(playback_->duration() * kSliderStepsPerSecond));
  }

  const WalkDiagnostics& d = playback_->replay.recording.diagnostics;
  statusBar()->showMessage(
      tr("Locomora %1 | seed %2 | %3 strides, %4 s mean stride | %5 m/s | leg targets out of "
         "reach: %6 percent")
          .arg(version_string())
          .arg(config_.seed)
          .arg(d.stride_count)
          .arg(d.stride_time_mean_s, 0, 'f', 2)
          .arg(d.mean_speed_mps, 0, 'f', 2)
          .arg(100.0 * d.ik_clamped_fraction, 0, 'f', 2));
  set_time(0.0, true);
}

void MainWindow::open_config() {
  const QString path = QFileDialog::getOpenFileName(this, tr("Open configuration"), QString(),
                                                    tr("JSON files (*.json);;All files (*)"));
  if (path.isEmpty()) {
    return;
  }
  QFile file(path);
  if (!file.open(QIODevice::ReadOnly)) {
    QMessageBox::critical(this, tr("Cannot open file"), file.errorString());
    return;
  }
  const QByteArray data = file.readAll();
  try {
    SimulationConfig cfg =
        parse_config(std::string_view(data.constData(), static_cast<std::size_t>(data.size())));
    cfg.walks = std::max(cfg.walks, 1);
    load(cfg);
  } catch (const std::exception& e) {
    QMessageBox::critical(this, tr("Invalid configuration"), QString::fromUtf8(e.what()));
  }
}

void MainWindow::new_seed() {
  SimulationConfig cfg = config_;
  cfg.seed = cfg.seed * 6364136223846793005ULL + 1442695040888963407ULL;  // any fresh seed
  load(cfg);
}

void MainWindow::toggle_play() { set_playing(!playing_); }

void MainWindow::set_playing(bool playing) {
  playing_ = playing;
  play_button_->setText(playing_ ? tr("Pause") : tr("Play"));
  if (playing_) {
    clock_.start();
    timer_.start();
  } else {
    timer_.stop();
  }
}

void MainWindow::tick() {
  if (!playback_) {
    return;
  }
  const double dt = static_cast<double>(clock_.restart()) / 1000.0;
  const double speed = speed_box_->currentData().toDouble();
  double t = time_s_ + dt * speed;
  const double duration = playback_->duration();
  if (duration > 0.0 && t > duration) {
    t = std::fmod(t, duration);
  }
  set_time(t, true);
}

void MainWindow::slider_moved(int value) {
  set_time(static_cast<double>(value) / kSliderStepsPerSecond, false);
}

void MainWindow::sensor_changed(int index) {
  plot_->set_sensor(static_cast<std::size_t>(std::max(index, 0)));
}

void MainWindow::set_time(double t_s, bool update_slider) {
  time_s_ = t_s;
  if (update_slider) {
    const QSignalBlocker block(slider_);
    slider_->setValue(static_cast<int>(t_s * kSliderStepsPerSecond));
  }
  viewer_->set_time(t_s);
  plot_->set_time(t_s);
  time_label_->setText(QStringLiteral("%1 / %2 s")
                           .arg(t_s, 0, 'f', 1)
                           .arg(playback_ ? playback_->duration() : 0.0, 0, 'f', 1));
}

void MainWindow::pause_at(double t_s) {
  set_playing(false);
  set_time(t_s, true);
}

void MainWindow::show_about() {
  QMessageBox::about(this, tr("About Locomora"),
                     tr("<b>Locomora %1</b><br>"
                        "Synthetic gait and wearable-sensor simulation for research.<br><br>"
                        "Licensed under the MIT License.<br>"
                        "Research software, not a medical device.")
                         .arg(version_string()));
}

}  // namespace locomora::gui
