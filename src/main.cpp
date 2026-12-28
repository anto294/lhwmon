#include <fcntl.h>
#include <unistd.h>

#include <QApplication>
#include <QCommandLineParser>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QIcon>
#include <QLibraryInfo>
#include <QLocale>
#include <QPointer>
#include <QSaveFile>
#include <QScreen>
#include <QSocketNotifier>
#include <QTemporaryDir>
#include <QTimer>
#include <QTranslator>
#include <cerrno>
#include <cmath>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "AppSettings.h"
#include "Clock.h"
#include "DebugFile.h"
#include "DeviceWatch.h"
#include "Hwmon.h"
#include "PciIds.h"
#include "Report.h"
#include "Sampler.h"
#include "SingleInstance.h"
#include "SysFs.h"
#include "Theme.h"
#include "ui/AppControl.h"
#include "ui/BenchmarkPage.h"
#include "ui/MainWindow.h"
#include "ui/MonitorTestPage.h"
#include "ui/Motion.h"
#include "ui/RemoteService.h"
#include "ui/ScorePage.h"
#include "ui/StabilityPage.h"
#include "ui/UpdateChecker.h"

namespace {

// A display to open the window on: X11, Wayland, or a platform chosen with
// QT_QPA_PLATFORM or -platform (offscreen, eglfs, vnc, ...).
bool hasDisplay(int argc, char* argv[]) {
  for (const char* var : {"DISPLAY", "WAYLAND_DISPLAY", "WAYLAND_SOCKET", "QT_QPA_PLATFORM"}) {
    const char* v = std::getenv(var);
    if (v && *v) return true;
  }
  for (int i = 1; i < argc; i++)
    if (std::strcmp(argv[i], "-platform") == 0 || std::strcmp(argv[i], "--platform") == 0) return true;
  return false;
}

// Logging out, Ctrl+C: lhwmon closes as from its menu. A second one ends it
// there and then, in case closing does not come to an end.
void quitOnSignals() {
  static int ends[2] = {-1, -1};
  if (::pipe2(ends, O_CLOEXEC | O_NONBLOCK) != 0) return;
  auto* notifier = new QSocketNotifier(ends[0], QSocketNotifier::Read, QCoreApplication::instance());
  QObject::connect(notifier, &QSocketNotifier::activated, notifier, [notifier] {
    notifier->setEnabled(false);
    QCoreApplication::exit(0);
  });
  struct sigaction action{};
  action.sa_handler = [](int) {
    const int before = errno;
    [[maybe_unused]] const ssize_t n = ::write(ends[1], "", 1);
    errno = before;
  };
  action.sa_flags = SA_RESETHAND | SA_RESTART;
  for (const int s : {SIGTERM, SIGHUP, SIGINT}) {
    struct sigaction before{};
    // Ignored since before the start (nohup): so it stays.
    if (::sigaction(s, nullptr, &before) == 0 && before.sa_handler != SIG_IGN) ::sigaction(s, &action, nullptr);
  }
}

}  // namespace

