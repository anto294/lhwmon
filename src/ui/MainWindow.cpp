#include "MainWindow.h"

#include <QApplication>
#include <QClipboard>
#include <QCloseEvent>
#include <QDateTime>
#include <QDesktopServices>
#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QKeyEvent>
#include <QLabel>
#include <QLinearGradient>
#include <QLocale>
#include <QMenu>
#include <QMessageBox>
#include <QPainter>
#include <QPushButton>
#include <QSaveFile>
#include <QScreen>
#include <QScrollArea>
#include <QSettings>
#include <QShortcut>
#include <QStackedWidget>
#include <QStatusBar>
#include <QStyle>
#include <QTimer>
#include <QToolButton>
#include <QTreeWidget>
#include <QUrl>
#include <QVBoxLayout>

#include "AboutDialog.h"
#include "AlertManager.h"
#include "AlertsPage.h"
#include "AppControl.h"
#include "AppImageUpdater.h"
#include "BenchmarkPage.h"
#include "BoardPage.h"
#include "Channels.h"
#include "DebugFile.h"
#include "Desktop.h"
#include "DesktopPage.h"
#include "DevicesPage.h"
#include "DiagnosticsPage.h"
#include "DiskBenchmarkPage.h"
#include "FanManager.h"
#include "FansPage.h"
#include "GraphicsPage.h"
#include "GraphsPage.h"
#include "HistoryKeeper.h"
#include "Icons.h"
#include "LoggingPage.h"
#include "MemoryPage.h"
#include "MonitorTestPage.h"
#include "Motion.h"
#include "NetworkPage.h"
#include "OsPage.h"
#include "PowerPage.h"
#include "Privileges.h"
#include "ProcessorPage.h"
#include "ProgramsCard.h"
#include "ReportBuilder.h"
#include "ReportPage.h"
#include "Sampler.h"
#include "ScorePage.h"
#include "SensorLogger.h"
#include "SensorPrefs.h"
#include "SensorsPage.h"
#include "SettingsPage.h"
#include "StabilityPage.h"
#include "StoragePage.h"
#include "SummaryPage.h"
#include "Theme.h"
#include "UpdateChecker.h"

namespace {

// Wraps a page in a scroll area with the content margins every page shares.
QWidget* scrolled(QWidget* page) {
  auto* area = new QScrollArea;
  area->setWidgetResizable(true);
  area->setFrameShape(QFrame::NoFrame);
  auto* holder = new QWidget;
  auto* l = new QVBoxLayout(holder);
  l->setContentsMargins(28, 4, 28, 24);
  l->addWidget(page);
  area->setWidget(holder);
  return area;
}

QWidget* padded(QWidget* page) {
  auto* holder = new QWidget;
  auto* l = new QVBoxLayout(holder);
  l->setContentsMargins(28, 4, 28, 24);
  l->addWidget(page);
  return holder;
}

// The sidebar's list. The page on show has a highlight that slides there from
// the one before.
class NavTree : public QTreeWidget {
 public:
  NavTree() : run_(this, 280, motion::kClick, [this] { viewport()->update(); }) {
    connect(this, &QTreeWidget::currentItemChanged, this, [this](QTreeWidgetItem* item, QTreeWidgetItem* before) {
      // Before it is shown it has no style yet, and to ask where an item is
      // would settle how high they all are.
      if (!item || !before || !isVisible()) return;
      const QRect to = visualItemRect(item), from = visualItemRect(before);
      run_.finish();
      if (to.isEmpty() || from.isEmpty()) return;  // in a section that is closed
      from_ = from.top() - to.top();
      run_.start();
    });
  }

 protected:
  void paintEvent(QPaintEvent* e) override {
    const QRect at = currentItem() ? visualItemRect(currentItem()) : QRect();
    if (!at.isEmpty()) {
      const QColor accent = theme::colors().accent;
      const bool dark = theme::scheme() == lhw::ColorScheme::Dark, sharp = theme::highContrast();
      // As far from its edges as the style sheet puts the item.
      const qreal pen = sharp ? 0.5 : 0;
      const QRectF r = QRectF(at).adjusted(pen, 1 + pen, -8 - pen, -1 - pen).translated(0, from_ * (1 - run_.at()));
      QLinearGradient hue(r.topLeft(), r.topRight());
      hue.setStops(sharp ? theme::duotone(accent, 1, 0.24, 0.24)
                         : theme::duotone(accent, 1, dark ? 0.30 : 0.22, dark ? 0.08 : 0.06));
      QPainter p(viewport());
      p.setRenderHint(QPainter::Antialiasing);
      p.setPen(sharp ? QPen(accent, 1) : QPen(Qt::NoPen));
      p.setBrush(hue);
      p.drawRoundedRect(r, 8, 8);
    }
    QTreeWidget::paintEvent(e);
  }

 private:
  motion::Run run_;
  double from_ = 0;
};

}  // namespace

