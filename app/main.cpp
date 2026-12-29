// SPDX-License-Identifier: MIT
#include <QApplication>
#include <QCommandLineOption>
#include <QCommandLineParser>
#include <QPixmap>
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
  const QCommandLineOption time_option(
      QStringLiteral("screenshot-time"),
      QStringLiteral("With --screenshot: replay time in seconds to show (default 1.2)."),
      QStringLiteral("seconds"), QStringLiteral("1.2"));
  parser.addOption(time_option);
  const QCommandLineOption screenshot_option(
      QStringLiteral("screenshot"),
      QStringLiteral("Render the main window to a PNG file, then exit (used by CI)."),
      QStringLiteral("file"));
  parser.addOption(screenshot_option);
  parser.process(app);

  locomora::gui::MainWindow window;
  window.show();

  if (parser.isSet(smoke_option)) {
    QTimer::singleShot(0, &app, &QCoreApplication::quit);
  }
  if (parser.isSet(screenshot_option)) {
    window.pause_at(parser.value(time_option).toDouble());
    const QString path = parser.value(screenshot_option);
    QTimer::singleShot(200, &window, [&window, path] {
      const bool saved = window.grab().save(path);
      QCoreApplication::exit(saved ? 0 : 1);
    });
  }
  return QApplication::exec();
}