int main(int argc, char* argv[]) {
  // "pkexec lhwmon.AppImage --helper": root cannot enter the user's FUSE
  // mount, so pkexec runs the AppImage itself, which mounts its own copy
  // and lands here. Hand over to lhwmon-helper next to this binary, before
  // anything else starts.
  if (argc == 2 && std::strcmp(argv[1], "--helper") == 0) {
    char self[4096];
    const ssize_t n = ::readlink("/proc/self/exe", self, sizeof self - 1);
    if (n <= 0) return 127;
    self[n] = '\0';
    std::string helper(self);
    helper = helper.substr(0, helper.rfind('/') + 1) + "lhwmon-helper";
    char* args[] = {helper.data(), nullptr};
    ::execv(helper.c_str(), args);
    std::perror("lhwmon-helper");
    return 127;
  }

  // Writing to a program that has gone (the administrator helper, a client
  // of --serve) is an error to handle, not a reason to die.
  std::signal(SIGPIPE, SIG_IGN);

  // The desktop's token for raising a window, meant for the copy already
  // running if there is one; read before Qt can take it.
  const std::string activationToken = std::getenv("XDG_ACTIVATION_TOKEN") ? std::getenv("XDG_ACTIVATION_TOKEN") : "";

  // --serve runs with no window: no display needed, as on a server. Nor
  // do --version, --help, --check-update and --debug-file, which do their
  // part and quit before any window.
  bool headless = false;
  for (int i = 1; i < argc; i++) {
    const char* a = argv[i];
    if (std::strcmp(a, "--") == 0) break;
    if (std::strcmp(a, "--serve") == 0 || std::strncmp(a, "--serve=", 8) == 0) headless = true;
    for (const char* info : {"-v", "--version", "-h", "--help", "-?", "--check-update", "--debug-file"})
      if (std::strcmp(a, info) == 0) headless = true;
    if (std::strncmp(a, "--debug-file=", 13) == 0) headless = true;
  }
  // Without one, Qt would abort (and dump core) on opening the window.
  if (!headless && !hasDisplay(argc, argv)) {
    std::fprintf(stderr,
                 "lhwmon: no display. Start it in a graphical session; without one, use --serve for remote "
                 "monitoring, or QT_QPA_PLATFORM=offscreen for --report and --screenshot.\n");
    return 1;
  }
  std::unique_ptr<QCoreApplication> appHolder(headless ? new QCoreApplication(argc, argv)
                                                       : new QApplication(argc, argv));
  QCoreApplication& app = *appHolder;
  QCoreApplication::setApplicationName(QStringLiteral("lhwmon"));
  QCoreApplication::setOrganizationName(QStringLiteral("lhwmon"));
  QCoreApplication::setApplicationVersion(QStringLiteral(LHWMON_VERSION));
  if (!headless) {
    QApplication::setApplicationDisplayName(QStringLiteral("lhwmon"));
    // Matches the installed .desktop file, so Wayland compositors pick the
    // right icon and group the window with its launcher.
    QApplication::setDesktopFileName(app::desktopFileName());
    QApplication::setWindowIcon(QIcon(QStringLiteral(":/icons/app.svg")));
  }

  // English is the source language; Italian ships embedded as a resource.
  // The language is the desktop's unless one is chosen in Settings.
  const lhw::UiLanguage language = app::language();
  app::setStartedLanguage(language);
  const std::optional<std::string> chosen = lhw::uiLanguageTranslation(language);
  const QLocale uiLocale = chosen ? QLocale(QString::fromStdString(chosen.value())) : QLocale();
  QTranslator translator, qtTranslator;
  // A language without its own translation gets the English plural forms
  // ("1 test", "2 tests"), which the source text alone cannot give.
  const bool translated =
      (!chosen || !chosen->empty()) &&
      translator.load(uiLocale, QStringLiteral("lhwmon"), QStringLiteral("_"), QStringLiteral(":/i18n"));
  if (translated || translator.load(QStringLiteral(":/i18n/lhwmon_en.qm")))
    QCoreApplication::installTranslator(&translator);
  if ((!chosen || !chosen->empty()) && qtTranslator.load(uiLocale, QStringLiteral("qtbase"), QStringLiteral("_"),
                                                         QLibraryInfo::path(QLibraryInfo::TranslationsPath)))
    QCoreApplication::installTranslator(&qtTranslator);
  // Of the languages lhwmon speaks, none goes from right to left: with Qt's
  // own texts in one that does, the window would be a mirror of itself.
  if (!headless) QGuiApplication::setLayoutDirection(Qt::LeftToRight);

  QCommandLineParser cli;
  cli.setApplicationDescription(QApplication::translate("main", "Linux hardware monitor"));
  // Our own --help and --version: Qt's built-in ones describe themselves
  // in English only.
  const QCommandLineOption helpOpt({QStringLiteral("h"), QStringLiteral("help"), QStringLiteral("?")},
                                   QApplication::translate("main", "Show this help, then quit."));
  const QCommandLineOption versionOpt({QStringLiteral("v"), QStringLiteral("version")},
                                      QApplication::translate("main", "Show the version, then quit."));
  cli.addOption(helpOpt);
  cli.addOption(versionOpt);
  QCommandLineOption pageOpt(QStringLiteral("page"),
                             QApplication::translate("main", "Page to open: %1; a tab too, e.g. processor/details.")
                                 .arg(MainWindow::pageIds().join(QStringLiteral(", "))),
                             QStringLiteral("id"));
  QCommandLineOption shotOpt(
      QStringLiteral("screenshot"),
      QApplication::translate("main", "Save a PNG of the window after a few samples, then quit."),
      QStringLiteral("file"));
  QCommandLineOption rootOpt(QStringLiteral("sysroot"),
                             QApplication::translate("main",
                                                     "Read another machine: /sys and /proc under this directory, or a "
                                                     "file written by --debug-file (testing)."),
                             QStringLiteral("path"));
  QCommandLineOption debugOpt(
      QStringLiteral("debug-file"),
      QApplication::translate("main",
                              "Write what the kernel says about this machine's hardware to a text file (- for the "
                              "terminal) to attach to a problem report, then quit. Serial numbers, addresses and other "
                              "identifiers are left out."),
      QStringLiteral("file"));
  QCommandLineOption intervalOpt(
      QStringLiteral("interval"),
      QApplication::translate("main",
                              "Refresh interval in milliseconds, for this run (otherwise the one "
                              "chosen in Settings, 1000 at first)."),
      QStringLiteral("ms"));
  QCommandLineOption sizeOpt(QStringLiteral("window-size"),
                             QApplication::translate("main", "Initial window size, e.g. 1320x860."),
                             QStringLiteral("WxH"));
  QCommandLineOption modeOpt(QStringLiteral("mode"),
                             QApplication::translate("main", "Interface mode: basic or expert (saved)."),
                             QStringLiteral("mode"));
  QCommandLineOption reportOpt(
      QStringLiteral("report"),
      QApplication::translate("main",
                              "Write a report of the whole machine (.html, .txt or .json) without opening the window, "
                              "then quit. Serial numbers, MAC addresses and other identifiers are left out."),
      QStringLiteral("file"));
  QCommandLineOption identifiersOpt(QStringLiteral("report-identifiers"),
                                    QApplication::translate("main", "Keep identifiers in the --report file."));
  QCommandLineOption stabilityOpt(
      QStringLiteral("stability-test"),
      QApplication::translate("main",
                              "Run the stability test for this many seconds with the loads last chosen on its page, "
                              "then quit: exit code 0 no errors, 1 errors, 2 it could not run, or not all of it, 3 "
                              "stopped for safety (too hot). With --screenshot, the picture is taken at the end."),
      QStringLiteral("seconds"));
  QCommandLineOption presetOpt(
      QStringLiteral("stability-preset"),
      QApplication::translate("main",
                              "The test --stability-test runs: custom, heat, large, blend, power, cores, variable, "
                              "memory, gpu, gpu-memory or system (saved)."),
      QStringLiteral("test"));
  QCommandLineOption benchmarkOpt(
      QStringLiteral("benchmark"),
      QApplication::translate("main",
                              "Run every benchmark, print the results, save them with the others, then quit: exit "
                              "code 0 done, 1 a test computed wrong results, 2 it could not run. With --screenshot, "
                              "the picture is taken at the end."));
  QCommandLineOption scoreOpt(
      QStringLiteral("score"),
      QApplication::translate("main",
                              "Take the score of this computer, which lasts a little more than a minute, print it and "
                              "keep it with the others, then quit: exit code 0 done, 1 an answer came out wrong, 2 it "
                              "could not be taken. With --screenshot, the picture is taken at the end."));
  QCommandLineOption scoreFileOpt(
      QStringLiteral("score-file"),
      QApplication::translate("main", "With --score: also write the file of the score, to compare it elsewhere."),
      QStringLiteral("file"));
  QCommandLineOption monitorOpt(
      QStringLiteral("monitor-test"),
      QApplication::translate("main",
                              "Open a monitor test pattern full screen: black-level, white-level, gamma, gray-ramp, "
                              "sharpness, grid, edges, bars, color-ramps, a solid colour (white, black, red, green, "
                              "blue, cyan, magenta, yellow, gray) or motion. With --screenshot, the picture is of "
                              "the pattern."),
      QStringLiteral("pattern"));
  QCommandLineOption themeOpt(
      QStringLiteral("theme"),
      QApplication::translate("main", "Theme: system (follow the desktop), light or dark (saved)."),
      QStringLiteral("theme"));
  QCommandLineOption serveOpt(
      QStringLiteral("serve"),
      QApplication::translate("main",
                              "Remote monitoring: no window, serve the readings over HTTP on this port (every "
                              "interface) or HOST:PORT until stopped: /metrics for Prometheus, /api/v1/metrics, "
                              "/api/v1/sensors and /api/v1/report as JSON. Every request needs the token kept in "
                              "~/.config/lhwmon/remote-token (made on first use) or given in LHWMON_TOKEN."),
      QStringLiteral("address"));
  QCommandLineOption updateOpt(
      QStringLiteral("check-update"),
      QApplication::translate("main",
                              "Ask GitHub whether a newer lhwmon is out, print the answer, then quit: exit code 0 up "
                              "to date, 1 a newer version is out, 2 it could not be checked."));
  QCommandLineOption newTokenOpt(QStringLiteral("serve-new-token"),
                                 QApplication::translate("main", "With --serve: make a new token, replacing the old."));
  cli.addOptions({pageOpt, shotOpt, rootOpt, intervalOpt, sizeOpt, modeOpt, reportOpt, identifiersOpt, stabilityOpt,
                  presetOpt, benchmarkOpt, scoreOpt, scoreFileOpt, monitorOpt, serveOpt, newTokenOpt, updateOpt,
                  themeOpt, debugOpt});
  cli.process(app);
  if (cli.isSet(versionOpt)) cli.showVersion();
  if (cli.isSet(helpOpt)) cli.showHelp(0);
  if (cli.isSet(updateOpt)) {
    UpdateChecker updates(lhw::readOsRelease(lhw::SysFs()));
    QObject::connect(&updates, &UpdateChecker::finished, &app, &QCoreApplication::quit);
    updates.check();
    QCoreApplication::exec();
    if (!updates.error().isEmpty()) {
      std::fprintf(stderr, "%s\n",
                   qPrintable(QApplication::translate("main", "Could not check for updates: %1").arg(updates.error())));
      return 2;
    }
    if (!updates.newer()) {
      std::printf(
          "%s\n",
          qPrintable(
              QApplication::translate("main", "lhwmon %1 is up to date.").arg(QCoreApplication::applicationVersion())));
      return 0;
    }
    std::printf("%s\n", qPrintable(QApplication::translate("main", "lhwmon %1 is available.").arg(updates.version())));
    if (const QString command = updates.command(); !command.isEmpty()) std::printf("%s\n", qPrintable(command));
    std::printf("%s\n", qPrintable(updates.fileUrl().isEmpty() ? updates.pageUrl() : updates.fileUrl()));
    return 1;
  }

  // A debug file takes the place of the machine: laid out in a temporary
  // folder that goes away at the end.
  std::string sysroot = cli.value(rootOpt).toStdString();
  std::unique_ptr<QTemporaryDir> debugTree;
  if (QFileInfo(cli.value(rootOpt)).isFile()) {
    QFile in(cli.value(rootOpt));
    std::string error;
    std::optional<lhw::DebugFile> content;
    if (in.open(QIODevice::ReadOnly))
      content = lhw::parseDebugFile(in.readAll().toStdString(), &error);
    else
      error = in.errorString().toStdString();
    debugTree = std::make_unique<QTemporaryDir>();
    sysroot = debugTree->path().toStdString();
    if (content && !debugTree->isValid()) error = debugTree->errorString().toStdString();
    if (!content || !debugTree->isValid() || !lhw::unpackDebugFile(*content, sysroot, &error)) {
      std::fprintf(stderr, "%s: %s\n", qPrintable(cli.value(rootOpt)), error.c_str());
      return 2;
    }
  }
  if (!sysroot.empty() && !QFileInfo(QString::fromStdString(sysroot)).isDir()) {
    std::fprintf(stderr, "%s: %s\n", sysroot.c_str(),
                 qPrintable(QApplication::translate("main", "no such file or folder")));
    return 2;
  }
  if (cli.isSet(debugOpt)) {
    const std::string text = lhw::formatDebugFile(lhw::collectDebugFile(lhw::SysFs(sysroot)), LHWMON_VERSION);
    const QString file = cli.value(debugOpt);
    if (file == QLatin1String("-")) return std::fwrite(text.data(), 1, text.size(), stdout) == text.size() ? 0 : 1;
    QSaveFile out(file);
    const QByteArray data = QByteArray::fromStdString(text);
    if (!out.open(QIODevice::WriteOnly) || out.write(data) != data.size() || !out.commit()) {
      std::fprintf(stderr, "%s: %s\n", qPrintable(file), qPrintable(out.errorString()));
      return 1;
    }
    std::printf(
        "%s\n",
        qPrintable(
            QApplication::translate("main", "Written to %1. Read it before sharing it: it is plain text.").arg(file)));
    return 0;
  }

  // One window per user: a second start brings the first one forward (on
  // --page, if given) and quits. Runs that only write a file (--report,
  // --screenshot) or read another tree (--sysroot) stay apart.
  std::unique_ptr<lhw::SingleInstance> instance;
  if (!headless && !cli.isSet(reportOpt) && !cli.isSet(shotOpt) && !cli.isSet(rootOpt)) {
    instance = std::make_unique<lhw::SingleInstance>(app::instanceDir().toStdString(), "io.github.anto294.lhwmon");
    if (instance->start() == lhw::SingleInstance::Role::Other) {
      if (cli.isSet(stabilityOpt) || cli.isSet(benchmarkOpt) || cli.isSet(scoreOpt) || cli.isSet(monitorOpt)) {
        std::fprintf(stderr, "%s\n",
                     qPrintable(QApplication::translate("main", "lhwmon is already running: close it first.")));
        return 2;
      }
      lhw::InstanceRequest request;
      request.page = cli.value(pageOpt).toStdString();
      request.activationToken = activationToken;
      if (instance->send(lhw::encodeInstanceRequest(request), 5000)) {
        std::fprintf(stderr, "%s\n",
                     qPrintable(QApplication::translate("main", "lhwmon is already running: its window is shown.")));
        return 0;
      }
      std::fprintf(stderr, "%s\n",
                   qPrintable(QApplication::translate("main", "lhwmon is already running, but does not answer.")));
      return 1;
    }
  }

  if (instance) app::followAppImage();

  if (!headless) {
    std::optional<lhw::ThemeChoice> themeChoice;
    if (cli.isSet(themeOpt)) {
      themeChoice = lhw::parseThemeChoice(cli.value(themeOpt).toStdString());
      if (!themeChoice)
        qWarning("Unknown --theme '%s', expected system, light or dark", qPrintable(cli.value(themeOpt)));
    }
    theme::apply(static_cast<QApplication&>(app), themeChoice);
    motion::setStill(cli.isSet(shotOpt));
  }

  const lhw::SysFs fs(sysroot);
  // pci.ids / usb.ids: the distro's copy first; the AppImage carries its
  // own under usr/share/lhwmon next to the binary for systems without them.
  // A debug file has none: this machine's serve as well.
  const lhw::SysFs idsFrom(debugTree ? std::string() : sysroot);
  const std::string bundledIds =
      QDir(QApplication::applicationDirPath()).filePath(QStringLiteral("../share/lhwmon/")).toStdString();
  const auto loadIds = [idsFrom, bundledIds](std::vector<std::string> paths, const std::string& bundled) {
    lhw::IdDatabase ids;
    // The bundled copy is an absolute host path, outside any --sysroot.
    if (idsFrom.root().empty()) paths.push_back(bundledIds + bundled);
    ids.loadFirst(idsFrom, paths);
    return ids;
  };
  const auto loadPciIds = [loadIds] { return loadIds(lhw::defaultPciIdsPaths(), "pci.ids"); };
  auto usbIds = std::make_shared<const lhw::IdDatabase>(loadIds(lhw::defaultUsbIdsPaths(), "usb.ids"));

  // What is plugged in while the lists are being read is not missed.
  lhw::DeviceWatch watch;
  watch.check(fs, static_cast<double>(lhw::bootClockMs()) / 1000.0);
  SystemProfile profile = SystemProfile::read(fs, loadPciIds(), *usbIds);
  std::vector<lhw::Chip> chips = lhw::discoverHwmon(fs);
  auto sampler = std::make_unique<Sampler>(fs, std::move(chips));
  Sampler* samplerPtr = sampler.get();
  profile.nvmlStatus = sampler->attachGpus(profile.gpuDetails);
  sampler->attachDrives(profile.drives, profile.filesystems);
  sampler->attachNetworks(profile.networks);
  std::vector<std::string> pciSlots;
  for (const auto& d : profile.pciDevices) pciSlots.push_back(d.addr.slot);
  sampler->attachDevices(std::move(pciSlots), profile.usbDevices, usbIds);
  sampler->followDevices(std::move(watch), profile, loadPciIds);
  for (size_t i = 0; i < profile.gpus.size(); i++) {
    if (profile.gpus[i].vramBytes == 0) profile.gpus[i].vramBytes = profile.gpuDetails[i].vramTotal;
  }
  // --interval for this run only; otherwise the one chosen in Settings.
  bool okInterval = false;
  // The window's fan curves and safety stops follow it too: 5 s at most
  // there, as in Settings.
  int interval = qBound(250, cli.value(intervalOpt).toInt(&okInterval), headless ? 60000 : 5000);
  if (cli.isSet(intervalOpt) && !okInterval)
    qWarning("Invalid --interval '%s', expected milliseconds", qPrintable(cli.value(intervalOpt)));
  if (!okInterval) {
    interval = app::refreshInterval();
    okInterval = true;
  }

  if (headless)
    return runRemoteServer(profile, std::move(sampler), okInterval ? interval : 1000, cli.value(serveOpt),
                           cli.isSet(newTokenOpt));

  const auto history = instance             ? HistoryKeeper::Files::Keep
                       : cli.isSet(rootOpt) ? HistoryKeeper::Files::None
                                            : HistoryKeeper::Files::Read;
  auto window = std::make_unique<MainWindow>(std::move(profile), std::move(sampler), history);
  MainWindow& w = *window;
  if (cli.isSet(modeOpt)) {
    const QString m = cli.value(modeOpt);
    if (m == QLatin1String("basic") || m == QLatin1String("expert"))
      w.setExpert(m == QLatin1String("expert"));
    else
      qWarning("Unknown --mode '%s', expected basic or expert", qPrintable(m));
  }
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
  if (cli.isSet(reportOpt)) {
    // The second round of readings has rates (traffic, load) as well.
    const QString file = cli.value(reportOpt);
    if (!lhw::reportFormatFromExtension(QFileInfo(file).suffix().toStdString(), nullptr)) {
      std::fprintf(stderr, "%s\n",
                   qPrintable(QApplication::translate("main", "Unknown report format: use .html, .txt or .json")));
      return 2;
    }
    const bool privacy = !cli.isSet(identifiersOpt);
    auto rounds = std::make_shared<int>(0);
    QObject::connect(samplerPtr, &Sampler::sampled, &w, [&w, file, privacy, rounds] {
      if (++*rounds != 2) return;
      QString error;
      if (!w.writeReport(file, privacy, &error)) {
        std::fprintf(stderr, "%s: %s\n", qPrintable(file), qPrintable(error));
        QApplication::exit(1);
        return;
      }
      QApplication::exit(0);
    });
    samplerPtr->start(1000);
    return QApplication::exec();
  }
  // A later start asks this window forward.
  if (instance && instance->listenFd() >= 0) {
    auto* notifier = new QSocketNotifier(instance->listenFd(), QSocketNotifier::Read, &w);
    QObject::connect(notifier, &QSocketNotifier::activated, &w, [&w, inst = instance.get()] {
      while (const auto message = inst->receive()) {
        const lhw::InstanceRequest request = lhw::decodeInstanceRequest(*message);
        // Wayland: Qt raises the window with the token in the environment.
        if (!request.activationToken.empty())
          qputenv("XDG_ACTIVATION_TOKEN", QByteArray::fromStdString(request.activationToken));
        w.present(QString::fromStdString(request.page));
      }
    });
  }
  // The tray and the panel can outlive the window; MainWindow::closeEvent decides.
  QApplication::setQuitOnLastWindowClosed(false);
  if (cli.isSet(shotOpt) || cli.isSet(pageOpt))
    w.show();
  else
    w.showAtStart();
  samplerPtr->start(okInterval ? interval : 1000);

  if (cli.isSet(stabilityOpt)) {
    bool okSeconds = false;
    const double seconds = cli.value(stabilityOpt).toDouble(&okSeconds);
    if (!okSeconds || !std::isfinite(seconds) || seconds <= 0) {
      std::fprintf(stderr, "%s\n", qPrintable(QApplication::translate("main", "Invalid --stability-test duration")));
      return 2;
    }
    if (cli.isSet(presetOpt) && !w.stabilityPage()->setPreset(cli.value(presetOpt))) {
      std::fprintf(stderr, "%s: %s\n", qPrintable(QApplication::translate("main", "Unknown stability test")),
                   qPrintable(StabilityPage::presetIds().join(QStringLiteral(", "))));
      return 2;
    }
    if (!cli.isSet(pageOpt)) w.showPage(QStringLiteral("stability"));
    const QString file = cli.isSet(shotOpt) ? cli.value(shotOpt) : QString();
    QObject::connect(w.stabilityPage(), &StabilityPage::finished, &w, [&w, file](int result) {
      // A moment for the results to paint.
      QTimer::singleShot(600, &w, [&w, file, result] {
        if (!file.isEmpty() && !w.grab().save(file)) {
          QApplication::exit(2);
          return;
        }
        QApplication::exit(result);
      });
    });
    // After the first readings: free memory is known by then.
    QTimer::singleShot(1500, &w, [&w, seconds] { w.stabilityPage()->startTest(seconds); });
    return QApplication::exec();
  }
  if (cli.isSet(benchmarkOpt)) {
    if (!cli.isSet(pageOpt)) w.showPage(QStringLiteral("benchmark"));
    const QString file = cli.isSet(shotOpt) ? cli.value(shotOpt) : QString();
    QObject::connect(w.benchmarkPage(), &BenchmarkPage::finished, &w, [&w, file](int result) {
      std::printf("%s\n", qPrintable(w.benchmarkPage()->resultsText()));
      std::fflush(stdout);
      if (const QString warning = w.benchmarkPage()->warning(); !warning.isEmpty())
        std::fprintf(stderr, "%s\n", qPrintable(warning));
      QTimer::singleShot(600, &w, [&w, file, result] {
        if (!file.isEmpty() && !w.grab().save(file)) {
          QApplication::exit(2);
          return;
        }
        QApplication::exit(result);
      });
    });
    QTimer::singleShot(1500, &w, [&w] { w.benchmarkPage()->runAll(); });
    return QApplication::exec();
  }
  if (cli.isSet(scoreOpt)) {
    if (!cli.isSet(pageOpt)) w.showPage(QStringLiteral("score"));
    const QString picture = cli.isSet(shotOpt) ? cli.value(shotOpt) : QString();
    const QString file = cli.isSet(scoreFileOpt) ? cli.value(scoreFileOpt) : QString();
    QObject::connect(w.scorePage(), &ScorePage::finished, &w, [&w, picture, file](int result) {
      const ScorePage* page = w.scorePage();
      if (result == 0) std::printf("%s\n", qPrintable(page->resultsText()));
      std::fflush(stdout);
      if (const QString problem = page->problem(); !problem.isEmpty())
        std::fprintf(stderr, "%s\n", qPrintable(problem));
      if (result == 0 && !file.isEmpty()) {
        QSaveFile out(file);
        const QByteArray text = page->file();
        if (!out.open(QIODevice::WriteOnly) || out.write(text) != text.size() || !out.commit()) {
          std::fprintf(stderr, "%s: %s\n", qPrintable(file), qPrintable(out.errorString()));
          result = 2;
        }
      }
      QTimer::singleShot(600, &w, [&w, picture, result] {
        if (!picture.isEmpty() && !w.grab().save(picture)) {
          QApplication::exit(2);
          return;
        }
        QApplication::exit(result);
      });
    });
    QTimer::singleShot(1500, &w, [&w] { w.scorePage()->measure(); });
    return QApplication::exec();
  }
  if (cli.isSet(monitorOpt)) {
    if (!cli.isSet(pageOpt)) w.showPage(QStringLiteral("monitor-test"));
    QPointer<PatternWindow> pattern = w.monitorTestPage()->open(cli.value(monitorOpt));
    if (!pattern) {
      std::fprintf(stderr, "%s: %s\n", qPrintable(QApplication::translate("main", "Unknown monitor test pattern")),
                   qPrintable(cli.value(monitorOpt)));
      return 2;
    }
    if (cli.isSet(shotOpt)) {
      const QString file = cli.value(shotOpt);
      QTimer::singleShot(2500, &w, [pattern, file] {
        const bool ok = pattern && pattern->grab().save(file);
        QApplication::exit(ok ? 0 : 1);
      });
      return QApplication::exec();
    }
  }
  if (cli.isSet(shotOpt)) {
    const QString file = cli.value(shotOpt);
    QTimer::singleShot(4500, &w, [&w, file] {
      const bool ok = w.grab().save(file);
      QApplication::exit(ok ? 0 : 1);
    });
  } else if (!cli.isSet(rootOpt)) {
    w.startUpdateChecks();
  }
  // The session is ending: what is still in memory gets written, as when
  // lhwmon is closed from its menu.
  if (instance) quitOnSignals();
  const int code = QApplication::exec();
  // Settings' restart and reset: with the window gone, nothing writes its
  // settings back, and the fans are already handed back to the firmware.
  window.reset();
  // Let the lock go first, so the copy started again can take it.
  instance.reset();
  if (!app::finish())
    std::fprintf(stderr, "%s\n",
                 qPrintable(QApplication::translate("main", "lhwmon could not start again: start it yourself.")));
  return code;
}