MainWindow::MainWindow(SystemProfile profile, std::unique_ptr<Sampler> sampler, HistoryKeeper::Files history,
                       QWidget* parent)
    : QMainWindow(parent), profile_(std::move(profile)), sampler_(std::move(sampler)), chips_(sampler_->chips()) {
  const auto& c = theme::colors();
  setWindowTitle(QStringLiteral("lhwmon"));
  setMinimumSize(980, 640);
  // No larger than what a small screen has, less the title and the desktop's
  // panel: its bottom would be out of it.
  QSize size(1320, 860);
  if (const QScreen* s = screen()) size = size.boundedTo(s->availableGeometry().size() - QSize(24, 90));
  resize(size.expandedTo(minimumSize()));

  // Settings follow the machine: a copied profile must not drive another board's fans.
  const QString machine = profile_.machineKey();
  sensorPrefs_ = new SensorPrefs(machine, this);
  sampler_->setCorrections(sensorPrefs_->settings());

  auto* central = new QWidget;
  auto* h = new QHBoxLayout(central);
  h->setContentsMargins(0, 0, 0, 0);
  h->setSpacing(0);
  h->addWidget(buildSidebar());

  auto* content = new Backdrop;
  auto* cv = new QVBoxLayout(content);
  cv->setContentsMargins(0, 0, 0, 0);
  cv->setSpacing(0);

  auto* header = new QWidget;
  auto* hl = new QHBoxLayout(header);
  hl->setContentsMargins(28, 22, 28, 14);
  auto* titles = new QVBoxLayout;
  titles->setSpacing(2);
  title_ = new ElidedLabel;
  title_->setObjectName(QStringLiteral("PageTitle"));
  subtitle_ = new ElidedLabel;
  subtitle_->setObjectName(QStringLiteral("PageSubtitle"));
  titles->addWidget(title_);
  titles->addWidget(subtitle_);
  hl->addLayout(titles, 1);
  // Access level: standard user, or administrator through lhwmon-helper.
  privileges_ = new Privileges(this);
  access_ = new QToolButton;
  access_->setObjectName(QStringLiteral("AccessPill"));
  access_->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
  access_->setIconSize(QSize(15, 15));
  access_->setCursor(Qt::PointingHandCursor);
  connect(access_, &QToolButton::clicked, this, [this] {
    if (privileges_->state() == Privileges::State::Standard) {
      privileges_->unlock();
    } else if (privileges_->state() == Privileges::State::Elevated && !privileges_->runningAsRoot()) {
      privileges_->lock();
    }
  });
  connect(privileges_, &Privileges::stateChanged, this, &MainWindow::updateAccess);
  connect(privileges_, &Privileges::failed, this,
          [this](const QString& message) { statusBar()->showMessage(message, 8000); });
  hl->addWidget(access_, 0, Qt::AlignTop);
  updateAccess();
  cv->addWidget(header);

  stack_ = new QStackedWidget;
  cv->addWidget(stack_, 1);
  h->addWidget(content, 1);
  setCentralWidget(central);

  summary_ = new SummaryPage(profile_, chips_);
  sensors_ = new SensorsPage(chips_, sensorPrefs_);
  addPage({QStringLiteral("summary"), tr("Summary"), tr("Your machine at a glance"), QStringLiteral("summary"),
           tr("Overview"), scrolled(summary_)});
  addPage({QStringLiteral("sensors"), tr("Sensors"), tr("Every hardware monitoring channel, live"),
           QStringLiteral("sensors"), tr("Overview"), padded(sensors_)});
  catalog_ = new ChannelCatalog(profile_, chips_, sensorPrefs_, this);
  history_ = new HistoryKeeper(catalog_, HistoryKeeper::folderFor(machine), history, this);
  graphs_ = new GraphsPage(catalog_, sensorPrefs_, machine, history_);
  addPage({QStringLiteral("graphs"), tr("Graphs"), tr("Any sensors on charts, up to the last week"),
           QStringLiteral("chart"), tr("Overview"), padded(graphs_)});
  logger_ = new SensorLogger(catalog_, machine, this);
  logging_ = new LoggingPage(catalog_, logger_);
  connect(logging_, &LoggingPage::showRequested, this, [this](const QString& file) {
    showPage(QStringLiteral("graphs"));
    graphs_->openRecording({file});
  });
  connect(graphs_, &GraphsPage::recordingWanted, this, [this] {
    graphs_->openRecording(QFileDialog::getOpenFileNames(this, tr("Open a recording"),
                                                         app::startFolder(logger_->settings().directory),
                                                         tr("Recordings (*.csv *.jsonl);;All files (*)")));
  });
  addPage({QStringLiteral("logging"), tr("Logging"), tr("Record sensors to CSV or JSON files"),
           QStringLiteral("record"), tr("Overview"), padded(logging_)});
  alerts_ = new AlertManager(catalog_, logger_, machine, this);
  alertsPage_ = new AlertsPage(alerts_, catalog_);
  addPage({QStringLiteral("alerts"), tr("Alerts"), tr("Thresholds that notify you, play a sound or run a command"),
           QStringLiteral("bell"), tr("Overview"), padded(alertsPage_)});
  desktop_ = new DesktopManager(catalog_, alerts_, logger_, machine, this);
  // Shown in Settings, as its "Tray and panel" tab.
  desktopPage_ = new DesktopPage(catalog_, desktop_);
  connect(desktop_, &DesktopManager::aboutRequested, this, [this] {
    show();
    if (isMinimized()) showNormal();
    raise();
    activateWindow();
    showAbout();
  });
  connect(desktop_, &DesktopManager::pageRequested, this, [this](const QString& id) { present(id); });
  processor_ = new ProcessorPage(profile_, chips_);
  addPage({QStringLiteral("processor"), tr("Processor"), tr("Cores, clocks, caches and security"),
           QStringLiteral("cpu"), tr("Hardware"), processor_});
  memory_ = new MemoryPage(profile_, chips_);
  addPage({QStringLiteral("memory"), tr("Memory"), tr("Usage, modules, swap and compression"), QStringLiteral("memory"),
           tr("Hardware"), memory_});
  graphics_ = new GraphicsPage(profile_);
  addPage({QStringLiteral("graphics"), tr("Graphics"), tr("GPUs, clocks, temperatures and monitors"),
           QStringLiteral("gpu"), tr("Hardware"), graphics_});
  storage_ = new StoragePage(profile_, privileges_);
  addPage({QStringLiteral("storage"), tr("Storage"), tr("Drives, file systems, activity and health"),
           QStringLiteral("disk"), tr("Hardware"), storage_});
  network_ = new NetworkPage(profile_);
  addPage({QStringLiteral("network"), tr("Network"), tr("Connection, adapters, speed and Wi-Fi signal"),
           QStringLiteral("network"), tr("Hardware"), network_});
  board_ = new BoardPage(profile_, chips_);
  addPage({QStringLiteral("board"), tr("Motherboard"), tr("Board, firmware, boot and security"),
           QStringLiteral("board"), tr("Hardware"), board_});
  devices_ = new DevicesPage(profile_);
  addPage({QStringLiteral("devices"), tr("Devices"), tr("PCI and USB devices, drivers and links"),
           QStringLiteral("plug"), tr("Hardware"), devices_});
  power_ = new PowerPage(profile_, privileges_);
  addPage({QStringLiteral("power"), tr("Power"), tr("Battery, power draw and power saving"), QStringLiteral("bolt"),
           tr("Hardware"), power_});
  os_ = new OsPage(profile_);
  addPage({QStringLiteral("os"), tr("Operating system"), tr("Distribution, kernel, desktop, modules and boots"),
           QStringLiteral("os"), tr("Software"), os_});
  fanManager_ = new FanManager(chips_, privileges_, machine, this);
  fanManager_->setNames(sensorPrefs_->settings());
  fans_ = new FansPage(fanManager_, privileges_);
  connect(sensorPrefs_, &SensorPrefs::changed, this, [this] {
    sampler_->setCorrections(sensorPrefs_->settings());
    fanManager_->setNames(sensorPrefs_->settings());
  });
  connect(sensorPrefs_, &SensorPrefs::temperatureUnitChanged, fans_, &FansPage::updateTemperatureUnit);
  addPage({QStringLiteral("fans"), tr("Fans"), tr("Speeds, profiles and curves"), QStringLiteral("fan"), tr("Control"),
           fans_});
  diagnostics_ = new DiagnosticsPage(sampler_->fs(), profile_.nvmlStatus, privileges_);
  addPage({QStringLiteral("diagnostics"), tr("Diagnostics"), tr("Why a sensor is missing, and how to fix it"),
           QStringLiteral("diagnose"), tr("Tools"), scrolled(diagnostics_)});
  sensors_->setSuggestions(diagnostics_->problemCount());
  connect(diagnostics_, &DiagnosticsPage::problemsChanged, sensors_, &SensorsPage::setSuggestions);
  connect(sensors_, &SensorsPage::diagnosticsRequested, this, [this] { showPage(QStringLiteral("diagnostics")); });
  stability_ = new StabilityPage(catalog_, profile_, sampler_->fs());
  addPage({QStringLiteral("stability"), tr("Stability test"),
           tr("Full load on processor, memory and graphics card, every result checked"), QStringLiteral("flame"),
           tr("Tools"), stability_});
  benchmark_ = new BenchmarkPage(profile_, sampler_->fs());
  addPage({QStringLiteral("benchmark"), tr("Benchmarks"),
           tr("Memory, caches, processor, encryption and compression speed, compared with earlier runs"),
           QStringLiteral("stopwatch"), tr("Tools"), benchmark_});
  diskBenchmark_ = new DiskBenchmarkPage(profile_, privileges_);
  addPage({QStringLiteral("disk-benchmark"), tr("Disk benchmark"),
           tr("How fast a drive reads and writes, compared with earlier runs"), QStringLiteral("disk"), tr("Tools"),
           diskBenchmark_});
  score_ = new ScorePage(profile_, sampler_->fs(), [this] { return testRunning(); });
  addPage({QStringLiteral("score"), tr("Score"), tr("Points, to compare this computer with others"),
           QStringLiteral("podium"), tr("Tools"), score_});
  monitorTest_ = new MonitorTestPage(profile_);
  addPage({QStringLiteral("monitor-test"), tr("Monitor test"),
           tr("Patterns for brightness, contrast, gamma, geometry, dead pixels and motion"), QStringLiteral("display"),
           tr("Tools"), scrolled(monitorTest_)});
  report_ = new ReportPage(
      [this](const QStringList& parts) { return ReportBuilder(profile_, last_.get(), catalog_).build(parts); },
      [fs = sampler_->fs()] { return lhw::formatDebugFile(lhw::collectDebugFile(fs), LHWMON_VERSION); });
  addPage({QStringLiteral("report"), tr("Report"), tr("Everything on these pages, in one file"),
           QStringLiteral("report"), tr("Tools"), scrolled(report_)});
  settings_ = new SettingsPage(sensorPrefs_, logger_, history_, updates_, machine);
  auto* settingsTabs = new TabbedPage;
  settingsTabs->addTab(QStringLiteral("general"), tr("General"), settings_);
  settingsTabs->addTab(QStringLiteral("tray"), tr("Tray and panel"), desktopPage_, true);
  addPage({QStringLiteral("settings"), tr("Settings"),
           tr("Theme, language, start at login, tray and panel, copy of the settings and reset"),
           QStringLiteral("settings"), tr("Application"), settingsTabs});
  connect(settings_, &SettingsPage::expertRequested, this, &MainWindow::setExpert);
  connect(settings_, &SettingsPage::intervalChanged, this, [this](int ms) { sampler_->setInterval(ms); });
  // A restart (new language, reset) happens in main() once the window is gone.
  connect(settings_, &SettingsPage::restartRequested, desktop_, &DesktopManager::quit);

  // The programs are looked for while one of these is in sight.
  for (auto* card : findChildren<ProgramsCard*>()) {
    connect(card, &ProgramsCard::looked, this, [this, card](bool now) {
      if (now)
        inSight_.insert(card);
      else
        inSight_.remove(card);
      sampler_->setProgramsWanted(!inSight_.isEmpty());
    });
  }

  // Without a mouse: the arrows in the sidebar, and these from anywhere.
  for (const auto key : {QKeySequence::NextChild, QKeySequence::PreviousChild}) {
    auto* step = new QShortcut(QKeySequence(key), this);  // Ctrl+Tab, Ctrl+Shift+Tab
    connect(step, &QShortcut::activated, this, [this, key] {
      stepPage(key == QKeySequence::NextChild ? 1 : -1, true);
      stack_->currentWidget()->setFocus();  // its tabs and its scroll bar have the keys now
    });
  }
  new KeyboardFocus(this);
  new WrappedTips(this);

  statusLeft_ = new QLabel;
  statusBar()->addWidget(statusLeft_, 1);
  statusBar()->setSizeGripEnabled(false);
  statusLeft_->setContentsMargins(12, 0, 0, 0);
  statusLeft_->setStyleSheet(QStringLiteral("color: %1;").arg(c.faint.name()));

  setExpert(QSettings().value(QStringLiteral("ui/expert"), false).toBool());
  sampler_->setHelper(privileges_->client());
  connect(sampler_.get(), &Sampler::sampled, this, &MainWindow::onSnapshot);
  nav_->setCurrentItem(nav_->topLevelItem(0)->child(0));
  // Not the sidebar, the first in line: its focus is for who reaches for it.
  stack_->currentWidget()->setFocus();
}

