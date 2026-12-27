#include "Desktop.h"

#include <QAction>
#include <QApplication>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusServiceWatcher>
#include <QGuiApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocale>
#include <QMenu>
#include <QPainter>
#include <QPainterPath>
#include <QScreen>
#include <QSettings>
#include <QSystemTrayIcon>
#include <QTimer>
#include <QWidget>
#include <cmath>

#include "../core/Format.h"  // lhw::formatCompact
#include "AlertManager.h"
#include "Channels.h"
#include "CompactPanel.h"
#include "Format.h"
#include "SensorLogger.h"
#include "Theme.h"

namespace {

// The session bus name of the tray: all there is on Wayland, and on X11 what
// today's panels prefer to the older kind.
const char* const kTrayService = "org.kde.StatusNotifierWatcher";
// How long the desktop may take to show its tray after the login, and how
// long the older kind waits for a panel to take the name above.
constexpr int kTrayWaitMs = 15000;
constexpr int kOldTrayMs = 3000;

// "wayland", or "wayland-egl" when it was asked for by that name.
bool onWayland() { return QGuiApplication::platformName().startsWith(QLatin1String("wayland")); }

}  // namespace

QByteArray DesktopSettings::toJson() const {
  QJsonObject o;
  o[QStringLiteral("tray")] = tray;
  o[QStringLiteral("trayChannel")] = trayChannel;
  o[QStringLiteral("closeToTray")] = closeToTray;
  o[QStringLiteral("startInTray")] = startInTray;
  o[QStringLiteral("panelChannels")] = QJsonArray::fromStringList(panelChannels);
  o[QStringLiteral("panelUsual")] = panelUsual;
  o[QStringLiteral("panelAtStart")] = panelAtStart;
  o[QStringLiteral("panelOnTop")] = panelOnTop;
  o[QStringLiteral("panelRow")] = panelRow;
  o[QStringLiteral("panelScale")] = panelScale;
  o[QStringLiteral("panelOpacity")] = panelOpacity;
  o[QStringLiteral("panelX")] = panelPos.x();
  o[QStringLiteral("panelY")] = panelPos.y();
  return QJsonDocument(o).toJson(QJsonDocument::Compact);
}

DesktopSettings DesktopSettings::fromJson(const QByteArray& json) {
  const QJsonObject o = QJsonDocument::fromJson(json).object();
  DesktopSettings s;
  s.tray = o.value(QStringLiteral("tray")).toBool(true);
  s.trayChannel = o.value(QStringLiteral("trayChannel")).toString();
  s.closeToTray = o.value(QStringLiteral("closeToTray")).toBool(false);
  s.startInTray = o.value(QStringLiteral("startInTray")).toBool(false);
  for (const auto& v : o.value(QStringLiteral("panelChannels")).toArray()) s.panelChannels << v.toString();
  s.panelUsual = o.value(QStringLiteral("panelUsual")).toBool(false);
  s.panelAtStart = o.value(QStringLiteral("panelAtStart")).toBool(false);
  s.panelOnTop = o.value(QStringLiteral("panelOnTop")).toBool(true);
  s.panelRow = o.value(QStringLiteral("panelRow")).toBool(false);
  s.panelScale = qBound(0, o.value(QStringLiteral("panelScale")).toInt(1), 2);
  s.panelOpacity = qBound(20, o.value(QStringLiteral("panelOpacity")).toInt(90), 100);
  s.panelPos = {o.value(QStringLiteral("panelX")).toInt(-1), o.value(QStringLiteral("panelY")).toInt(-1)};
  return s;
}

QIcon readingIcon(const QString& text, const QColor& color) {
  QIcon icon;
  for (const int size : {16, 22, 24, 32, 48, 64}) {
    QPixmap pm(size, size);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::TextAntialiasing);
    QPainterPath tile;
    tile.addRoundedRect(QRectF(0, 0, size, size), size * 0.2, size * 0.2);
    p.fillPath(tile, color);
    // The largest bold font that fits the tile.
    QFont f = QApplication::font();
    f.setBold(true);
    f.setLetterSpacing(QFont::PercentageSpacing, 92);
    const double maxW = size * 0.94, maxH = size * 0.78;
    for (int px = size * 3 / 4; px > 5; px--) {
      f.setPixelSize(px);
      const QFontMetricsF fm(f);
      if (fm.horizontalAdvance(text) <= maxW && fm.capHeight() * 1.25 <= maxH) break;
    }
    p.setFont(f);
    p.setPen(color.lightnessF() > 0.6 ? QColor(0x10, 0x14, 0x1c) : Qt::white);
    p.drawText(QRectF(0, 0, size, size), Qt::AlignCenter, text);
    p.end();
    icon.addPixmap(pm);
  }
  return icon;
}

