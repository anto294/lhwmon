#pragma once

#include <QMainWindow>
#include <QSet>
#include <memory>
#include <vector>

#include "HistoryKeeper.h"
#include "Hwmon.h"
#include "SystemProfile.h"

struct Snapshot;
class Sampler;
class QStackedWidget;
class QTreeWidget;
class QTreeWidgetItem;
class QLabel;
class SummaryPage;
class SensorsPage;
class SensorPrefs;
class GraphsPage;
class ChannelCatalog;
class ProcessorPage;
class MemoryPage;
class BoardPage;
class GraphicsPage;
class NetworkPage;
class DevicesPage;
class PowerPage;
class OsPage;
class StoragePage;
class FansPage;
class DiagnosticsPage;
class ReportPage;
class SettingsPage;
class StabilityPage;
class BenchmarkPage;
class DiskBenchmarkPage;
class ScorePage;
class MonitorTestPage;
class FanManager;
class SensorLogger;
class LoggingPage;
class AlertManager;
class AlertsPage;
class DesktopManager;
class DesktopPage;
class Privileges;
class QToolButton;
class AppImageUpdater;
class UpdateChecker;

class MainWindow : public QMainWindow {
  Q_OBJECT
 public:
  // `history`: what it does with the files that keep the readings for the
  // graphs of another day.
  MainWindow(SystemProfile profile, std::unique_ptr<Sampler> sampler,
             HistoryKeeper::Files history = HistoryKeeper::Files::None, QWidget* parent = nullptr);
  ~MainWindow() override;

  // Page ids, also accepted by --page / --screenshot on the command line.
  static QStringList pageIds();
  // "processor" or "processor/details" (page/tab).
  bool showPage(const QString& id);
  // Brings the window forward (from the tray or minimised), on `page` if
  // one is given.
  void present(const QString& page = {});
  // Basic: the essentials (overview tabs, temperatures and fans). Expert:
  // every tab and channel. Saved in the settings.
  void setExpert(bool expert);
  bool expert() const { return expert_; }
  // Shows the window, or leaves it in the tray if that is how it starts.
  void showAtStart();
  void showAbout();
  // Daily checks for a newer lhwmon, when the user left them on.
  void startUpdateChecks();
  // Writes the whole report to `file`, the format from its extension
  // (--report on the command line). False with `error` set on failure.
  bool writeReport(const QString& file, bool privacy, QString* error) const;
  StabilityPage* stabilityPage() const { return stability_; }
  BenchmarkPage* benchmarkPage() const { return benchmark_; }
  ScorePage* scorePage() const { return score_; }
  MonitorTestPage* monitorTestPage() const { return monitorTest_; }

 protected:
  void closeEvent(QCloseEvent* e) override;
  // The arrows in the sidebar.
  bool eventFilter(QObject* watched, QEvent* e) override;

 private:
  struct Page {
    QString id, title, subtitle, icon, group;
    QWidget* widget;
  };
  void addPage(const Page& page);
  // To the next page of the open sections (by = 1) or the one before (-1),
  // from the last to the first with `around`.
  void stepPage(int by, bool around);
  // Sidebar sections: open or closed by a click on their name, remembered
  // in "ui/closedGroups" by the id of their first page.
  void setGroupOpen(class QTreeWidgetItem* group, bool open, bool remember);
  void onSnapshot(const Snapshot& s);
  // Devices came or went: tells the pages that show them.
  void takeOver(const DeviceChanges& changes);
  QWidget* buildSidebar();
  void updateAccess();
  // The bell at the bottom of the sidebar, lit when a newer version is out.
  void updateBell();
  void showUpdateMenu();
  // The AppImage replacing itself: asked for, then (with the new file
  // checked and ready) put in place, and lhwmon started again.
  void confirmUpdate();
  void onUpdateReady();
  void finishUpdate();
  // What a restart would interrupt, for the user to read; empty: nothing.
  QString busyWith() const;
  // Of that, what uses the whole computer.
  QString testRunning() const;

  SystemProfile profile_;
  std::unique_ptr<Sampler> sampler_;
  QSet<const QObject*> inSight_;  // the cards of the programs that are
  // In the order of Snapshot::sensors: the ones found at startup, then those
  // that came later. The pages read this list, so it lives as long as they do.
  std::vector<lhw::Chip> chips_;
  QList<Page> pages_;
  QTreeWidget* nav_ = nullptr;
  QStackedWidget* stack_ = nullptr;
  QLabel* title_ = nullptr;
  QLabel* subtitle_ = nullptr;
  QLabel* statusLeft_ = nullptr;
  SummaryPage* summary_ = nullptr;
  SensorsPage* sensors_ = nullptr;
  SensorPrefs* sensorPrefs_ = nullptr;
  ChannelCatalog* catalog_ = nullptr;
  HistoryKeeper* history_ = nullptr;
  GraphsPage* graphs_ = nullptr;
  ProcessorPage* processor_ = nullptr;
  MemoryPage* memory_ = nullptr;
  BoardPage* board_ = nullptr;
  GraphicsPage* graphics_ = nullptr;
  StoragePage* storage_ = nullptr;
  NetworkPage* network_ = nullptr;
  DevicesPage* devices_ = nullptr;
  PowerPage* power_ = nullptr;
  OsPage* os_ = nullptr;
  FanManager* fanManager_ = nullptr;
  FansPage* fans_ = nullptr;
  DiagnosticsPage* diagnostics_ = nullptr;
  StabilityPage* stability_ = nullptr;
  BenchmarkPage* benchmark_ = nullptr;
  DiskBenchmarkPage* diskBenchmark_ = nullptr;
  ScorePage* score_ = nullptr;
  MonitorTestPage* monitorTest_ = nullptr;
  ReportPage* report_ = nullptr;
  SettingsPage* settings_ = nullptr;
  SensorLogger* logger_ = nullptr;
  LoggingPage* logging_ = nullptr;
  AlertManager* alerts_ = nullptr;
  AlertsPage* alertsPage_ = nullptr;
  DesktopManager* desktop_ = nullptr;
  DesktopPage* desktopPage_ = nullptr;
  Privileges* privileges_ = nullptr;
  QToolButton* access_ = nullptr;
  UpdateChecker* updates_ = nullptr;
  AppImageUpdater* updater_ = nullptr;  // only when running from an AppImage
  QToolButton* bell_ = nullptr;
  QToolButton* basicButton_ = nullptr;
  QToolButton* expertButton_ = nullptr;
  bool expert_ = false;
  std::unique_ptr<Snapshot> last_;  // the latest readings, for the report
};