MainWindow::~MainWindow() {
  for (auto* card : findChildren<ProgramsCard*>()) card->disconnect(this);  // they go after the sampler
  leaveSampler(std::move(sampler_));
}

void MainWindow::showAbout() {
  AboutDialog dialog(this);
  dialog.exec();
}

void MainWindow::present(const QString& page) {
  show();
  if (isMinimized()) showNormal();
  raise();
  activateWindow();
  if (!page.isEmpty()) showPage(page);
}

void MainWindow::showAtStart() {
  const DesktopSettings& s = desktop_->settings();
  if (s.startInTray && desktop_->trayShown()) return;
  if (!s.startInTray || !s.tray || !desktop_->trayExpected()) {
    show();
    return;
  }
  // At login the tray may come a little later than lhwmon.
  connect(
      desktop_, &DesktopManager::trayChanged, this,
      [this] {
        if (!desktop_->trayShown()) show();
      },
      Qt::SingleShotConnection);
}

void MainWindow::closeEvent(QCloseEvent* e) {
  if (desktop_->keepsRunning()) {
    hide();
    e->ignore();
    desktop_->hiddenToTray();
    return;
  }
  e->accept();
  // The panel is a window of its own: closing this one ends the app.
  QTimer::singleShot(0, qApp, &QApplication::quit);
}

