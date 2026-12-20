// SPDX-License-Identifier: Apache-2.0
#include "main_window.hpp"

#include <QAction>
#include <QApplication>
#include <QLabel>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QStatusBar>
#include <QString>

#include "locomora/version.hpp"

namespace locomora::gui {

namespace {

QString version_string() {
  return QString::fromUtf8(locomora::kVersion.data(),
                           static_cast<qsizetype>(locomora::kVersion.size()));
}

}  // namespace

MainWindow::MainWindow(QWidget* parent) : QMainWindow(parent) {
  setWindowTitle(QStringLiteral("Locomora"));
  resize(960, 600);
  build_menus();
  build_central_widget();
  statusBar()->showMessage(QStringLiteral("Locomora %1").arg(version_string()));
}

void MainWindow::build_menus() {
  auto* file_menu = menuBar()->addMenu(tr("&File"));
  auto* quit_action = file_menu->addAction(tr("&Quit"));
  quit_action->setShortcut(QKeySequence::Quit);
  connect(quit_action, &QAction::triggered, qApp, &QApplication::quit);

  auto* help_menu = menuBar()->addMenu(tr("&Help"));
  auto* about_action = help_menu->addAction(tr("&About Locomora"));
  connect(about_action, &QAction::triggered, this, &MainWindow::show_about);
}

void MainWindow::build_central_widget() {
  auto* placeholder =
      new QLabel(tr("<h2>Locomora %1</h2>"
                    "<p>Synthetic gait and wearable-sensor simulation.</p>"
                    "<p>This is the project skeleton. The skeleton viewer, sensor placement and "
                    "signal plots arrive in upcoming milestones.</p>")
                     .arg(version_string()),
                 this);
  placeholder->setAlignment(Qt::AlignCenter);
  placeholder->setWordWrap(true);
  setCentralWidget(placeholder);
}

void MainWindow::show_about() {
  QMessageBox::about(this, tr("About Locomora"),
                     tr("<b>Locomora %1</b><br>"
                        "Synthetic gait and wearable-sensor simulation for research.<br><br>"
                        "Licensed under the Apache License 2.0.<br>"
                        "Research software, not a medical device.")
                         .arg(version_string()));
}

}  // namespace locomora::gui
