// SPDX-License-Identifier: Apache-2.0
#include <QApplication>
#include <QCommandLineOption>
#include <QCommandLineParser>
#include <QString>
#include <QTimer>

#include "locomora/version.hpp"
#include "main_window.hpp"

int main(int argc, char* argv[]) {
  QApplication app(argc, argv);
  QApplication::setApplicationName(QStringLiteral("Locomora"));
  QApplication::setApplicationVersion(QString::fromUtf8(
      locomora::kVersion.data(), static_cast<qsizetype>(locomora::kVersion.size())));

  QCommandLineParser parser;
  parser.setApplicationDescription(
      QStringLiteral("Locomora: synthetic gait and wearable-sensor simulation"));
  parser.addHelpOption();
  parser.addVersionOption();
  const QCommandLineOption smoke_option(
      QStringLiteral("smoke-test"),
      QStringLiteral("Create and show the main window, then exit with status 0 (used by CI)."));
  parser.addOption(smoke_option);
  parser.process(app);

  locomora::gui::MainWindow window;
  window.show();

  if (parser.isSet(smoke_option)) {
    QTimer::singleShot(0, &app, &QCoreApplication::quit);
  }
  return QApplication::exec();
}
