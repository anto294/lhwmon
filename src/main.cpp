#include <QApplication>
#include <QCommandLineParser>
#include <QDir>
#include <QIcon>
#include <QLibraryInfo>
#include <QLocale>
#include <QScreen>
#include <QTimer>
#include <QTranslator>
#include <memory>

#include "Hwmon.h"
#include "PciIds.h"
#include "Sampler.h"
#include "SysFs.h"
#include "Theme.h"
#include "ui/MainWindow.h"

int main(int argc, char* argv[]) {
  QApplication app(argc, argv);
  QApplication::setApplicationName(QStringLiteral("lhwmon"));
  QApplication::setApplicationDisplayName(QStringLiteral("lhwmon"));
  QApplication::setOrganizationName(QStringLiteral("lhwmon"));
  QApplication::setApplicationVersion(QStringLiteral(LHWMON_VERSION));
  // Matches the installed .desktop file, so Wayland compositors pick the
  // right icon and group the window with its launcher.
  QApplication::setDesktopFileName(QStringLiteral("io.github.anto294.lhwmon"));
  QApplication::setWindowIcon(QIcon(QStringLiteral(":/icons/app.svg")));

  // English is the source language; Italian ships embedded as a resource.
  QTranslator translator, qtTranslator;
  if (translator.load(QLocale(), QStringLiteral("lhwmon"), QStringLiteral("_"), QStringLiteral(":/i18n")))
    QApplication::installTranslator(&translator);
  if (qtTranslator.load(QLocale(), QStringLiteral("qtbase"), QStringLiteral("_"),
                        QLibraryInfo::path(QLibraryInfo::TranslationsPath)))
    QApplication::installTranslator(&qtTranslator);

  QCommandLineParser cli;
  cli.setApplicationDescription(QApplication::translate("main", "Linux hardware monitor"));
  cli.addHelpOption();
  cli.addVersionOption();
  QCommandLineOption pageOpt(
      QStringLiteral("page"),
      QApplication::translate("main", "Page to open: %1.").arg(MainWindow::pageIds().join(QStringLiteral(", "))),
      QStringLiteral("id"));
  QCommandLineOption shotOpt(
      QStringLiteral("screenshot"),
      QApplication::translate("main", "Save a PNG of the window after a few samples, then quit."),
      QStringLiteral("file"));
  QCommandLineOption rootOpt(QStringLiteral("sysroot"),
                             QApplication::translate("main", "Read /sys and /proc under this directory (testing)."),
                             QStringLiteral("dir"));
  QCommandLineOption intervalOpt(QStringLiteral("interval"),
                                 QApplication::translate("main", "Refresh interval in milliseconds (default 1000)."),
                                 QStringLiteral("ms"), QStringLiteral("1000"));
  QCommandLineOption sizeOpt(QStringLiteral("window-size"),
                             QApplication::translate("main", "Initial window size, e.g. 1320x860."),
                             QStringLiteral("WxH"));
  cli.addOptions({pageOpt, shotOpt, rootOpt, intervalOpt, sizeOpt});
  cli.process(app);

  theme::apply(app);

  const lhw::SysFs fs(cli.value(rootOpt).toStdString());
  // pci.ids: the distro's copy first; the AppImage carries its own under
  // usr/share/lhwmon next to the binary for systems without hwdata.
  auto idPaths = lhw::defaultPciIdsPaths();
  idPaths.push_back(
      QDir(QApplication::applicationDirPath()).filePath(QStringLiteral("../share/lhwmon/pci.ids")).toStdString());
  lhw::IdDatabase pciIds;
  if (fs.root().empty()) {
    // Bundled copy is an absolute host path, outside any --sysroot.
    pciIds.loadFirst(fs, idPaths);
  } else {
    pciIds.loadFirst(fs, lhw::defaultPciIdsPaths());
  }

  SystemProfile profile = SystemProfile::read(fs, pciIds);
  auto sampler = std::make_unique<Sampler>(fs, lhw::discoverHwmon(fs));
  Sampler* samplerPtr = sampler.get();
  bool okInterval = false;
  const int interval = qBound(250, cli.value(intervalOpt).toInt(&okInterval), 60000);

  MainWindow w(std::move(profile), std::move(sampler));
  if (cli.isSet(pageOpt) && !w.showPage(cli.value(pageOpt))) {
    qWarning("Unknown page '%s'", qPrintable(cli.value(pageOpt)));
  }
  if (cli.isSet(sizeOpt)) {
    const QStringList wh = cli.value(sizeOpt).split(QLatin1Char('x'));
    const int ww = wh.value(0).toInt(), hh = wh.value(1).toInt();
    if (ww > 0 && hh > 0)
      w.resize(qMax(ww, w.minimumWidth()), qMax(hh, w.minimumHeight()));
    else
      qWarning("Invalid --window-size '%s', expected WIDTHxHEIGHT", qPrintable(cli.value(sizeOpt)));
  }
  w.show();
  samplerPtr->start(okInterval ? interval : 1000);

  if (cli.isSet(shotOpt)) {
    const QString file = cli.value(shotOpt);
    QTimer::singleShot(4500, &w, [&w, file] {
      const bool ok = w.grab().save(file);
      QApplication::exit(ok ? 0 : 1);
    });
  }
  return QApplication::exec();
}
