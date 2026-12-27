#pragma once

#include <QStringList>
#include <QTreeWidget>
#include <QWidget>
#include <atomic>
#include <memory>
#include <thread>
#include <vector>

#include "Channels.h"
#include "GraphChart.h"
#include "History.h"
#include "Recording.h"

class HistoryKeeper;
class SensorPrefs;
class QLineEdit;
class QLabel;
class QPushButton;
class QToolButton;
class QButtonGroup;
class QVBoxLayout;
class QScrollArea;
class QStackedWidget;

// The list of channels to drag from: grouped like the Sensors page.
class ChannelList : public QTreeWidget {
  Q_OBJECT
 public:
  using QTreeWidget::QTreeWidget;

 protected:
  QMimeData* mimeData(const QList<QTreeWidgetItem*>& items) const override;
  QStringList mimeTypes() const override;
};

// The channels to choose from and the charts, of the live readings or of a
// recording.
class GraphWorkspace : public QWidget {
  Q_OBJECT
 public:
  // The live readings; `keeper` has those from before the last hour.
  GraphWorkspace(ChannelCatalog* catalog, SensorPrefs* prefs, QString machineKey, HistoryKeeper* keeper,
                 QWidget* parent = nullptr);
  // A recording, whole at first.
  GraphWorkspace(std::unique_ptr<Recording> recording, SensorPrefs* prefs, QWidget* parent = nullptr);
  ~GraphWorkspace() override;

  // Records the catalog's latest values.
  void onSnapshot();
  // Charts as lists of channel ids.
  QList<QStringList> layout() const;

 signals:
  void recordingWanted();

 protected:
  void showEvent(QShowEvent* e) override;

 private:
  struct ChartBox {
    QWidget* card;
    GraphChart* chart;
    QLabel* title;
    QStringList missing;  // channels it had whose device is not plugged in
  };
  void build();
  void fillList();
  void addChart(const std::vector<size_t>& channels);
  // A chart as it was saved.
  void restore(const QStringList& ids);
  // The catalogue has more channels: some may be what a chart is missing.
  void channelsAdded();
  // Those of who has not chosen any: ChannelCatalog::defaultChannels(), the
  // temperatures on one and the loads on another.
  void usualCharts();
  void chartsChosen();
  void removeChart(GraphChart* chart);
  // Puts channels on new charts (one per unit), or on `target` when it
  // plots their unit, else on the first chart of their unit, else a new one.
  void place(const QStringList& ids, GraphChart* target, bool newChart);
  void setSpan(double seconds);
  void zoom(double factor, double anchor);
  void pan(double seconds);
  // The newest readings; of a recording, all of it.
  void goLive();
  void viewChanged();
  void updateTitles();
  void exportPng(const ChartBox& box);
  void exportCsv(const ChartBox& box);
  void load();
  void save() const;
  void refreshCharts();
  // How far back there is something to see.
  double oldest() const;
  double newest() const;

  std::unique_ptr<Recording> recording_;  // none: live
  std::unique_ptr<ChannelCatalog> recorded_;
  ChannelCatalog* catalog_;
  const std::vector<Channel>& channels_;
  SensorPrefs* prefs_;
  QString machineKey_;
  HistoryKeeper* keeper_ = nullptr;
  std::unique_ptr<lhw::History> history_;
  GraphData data_;
  TimeView view_;
  double latest_ = 0;
  std::vector<ChartBox> charts_;
  std::vector<QStringList> waiting_;  // saved charts with none of their channels here
  bool usual_ = false;                // nobody has chosen any chart: usualCharts()
  QLineEdit* filter_;
  ChannelList* list_;
  QButtonGroup* spans_;
  QToolButton* live_;
  QLabel* range_;
  QVBoxLayout* chartColumn_;
  QScrollArea* scroll_;
  QWidget* dropZone_;
};

// The Graphs page: the live readings, or in their place a recording that was
// opened.
class GraphsPage : public QWidget {
  Q_OBJECT
 public:
  GraphsPage(ChannelCatalog* catalog, SensorPrefs* prefs, const QString& machineKey, HistoryKeeper* keeper = nullptr,
             QWidget* parent = nullptr);
  ~GraphsPage() override;

  void onSnapshot() { live_->onSnapshot(); }
  // Charts of the live readings as lists of channel ids (for tests).
  QList<QStringList> layout() const { return live_->layout(); }

  // Reads the files, in the background, and shows them as one recording.
  void openRecording(const QStringList& files);
  void closeRecording();
  bool showsRecording() const { return recording_ != nullptr; }

 signals:
  // The button of the page: somebody has to say where recordings are.
  void recordingWanted();

 private:
  void showRecording(std::unique_ptr<Recording> recording, const QString& name);
  void stopReading();

  SensorPrefs* prefs_;
  QWidget* banner_;
  QLabel* about_;
  QPushButton* close_;
  QStackedWidget* stack_;
  GraphWorkspace* live_;
  GraphWorkspace* recording_ = nullptr;
  std::thread reader_;
  std::atomic<bool> cancel_{false};
  int turn_ = 0;  // which reading the answer is awaited of
};