DesktopManager::DesktopManager(ChannelCatalog* catalog, AlertManager* alerts, SensorLogger* logger, QString machineKey,
                               QWidget* window)
    : QObject(window),
      catalog_(catalog),
      alerts_(alerts),
      logger_(logger),
      machineKey_(std::move(machineKey)),
      window_(window) {
  const QByteArray json = QSettings().value(QStringLiteral("desktop/") + machineKey_).toByteArray();
  if (json.isEmpty()) {
    // First visit: the processor temperature in the tray, the usual figures on the panel.
    if (const int cpu = catalog_->cpuTemperature(); cpu >= 0)
      settings_.trayChannel = catalog_->channels()[static_cast<size_t>(cpu)].id;
    settings_.panelUsual = true;
  } else {
    settings_ = DesktopSettings::fromJson(json);
  }
  if (settings_.panelUsual) settings_.panelChannels = catalog_->defaultChannels();

  panel_ = new CompactPanel(catalog_);
  connect(panel_, &CompactPanel::openRequested, this, &DesktopManager::showWindow);
  connect(panel_, &CompactPanel::chooseRequested, this,
          [this] { emit pageRequested(QStringLiteral("settings/tray")); });
  connect(panel_, &CompactPanel::closeRequested, this, [this] { showPanel(false); });
  connect(panel_, &CompactPanel::onTopToggled, this, [this](bool on) {
    DesktopSettings s = settings_;
    s.panelOnTop = on;
    setSettings(s);
  });
  connect(catalog_, &ChannelCatalog::namesChanged, this, [this] { updateTray(true); });
  connect(catalog_, &ChannelCatalog::appeared, this, &DesktopManager::followUsual);
  connect(alerts_, &AlertManager::stateChanged, this, [this] { updateTray(); });
  connect(logger_, &SensorLogger::stateChanged, this, [this] {
    if (recordAction_) recordAction_->setText(logger_->running() ? tr("Stop recording") : tr("Start recording"));
  });
  applyPanel();
  // Whenever it comes: with a panel started again, or an extension that adds
  // the tray to the desktop.
  auto* service = new QDBusServiceWatcher(QLatin1String(kTrayService), QDBusConnection::sessionBus(),
                                          QDBusServiceWatcher::WatchForRegistration, this);
  connect(service, &QDBusServiceWatcher::serviceRegistered, this, [this] {
    mayAskQt_ = true;
    if (!trayAvailable_) lookForTray();
  });
  trayWait_ = new QTimer(this);
  trayWait_->setInterval(500);
  connect(trayWait_, &QTimer::timeout, this, &DesktopManager::lookForTray);
  waited_.start();
  lookForTray();
  if (settings_.panelAtStart) showPanel(true);
}

DesktopManager::~DesktopManager() {
  // Where the panel was, for next time (X11; Wayland does not tell).
  if (panel_->isVisible() && !onWayland()) {
    settings_.panelPos = panel_->pos();
    save();
  }
  delete panel_;
  delete menu_;
}

bool DesktopManager::trayExpected() const { return trayWait_->isActive(); }

void DesktopManager::lookForTray() {
  const bool wayland = onWayland();
  const bool desktop = wayland || QGuiApplication::platformName() == QLatin1String("xcb");
  // Qt 6.4 looks for the service once and keeps to what it found: it must
  // not be asked too early. On X11 it then falls back to the older kind of
  // tray, which it does look for every time.
  if (!mayAskQt_) {
    const QDBusConnectionInterface* bus = QDBusConnection::sessionBus().interface();
    const auto there = bus ? bus->isServiceRegistered(QLatin1String(kTrayService)) : QDBusReply<bool>();
    mayAskQt_ = !desktop || (there.isValid() && there.value()) || (!wayland && waited_.elapsed() >= kOldTrayMs);
  }
  trayAvailable_ = mayAskQt_ && QSystemTrayIcon::isSystemTrayAvailable();
  if (!trayAvailable_ && desktop && waited_.elapsed() < kTrayWaitMs) {
    if (!trayWait_->isActive()) trayWait_->start();
    return;
  }
  trayWait_->stop();
  applyTray();
  emit trayChanged();
}