bool MainWindow::eventFilter(QObject* watched, QEvent* e) {
  if (watched == nav_ && e->type() == QEvent::KeyPress) {
    switch (static_cast<QKeyEvent*>(e)->key()) {
      case Qt::Key_Up:
        stepPage(-1, false);
        return true;
      case Qt::Key_Down:
        stepPage(1, false);
        return true;
      case Qt::Key_Left:
      case Qt::Key_Right:  // would go to the names of the sections, which are no pages
        return true;
      default:
        break;
    }
  }
  return QMainWindow::eventFilter(watched, e);
}

void MainWindow::stepPage(int by, bool around) {
  QList<QTreeWidgetItem*> open;
  for (int g = 0; g < nav_->topLevelItemCount(); g++) {
    QTreeWidgetItem* group = nav_->topLevelItem(g);
    if (!group->isExpanded() && nav_->currentItem()->parent() != group) continue;
    for (int i = 0; i < group->childCount(); i++) open << group->child(i);
  }
  const auto count = open.size();
  auto next = open.indexOf(nav_->currentItem()) + by;
  if (around) next = (next + count) % count;
  if (next < 0 || next >= count) return;
  nav_->setCurrentItem(open[next]);
  // The name of the section too, when it is the first there.
  if (QTreeWidgetItem* group = open[next]->parent(); group->child(0) == open[next]) nav_->scrollToItem(group);
}

void MainWindow::updateAccess() {
  const auto& c = theme::colors();
  const auto state = privileges_->state();
  const bool elevated = state == Privileges::State::Elevated;
  if (state == Privileges::State::Starting) {
    access_->setText(tr("Waiting for authorisation…"));
    access_->setToolTip(tr("Enter the administrator password in the system dialog."));
  } else if (elevated) {
    access_->setText(privileges_->runningAsRoot() ? tr("Running as root") : tr("Administrator"));
    access_->setToolTip(privileges_->runningAsRoot()
                            ? tr("lhwmon runs as root: protected sensors, drive health and fan control are "
                                 "available.")
                            : tr("Protected sensors, drive health and fan control are available. Click to drop "
                                 "administrator access; fans go back to how they were."));
  } else {
    access_->setText(tr("Standard access"));
    access_->setToolTip(Privileges::available()
                            ? tr("Some readings (CPU package power, drive health) and fan control need "
                                 "administrator access. Click to authorise.")
                            : Privileges::unavailableReason());
  }
  access_->setIcon(
      icons::icon(elevated ? QStringLiteral("unlock") : QStringLiteral("lock"), elevated ? c.accent : c.muted, c.text));
  access_->setEnabled(state != Privileges::State::Starting);
  access_->setProperty("elevated", elevated);
  access_->style()->unpolish(access_);
  access_->style()->polish(access_);
}

