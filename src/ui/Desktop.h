#pragma once

#include <QByteArray>
#include <QElapsedTimer>
#include <QIcon>
#include <QObject>
#include <QPoint>
#include <QString>
#include <QStringList>

class AlertManager;
class ChannelCatalog;
class CompactPanel;
class QAction;
class QMenu;
class QSystemTrayIcon;
class QTimer;
class QWidget;
class SensorLogger;

// The tray icon and the compact panel, saved per machine.
struct DesktopSettings {
  bool tray = true;
  QString trayChannel;  // its reading drawn as the icon; empty: the lhwmon logo
  bool closeToTray = false;
  bool startInTray = false;
  QStringList panelChannels;  // also listed in the tray tooltip
  bool panelUsual = false;    // nobody chose them: ChannelCatalog::defaultChannels()
  bool panelAtStart = false;
  bool panelOnTop = true;
  bool panelRow = false;
  int panelScale = 1;  // 0 small, 1 normal, 2 large
  int panelOpacity = 90;
  QPoint panelPos{-1, -1};  // -1: let the desktop place it

  QByteArray toJson() const;
  static DesktopSettings fromJson(const QByteArray& json);
};

// Keeps the tray icon (StatusNotifierItem through Qt) and the compact
// panel in step with the catalog, whatever page is open.
class DesktopManager : public QObject {
  Q_OBJECT
 public:
  DesktopManager(ChannelCatalog* catalog, AlertManager* alerts, SensorLogger* logger, QString machineKey,
                 QWidget* window);
  ~DesktopManager() override;

  const DesktopSettings& settings() const { return settings_; }
  void setSettings(const DesktopSettings& settings);

  // The desktop has a tray. At login lhwmon may be there before it: until
  // then trayExpected(), and trayChanged() when it is known.
  bool trayAvailable() const { return trayAvailable_; }
  bool trayExpected() const;
  bool trayShown() const;
  // Closing the window hides it to the tray instead of quitting.
  bool keepsRunning() const;
  // The window was hidden to the tray: says so, the first time only.
  void hiddenToTray();
  // Quit from the tray menu: closing the window really quits then.
  bool quitting() const { return quitting_; }
  // Quits for real, even when closing would keep lhwmon in the tray.
  void quit();

  bool panelShown() const;
  void showPanel(bool show);

  // The icon the tray shows now (for tests and the settings page).
  QIcon trayIcon() const;
  void onSnapshot();

 signals:
  void settingsChanged();
  void trayChanged();  // the tray is there, or was waited for long enough
  void panelShownChanged(bool shown);
  void pageRequested(const QString& id);  // show the window on this page
  void aboutRequested();

 private:
  void save() const;
  void followUsual();
  void lookForTray();
  void applyTray();
  void applyPanel();
  void updateTray(bool force = false);
  void toggleWindow();
  void showWindow();
  void buildMenu();

  ChannelCatalog* catalog_;
  AlertManager* alerts_;
  SensorLogger* logger_;
  QString machineKey_;
  QWidget* window_;
  DesktopSettings settings_;
  QSystemTrayIcon* tray_ = nullptr;
  bool trayAvailable_ = false;
  bool mayAskQt_ = false;       // see lookForTray()
  QTimer* trayWait_ = nullptr;  // looks for it again until it is there or time is up
  QElapsedTimer waited_;
  QMenu* menu_ = nullptr;
  QAction* windowAction_ = nullptr;
  QAction* panelAction_ = nullptr;
  QAction* recordAction_ = nullptr;
  CompactPanel* panel_ = nullptr;
  QString iconKey_;  // text and colour of the drawn icon, to redraw only on change
  bool quitting_ = false;
};

// The tray icon for a reading: `text` ("45°") on a rounded tile of `color`.
QIcon readingIcon(const QString& text, const QColor& color);