bool DesktopManager::trayShown() const { return tray_ && tray_->isVisible(); }

void DesktopManager::quit() {
  quitting_ = true;
  QApplication::quit();
}

bool DesktopManager::keepsRunning() const { return !quitting_ && settings_.closeToTray && trayShown(); }

void DesktopManager::hiddenToTray() {
  QSettings q;
  if (q.value(QStringLiteral("desktop/toldAboutTray"), false).toBool() || !tray_) return;
  q.setValue(QStringLiteral("desktop/toldAboutTray"), true);
  tray_->showMessage(tr("lhwmon is still running"),
                     tr("It keeps watching sensors and alerts from the tray. Click the icon to open it again; "
                        "quit from its menu."),
                     QIcon(QStringLiteral(":/icons/app.svg")), 8000);
}

void DesktopManager::setSettings(const DesktopSettings& settings) {
  const bool panelChanged = settings.panelChannels != settings_.panelChannels;
  settings_ = settings;
  save();
  applyTray();
  applyPanel();
  if (panelChanged) updateTray(true);
  emit settingsChanged();
}

void DesktopManager::followUsual() {
  if (!settings_.panelUsual) return;
  const QStringList ids = catalog_->defaultChannels();
  if (ids == settings_.panelChannels) return;
  settings_.panelChannels = ids;
  applyPanel();
  updateTray(true);
  emit settingsChanged();
}

void DesktopManager::save() const {
  QSettings().setValue(QStringLiteral("desktop/") + machineKey_, settings_.toJson());
}

void DesktopManager::buildMenu() {
  menu_ = new QMenu;
  windowAction_ = menu_->addAction(tr("Open lhwmon"), this, &DesktopManager::toggleWindow);
  panelAction_ = menu_->addAction(tr("Compact panel"));
  panelAction_->setCheckable(true);
  connect(panelAction_, &QAction::triggered, this, [this](bool on) { showPanel(on); });
  menu_->addSeparator();
  recordAction_ = menu_->addAction(logger_->running() ? tr("Stop recording") : tr("Start recording"), this, [this] {
    if (logger_->running())
      logger_->stop();
    else
      logger_->start();
  });
  menu_->addAction(tr("Tray and panel settings…"), this,
                   [this] { emit pageRequested(QStringLiteral("settings/tray")); });
  menu_->addAction(tr("About lhwmon"), this, &DesktopManager::aboutRequested);
  menu_->addSeparator();
  menu_->addAction(tr("Quit lhwmon"), this, &DesktopManager::quit);
  connect(menu_, &QMenu::aboutToShow, this, [this] {
    windowAction_->setText(window_->isVisible() && !window_->isMinimized() ? tr("Hide lhwmon") : tr("Open lhwmon"));
    panelAction_->setChecked(panelShown());
    recordAction_->setEnabled(logger_->running() || !logger_->settings().channels.isEmpty());
  });
}

void DesktopManager::applyTray() {
  if (!settings_.tray || !trayAvailable_) {
    if (tray_) tray_->hide();
    return;
  }
  if (!tray_) {
    buildMenu();
    tray_ = new QSystemTrayIcon(this);
    tray_->setContextMenu(menu_);
    connect(tray_, &QSystemTrayIcon::activated, this, [this](QSystemTrayIcon::ActivationReason why) {
      if (why == QSystemTrayIcon::Trigger)
        toggleWindow();
      else if (why == QSystemTrayIcon::MiddleClick)
        showPanel(!panelShown());
    });
  }
  updateTray(true);
  tray_->show();
}

void DesktopManager::applyPanel() {
  panel_->setRow(settings_.panelRow);
  panel_->setScale(settings_.panelScale);
  panel_->setOpacity(settings_.panelOpacity);
  panel_->setOnTop(settings_.panelOnTop);
  panel_->setChannels(settings_.panelChannels);
}

bool DesktopManager::panelShown() const { return panel_->isVisible(); }