QWidget* MainWindow::buildSidebar() {
  const auto& c = theme::colors();
  auto* side = new QWidget;
  side->setObjectName(QStringLiteral("Sidebar"));
  side->setAttribute(Qt::WA_StyledBackground, true);
  side->setFixedWidth(250);
  auto* v = new QVBoxLayout(side);
  v->setContentsMargins(14, 20, 6, 14);
  v->setSpacing(14);

  auto* brand = new QHBoxLayout;
  brand->setSpacing(10);
  auto* logo = new QLabel;
  logo->setPixmap(QIcon(QStringLiteral(":/icons/app.svg")).pixmap(36, 36));
  auto* names = new QVBoxLayout;
  names->setSpacing(0);
  auto* name = new QLabel(QStringLiteral("lhwmon"));
  name->setObjectName(QStringLiteral("Brand"));
  auto* sub = new QLabel(tr("Linux hardware monitor"));
  sub->setObjectName(QStringLiteral("BrandSub"));
  names->addWidget(name);
  names->addWidget(sub);
  brand->addWidget(logo);
  brand->addLayout(names, 1);
  v->addLayout(brand);

  nav_ = new NavTree;
  nav_->setObjectName(QStringLiteral("NavTree"));
  nav_->setHeaderHidden(true);
  nav_->setRootIsDecorated(false);
  nav_->setIndentation(0);
  nav_->setIconSize(QSize(18, 18));
  nav_->setFocusPolicy(Qt::TabFocus);
  nav_->setAccessibleName(tr("Pages"));
  nav_->installEventFilter(this);
  nav_->setExpandsOnDoubleClick(false);
  connect(nav_, &QTreeWidget::itemClicked, this, [this](QTreeWidgetItem* item) {
    if (item && item->parent() == nullptr) setGroupOpen(item, !item->isExpanded(), true);
  });
  connect(nav_, &QTreeWidget::currentItemChanged, this, [this](QTreeWidgetItem* item) {
    if (!item) return;
    const QString id = item->data(0, Qt::UserRole).toString();
    if (id.isEmpty()) {  // group header: jump to its first page
      if (item->childCount() > 0) nav_->setCurrentItem(item->child(0));
      return;
    }
    for (const Page& p : pages_) {
      if (p.id != id) continue;
      if (stack_->currentWidget() != p.widget) {
        stack_->setCurrentWidget(p.widget);
        fadeIn(p.widget);
      }
      title_->setText(p.title);
      subtitle_->setText(p.subtitle);
    }
  });
  v->addWidget(nav_, 1);

  // Basic / Expert switch.
  auto* mode = new QWidget;
  mode->setObjectName(QStringLiteral("ModeSwitch"));
  mode->setAttribute(Qt::WA_StyledBackground, true);
  auto* ml = new QHBoxLayout(mode);
  ml->setContentsMargins(3, 3, 3, 3);
  ml->setSpacing(2);
  auto* pill = new SlidingPill(mode, 8);
  const auto modeButton = [&](const QString& text, const QString& tip) {
    auto* b = new QToolButton;
    b->setObjectName(QStringLiteral("ModeButton"));
    b->setText(text);
    b->setToolTip(tip);
    b->setCheckable(true);
    b->setAutoExclusive(true);
    b->setCursor(Qt::PointingHandCursor);
    b->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    ml->addWidget(b);
    pill->follow(b);
    return b;
  };
  basicButton_ = modeButton(tr("Basic"), tr("The essentials: live overview, temperatures and fans"));
  expertButton_ = modeButton(tr("Expert"), tr("Everything: all tabs, every sensor channel, technical details"));
  connect(basicButton_, &QToolButton::clicked, this, [this] { setExpert(false); });
  connect(expertButton_, &QToolButton::clicked, this, [this] { setExpert(true); });
  auto* modeRow = new QHBoxLayout;
  modeRow->setContentsMargins(4, 0, 12, 0);
  modeRow->setSpacing(6);
  modeRow->addWidget(mode, 1);
  v->addLayout(modeRow);

  auto* foot = new QHBoxLayout;
  foot->setContentsMargins(6, 0, 12, 0);
  // Version: opens About.
  auto* about = new QToolButton;
  about->setObjectName(QStringLiteral("AboutButton"));
  about->setText(QStringLiteral("v%1").arg(QApplication::applicationVersion()));
  about->setIcon(icons::icon(QStringLiteral("info"), c.faint, c.text));
  about->setIconSize(QSize(14, 14));
  about->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
  about->setToolTip(tr("About lhwmon: version, links, support"));
  about->setCursor(Qt::PointingHandCursor);
  connect(about, &QToolButton::clicked, this, &MainWindow::showAbout);
  foot->addWidget(about);
  foot->addStretch();
  bell_ = new QToolButton;
  bell_->setObjectName(QStringLiteral("UpdateBell"));
  bell_->setIconSize(QSize(16, 16));
  bell_->setCursor(Qt::PointingHandCursor);
  connect(bell_, &QToolButton::clicked, this, &MainWindow::showUpdateMenu);
  foot->addWidget(bell_);
  v->addLayout(foot);
  updates_ = new UpdateChecker(profile_.os, this);
  connect(updates_, &UpdateChecker::changed, this, &MainWindow::updateBell);
  if (updates_->installKind() == lhw::InstallKind::AppImage) {
    updater_ = new AppImageUpdater(QString::fromStdString(app::launchContext().appImage), lhw::updateKey(), this);
    connect(updater_, &AppImageUpdater::changed, this, &MainWindow::updateBell);
    connect(updater_, &AppImageUpdater::ready, this, &MainWindow::onUpdateReady);
    connect(updater_, &AppImageUpdater::failed, this, [this](const QString& reason) {
      auto* box = new QMessageBox(QMessageBox::Warning, tr("Update"), reason, QMessageBox::Ok, this);
      box->setInformativeText(tr("lhwmon %1 is still in place, as it was.").arg(QApplication::applicationVersion()));
      box->setTextFormat(Qt::PlainText);
      box->setAttribute(Qt::WA_DeleteOnClose);
      box->open();
    });
  }
  updateBell();
  return side;
}

