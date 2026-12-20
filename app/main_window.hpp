// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <QMainWindow>

namespace locomora::gui {

/// Main window of the desktop application.
///
/// Milestone 0.1 is a shell: menus, status bar and a placeholder page. The 3D
/// skeleton viewer, sensor placement and signal plots arrive in later
/// milestones (see docs/ROADMAP.md).
class MainWindow : public QMainWindow {
  Q_OBJECT

 public:
  explicit MainWindow(QWidget* parent = nullptr);

 private slots:
  void show_about();

 private:
  void build_menus();
  void build_central_widget();
};

}  // namespace locomora::gui