void DesktopManager::showPanel(bool show) {
  if (show == panelShown()) return;
  const bool x11 = !onWayland();
  if (show) {
    QPoint pos = settings_.panelPos;
    if (x11) {
      // Back where it was if that is still on a screen, else the top right corner.
      if (pos.x() < 0 || !QGuiApplication::screenAt(pos)) {
        const QRect area = QGuiApplication::primaryScreen()->availableGeometry();
        pos = {area.right() - panel_->sizeHint().width() - 24, area.top() + 24};
      }
      panel_->move(pos);
    }
    panel_->refresh();
    panel_->show();
  } else {
    if (x11) {
      settings_.panelPos = panel_->pos();
      save();
    }
    panel_->hide();
  }
  emit panelShownChanged(show);
}

void DesktopManager::showWindow() {
  window_->show();
  if (window_->isMinimized()) window_->showNormal();
  window_->raise();
  window_->activateWindow();
}

void DesktopManager::toggleWindow() {
  if (window_->isVisible() && !window_->isMinimized())
    window_->hide();
  else
    showWindow();
}

QIcon DesktopManager::trayIcon() const { return tray_ ? tray_->icon() : QIcon(); }

void DesktopManager::onSnapshot() {
  if (panel_->isVisible()) {
    panel_->setRaised(alerts_->raisedChannels());
    panel_->refresh();
  }
  updateTray();
}

void DesktopManager::updateTray(bool force) {
  if (!tray_ || !settings_.tray) return;
  const auto& c = theme::colors();
  const auto& channels = catalog_->channels();
  const auto& values = catalog_->values();
  const auto valueAt = [&](int i) {
    return i >= 0 && static_cast<size_t>(i) < values.size() ? values[static_cast<size_t>(i)] : NAN;
  };
  const QStringList raised = alerts_->raisedChannels();

  // The icon: the chosen reading, red while any alert is raised.
  const int index = settings_.trayChannel.isEmpty() ? -1 : catalog_->indexOf(settings_.trayChannel);
  QString text;
  if (index >= 0) {
    const auto& ch = channels[static_cast<size_t>(index)];
    double v = valueAt(index);
    const bool temp = ch.unit == QLatin1String("temp");
    if (temp && std::isfinite(v)) v = fmt::temperatureValue(v);
    const char point = QLocale().decimalPoint().at(0).toLatin1();
    text = QString::fromStdString(lhw::formatCompact(v, 3, point ? point : '.'));
    if (temp && text.size() <= 2 && std::isfinite(v)) text += QStringLiteral("°");
  }
  const QColor tile = raised.isEmpty() ? c.accent.darker(135) : c.danger;
  const QString key = text.isEmpty() ? QStringLiteral("logo") : text + tile.name();
  if (force || key != iconKey_) {
    iconKey_ = key;
    tray_->setIcon(text.isEmpty() ? QIcon(QStringLiteral(":/icons/app.svg")) : readingIcon(text, tile));
  }

  // The tooltip: the panel's readings, then what is raised.
  QStringList lines;
  QStringList names;  // a name listed twice ("Load") gets its group
  for (const QString& id : settings_.panelChannels) {
    if (const int i = catalog_->indexOf(id); i >= 0) names << channels[static_cast<size_t>(i)].name;
  }
  for (const QString& id : settings_.panelChannels) {
    const int i = catalog_->indexOf(id);
    if (i < 0) continue;
    const auto& ch = channels[static_cast<size_t>(i)];
    const double v = valueAt(i);
    const QString name = names.count(ch.name) > 1 ? QStringLiteral("%1 · %2").arg(ch.group, ch.name) : ch.name;
    lines << QStringLiteral("%1: %2").arg(name, std::isfinite(v) ? channelValueText(ch, v) : QStringLiteral("–"));
  }
  if (!raised.isEmpty()) {
    for (const QString& id : raised) {
      const int i = catalog_->indexOf(id);
      if (i >= 0) lines << tr("Alert: %1").arg(channels[static_cast<size_t>(i)].name);
    }
  }
  if (logger_->running()) lines << tr("Recording");
  // Said again, the desktop would read it, and the icon, all over again.
  const QString toolTip =
      lines.isEmpty() ? QStringLiteral("lhwmon") : QStringLiteral("lhwmon\n") + lines.join(QLatin1Char('\n'));
  if (toolTip != tray_->toolTip()) tray_->setToolTip(toolTip);
}