void MainWindow::startUpdateChecks() { updates_->start(); }

void MainWindow::updateBell() {
  const auto& c = theme::colors();
  const auto state = updater_ ? updater_->state() : AppImageUpdater::State::Idle;
  const bool updating = state != AppImageUpdater::State::Idle;
  const bool lit = updating || updates_->announced();
  QString tip = lit ? tr("lhwmon %1 is available").arg(updates_->version()) : tr("Updates");
  QString text = lit ? QStringLiteral("v%1").arg(updates_->version()) : QString();
  if (updating) {
    tip = state == AppImageUpdater::State::Ready         ? tr("lhwmon %1 is ready: restart to use it")
          : state == AppImageUpdater::State::Downloading ? tr("Downloading lhwmon %1")
                                                         : tr("Trying lhwmon %1");
    tip = tip.arg(updater_->version());
    text = state == AppImageUpdater::State::Ready ? tr("Restart")
           : updater_->percent() >= 0             ? QStringLiteral("%1 %").arg(updater_->percent())
                                                  : QStringLiteral("…");
  }
  bell_->setIcon(icons::icon(QStringLiteral("bell"), lit ? c.accent : c.faint, lit ? c.accent : c.text));
  bell_->setText(text);
  bell_->setToolButtonStyle(lit ? Qt::ToolButtonTextBesideIcon : Qt::ToolButtonIconOnly);
  bell_->setToolTip(tip);
  bell_->setAccessibleName(tip);
  bell_->setProperty("lit", lit);
  bell_->style()->unpolish(bell_);
  bell_->style()->polish(bell_);
}

void MainWindow::showUpdateMenu() {
  QMenu menu(this);
  const auto note = [&menu](const QString& text) { menu.addAction(text)->setEnabled(false); };
  const auto open = [&menu, this](const QString& text, const QString& url) {
    menu.addAction(text, this, [url] { QDesktopServices::openUrl(QUrl(url)); });
  };
  if (updater_ && updater_->state() != AppImageUpdater::State::Idle) {
    note(bell_->toolTip());
    menu.addSeparator();
    if (updater_->state() == AppImageUpdater::State::Ready)
      menu.addAction(tr("Restart to update"), this, &MainWindow::finishUpdate);
    menu.addAction(tr("Cancel the update"), updater_, &AppImageUpdater::cancel);
    menu.exec(bell_->mapToGlobal(QPoint(0, -menu.sizeHint().height() - 4)));
    return;
  }
  if (updates_->newer()) {
    note(tr("lhwmon %1 is available").arg(updates_->version()));
    const QString command = updates_->command();
    // A single & would be taken for a shortcut.
    if (!command.isEmpty())
      note(tr("Install it with: %1").arg(QString(command).replace(QLatin1Char('&'), QStringLiteral("&&"))));
    const bool replaces = updater_ && updates_->selfUpdate();
    const QString obstacle = replaces ? updater_->obstacle() : QString();
    if (!obstacle.isEmpty()) note(obstacle);
    menu.addSeparator();
    if (replaces && obstacle.isEmpty()) menu.addAction(tr("Update and restart…"), this, &MainWindow::confirmUpdate);
    if (!command.isEmpty())
      menu.addAction(tr("Copy the command"), this, [command] { QGuiApplication::clipboard()->setText(command); });
    if (const QString file = updates_->fileName(); !file.isEmpty())
      open(tr("Download %1").arg(file), updates_->fileUrl());
    open(tr("Release page: what's new and every download"), updates_->pageUrl());
    if (updates_->announced()) menu.addAction(tr("Skip this version"), updates_, &UpdateChecker::skip);
  } else if (updates_->lastCheck() > 0) {
    note(tr("lhwmon is up to date"));
    note(tr("Checked: %1")
             .arg(QLocale().toString(QDateTime::fromSecsSinceEpoch(updates_->lastCheck()), QLocale::ShortFormat)));
  } else {
    note(tr("Not checked yet"));
  }
  menu.addSeparator();
  auto* now = menu.addAction(updates_->checking() ? tr("Checking…") : tr("Check now"), this, [this] {
    // Asked for: the answer is told, whatever it is.
    connect(
        updates_, &UpdateChecker::finished, this,
        [this] {
          statusBar()->showMessage(!updates_->error().isEmpty()
                                       ? tr("Could not check for updates: %1").arg(updates_->error())
                                   : updates_->newer() ? tr("lhwmon %1 is available").arg(updates_->version())
                                                       : tr("lhwmon is up to date"),
                                   8000);
        },
        Qt::SingleShotConnection);
    updates_->check();
  });
  now->setEnabled(!updates_->checking());
  // Above the bell, which sits at the bottom of the window.
  menu.exec(bell_->mapToGlobal(QPoint(0, -menu.sizeHint().height() - 4)));
}

QString MainWindow::testRunning() const {
  if (stability_->running()) return tr("A stability test is running.");
  if (benchmark_->running() || diskBenchmark_->running()) return tr("A benchmark is running.");
  return {};
}

QString MainWindow::busyWith() const {
  if (const QString test = testRunning(); !test.isEmpty()) return test;
  if (score_->running()) return tr("A score is being taken.");
  if (fanManager_->calibratingChannel() >= 0) return tr("A fan is being calibrated.");
  if (logger_->running()) return tr("Sensors are being recorded.");
  if (QApplication::activeModalWidget()) return tr("A dialog is open.");
  return {};
}

void MainWindow::confirmUpdate() {
  const auto update = updates_->selfUpdate();
  if (!updater_ || !update) return;
  QMessageBox box(QMessageBox::Question, tr("Update"), tr("Update to lhwmon %1?").arg(updates_->version()),
                  QMessageBox::Cancel, this);
  QString text = tr("The new version is downloaded from GitHub, its signature is checked, then it takes the place of "
                    "%1 and lhwmon starts again. The current version stays next to it as %2.")
                     .arg(QFileInfo(updater_->file()).fileName(), QFileInfo(updater_->backup()).fileName());
  if (privileges_->state() == Privileges::State::Elevated && !privileges_->runningAsRoot())
    text += QStringLiteral("\n\n") +
            tr("Fans go back to how the firmware runs them until you give administrator access again.");
  box.setInformativeText(text);
  box.setTextFormat(Qt::PlainText);
  auto* ok = box.addButton(tr("Update and restart"), QMessageBox::AcceptRole);
  box.setDefaultButton(ok);
  box.exec();
  if (box.clickedButton() == ok) updater_->start(updates_->version(), *update);
}

void MainWindow::onUpdateReady() {
  // Nothing under way is cut short: then the user says when.
  if (const QString busy = busyWith(); !busy.isEmpty()) {
    statusBar()->showMessage(
        busy + QLatin1Char(' ') + tr("The update is ready: restart from the bell when it is done."), 15000);
    return;
  }
  finishUpdate();
}

void MainWindow::finishUpdate() {
  if (const QString busy = busyWith(); !busy.isEmpty()) {
    if (QMessageBox::question(this, tr("Update"), busy + QLatin1Char(' ') + tr("Stop it and restart now?")) !=
        QMessageBox::Yes)
      return;
  }
  QString error;
  if (!updater_->install(&error)) {
    if (!error.isEmpty()) QMessageBox::warning(this, tr("Update"), error);
    return;
  }
  if (updater_->extractAndRun()) qputenv("APPIMAGE_EXTRACT_AND_RUN", "1");
  app::requestRestart();
  desktop_->quit();
}

void MainWindow::addPage(const Page& page) {
  const auto& c = theme::colors();
  pages_.push_back(page);
  stack_->addWidget(page.widget);
  nameFields(page.widget);

  QTreeWidgetItem* group = nullptr;
  for (int i = 0; i < nav_->topLevelItemCount(); i++) {
    if (nav_->topLevelItem(i)->text(0) == page.group.toUpper()) group = nav_->topLevelItem(i);
  }
  if (!group) {
    group = new QTreeWidgetItem(nav_, {page.group.toUpper()});
    group->setFlags(Qt::ItemIsEnabled);
    QFont f = group->font(0);
    f.setPointSizeF(f.pointSizeF() * 0.8);
    f.setBold(true);
    f.setLetterSpacing(QFont::AbsoluteSpacing, 1);
    group->setFont(0, f);
    group->setForeground(0, c.faint);
    group->setData(0, Qt::UserRole + 1, page.id);
    group->setToolTip(0, tr("Click to close or open this section"));
  }
  auto* item = new QTreeWidgetItem(group, {page.title});
  item->setData(0, Qt::UserRole, page.id);
  item->setIcon(0, icons::icon(page.icon, c.muted, c.accent));
  const QStringList closed = QSettings().value(QStringLiteral("ui/closedGroups")).toStringList();
  setGroupOpen(group, !closed.contains(group->data(0, Qt::UserRole + 1).toString()), false);
}

void MainWindow::setGroupOpen(QTreeWidgetItem* group, bool open, bool remember) {
  const auto& c = theme::colors();
  group->setExpanded(open);
  group->setIcon(0, icons::icon(open ? QStringLiteral("chevron-down") : QStringLiteral("chevron-right"), c.faint));
  if (!remember) return;
  QSettings settings;
  QStringList closed = settings.value(QStringLiteral("ui/closedGroups")).toStringList();
  const QString key = group->data(0, Qt::UserRole + 1).toString();
  closed.removeAll(key);
  if (!open) closed.append(key);
  if (closed.isEmpty())
    settings.remove(QStringLiteral("ui/closedGroups"));
  else
    settings.setValue(QStringLiteral("ui/closedGroups"), closed);
}

bool MainWindow::writeReport(const QString& file, bool privacy, QString* error) const {
  lhw::ReportFormat format{};
  if (!lhw::reportFormatFromExtension(QFileInfo(file).suffix().toStdString(), &format)) {
    if (error) *error = tr("Unknown report format: use .html, .txt or .json");
    return false;
  }
  const lhw::Report report = ReportBuilder(profile_, last_.get(), catalog_).build();
  const QByteArray data = QByteArray::fromStdString(lhw::renderReport(report, format, ReportBuilder::options(privacy)));
  QSaveFile out(file);
  if (!out.open(QIODevice::WriteOnly) || out.write(data) != data.size() || !out.commit()) {
    if (error) *error = out.errorString();
    return false;
  }
  return true;
}

QStringList MainWindow::pageIds() {
  return {QStringLiteral("summary"),        QStringLiteral("sensors"),   QStringLiteral("graphs"),
          QStringLiteral("logging"),        QStringLiteral("alerts"),    QStringLiteral("processor"),
          QStringLiteral("memory"),         QStringLiteral("graphics"),  QStringLiteral("storage"),
          QStringLiteral("network"),        QStringLiteral("board"),     QStringLiteral("devices"),
          QStringLiteral("power"),          QStringLiteral("os"),        QStringLiteral("fans"),
          QStringLiteral("diagnostics"),    QStringLiteral("stability"), QStringLiteral("benchmark"),
          QStringLiteral("disk-benchmark"), QStringLiteral("score"),     QStringLiteral("monitor-test"),
          QStringLiteral("report"),         QStringLiteral("settings")};
}

bool MainWindow::showPage(const QString& id) {
  // Tray and panel was a page of its own before it moved into Settings.
  const QString target = id == QLatin1String("desktop") ? QStringLiteral("settings/tray") : id;
  const QString page = target.section(QLatin1Char('/'), 0, 0);
  const QString tab = target.section(QLatin1Char('/'), 1);
  for (int g = 0; g < nav_->topLevelItemCount(); g++) {
    QTreeWidgetItem* group = nav_->topLevelItem(g);
    for (int i = 0; i < group->childCount(); i++) {
      if (group->child(i)->data(0, Qt::UserRole).toString() != page) continue;
      if (!group->isExpanded()) setGroupOpen(group, true, true);
      nav_->setCurrentItem(group->child(i));
      if (tab.isEmpty()) return true;
      for (const Page& p : pages_) {
        if (auto* tabbed = qobject_cast<TabbedPage*>(p.widget); tabbed && p.id == page) return tabbed->showTab(tab);
      }
      return false;
    }
  }
  return false;
}

void MainWindow::setExpert(bool expert) {
  expert_ = expert;
  (expert ? expertButton_ : basicButton_)->setChecked(true);
  sensors_->setExpert(expert);
  processor_->setExpert(expert);
  memory_->setExpert(expert);
  graphics_->setExpert(expert);
  storage_->setExpert(expert);
  network_->setExpert(expert);
  devices_->setExpert(expert);
  power_->setExpert(expert);
  os_->setExpert(expert);
  board_->setExpert(expert);
  fans_->setExpert(expert);
  logging_->setExpert(expert);
  alertsPage_->setExpert(expert);
  desktopPage_->setExpert(expert);
  diagnostics_->setExpert(expert);
  stability_->setExpert(expert);
  benchmark_->setExpert(expert);
  diskBenchmark_->setExpert(expert);
  score_->setExpert(expert);
  monitorTest_->setExpert(expert);
  report_->setExpert(expert);
  settings_->setExpert(expert);
  QSettings().setValue(QStringLiteral("ui/expert"), expert);
}

void MainWindow::takeOver(const DeviceChanges& changes) {
  profile_.apply(changes);
  if (!changes.newChips.empty()) {
    chips_.insert(chips_.end(), changes.newChips.begin(), changes.newChips.end());
    sensors_->chipsAdded();
    processor_->chipsAdded(chips_);
    memory_->chipsAdded(chips_);
    board_->chipsAdded(chips_);
    fanManager_->addChips(changes.newChips);
    fanManager_->setNames(sensorPrefs_->settings());
    diagnostics_->refresh();  // one of its fixes may be what brought them
  }
  if (!changes.newChips.empty() || changes.networks || changes.storage) catalog_->devicesAdded(profile_);
  if (!changes.newChips.empty() || changes.storage || changes.networks) summary_->devicesChanged(chips_);
  if (changes.storage) {
    storage_->drivesChanged();
    diskBenchmark_->drivesChanged();
  }
  if (changes.networks) network_->interfacesChanged();
  if (changes.pciDevices) devices_->pciChanged();
  if (changes.monitors) graphics_->monitorsChanged();
  if (changes.cpus || changes.cpuPower) processor_->processorChanged();
  if (changes.cpus) stability_->coresChanged();
}

void MainWindow::onSnapshot(const Snapshot& s) {
  if (s.changes) takeOver(*s.changes);
  if (last_)
    *last_ = s;
  else
    last_ = std::make_unique<Snapshot>(s);
  catalog_->update(s);
  summary_->onSnapshot(s);
  sensors_->onSnapshot(s);
  history_->onSnapshot();
  graphs_->onSnapshot();
  logger_->onSnapshot();
  alerts_->onSnapshot();
  alertsPage_->onSnapshot();
  desktop_->onSnapshot();
  desktopPage_->onSnapshot();
  processor_->onSnapshot(s);
  memory_->onSnapshot(s);
  graphics_->onSnapshot(s);
  storage_->onSnapshot(s);
  network_->onSnapshot(s);
  devices_->onSnapshot(s);
  power_->onSnapshot(s);
  os_->onSnapshot(s);
  fanManager_->onSnapshot(s);
  stability_->onSnapshot(s);
  sampler_->setGpuPauses(!stability_->running() && !fanManager_->followsGraphicsCard());
  int sensors = 0, chips = 0;
  for (size_t c = 0; c < chips_.size() && c < s.hwmon.size(); c++) {
    if (s.hwmon[c].empty()) continue;  // unplugged
    chips++;
    sensors += static_cast<int>(chips_[c].sensors.size());
  }
  statusLeft_->setText(
      tr("%1 on %2  ·  updated %3")
          .arg(tr("%n sensor(s)", nullptr, sensors), tr("%n chip(s)", nullptr, chips),
               QDateTime::fromMSecsSinceEpoch(s.msecsSinceEpoch).toString(QStringLiteral("HH:mm:ss"))));
}
