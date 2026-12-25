#pragma once

#include <QStringList>
#include <QTreeWidget>
#include <QVector>
#include <QWidget>
#include <functional>
#include <memory>
#include <vector>

#include "Channels.h"
#include "History.h"
#include "Hwmon.h"
#include "SystemProfile.h"

struct Snapshot;
class SensorPrefs;
class QLineEdit;
class QLabel;
class QToolButton;
class QButtonGroup;
class QVBoxLayout;
class QScrollArea;

// The time span every chart shows: the last `span` seconds while live,
// otherwise the span ending at `end`.
struct TimeView {
  double span = 300;
  double end = 0;
  bool live = true;
};

// One chart: a legend of its channels (with values at the cursor or the
// latest ones), a value axis, a time axis, and the lines. Wheel zooms,
// dragging pans, double-click goes back to live; sensors can be dropped
// on it.
class GraphChart : public QWidget {
  Q_OBJECT
 public:
  GraphChart(const lhw::History* history, const std::vector<Channel>* channels, const TimeView* view,
             QWidget* parent = nullptr);
  void setChannels(const std::vector<size_t>& channels);
  const std::vector<size_t>& channels() const { return channels_; }
  QString unit() const;
  // The visible time range.
  double t1() const;
  double t0() const { return t1() - view_->span; }

 signals:
  void zoomRequested(double factor, double anchor);
  void panRequested(double seconds);
  void liveRequested();
  void channelsDropped(const QStringList& ids);
  void removeRequested(size_t channel);

 protected:
  void paintEvent(QPaintEvent*) override;
  void resizeEvent(QResizeEvent*) override;
  void mousePressEvent(QMouseEvent* e) override;
  void mouseMoveEvent(QMouseEvent* e) override;
  void mouseReleaseEvent(QMouseEvent* e) override;
  void mouseDoubleClickEvent(QMouseEvent* e) override;
  void leaveEvent(QEvent*) override;
  void wheelEvent(QWheelEvent* e) override;
  void dragEnterEvent(QDragEnterEvent* e) override;
  void dragLeaveEvent(QDragLeaveEvent*) override;
  void dropEvent(QDropEvent* e) override;

 private:
  struct LegendItem {
    QRectF rect, close;
  };
  void layoutLegend();
  QRectF plotRect() const;
  double toDisplay(double v) const;  // °C to the chosen unit, for temperatures
  QString axisText(double v, double step) const;

  const lhw::History* history_;
  const std::vector<Channel>* all_;
  const TimeView* view_;
  std::vector<size_t> channels_;
  QList<LegendItem> legend_;
  int legendHeight_ = 0;
  double hoverX_ = -1;
  int hoverLegend_ = -1;
  bool dragging_ = false;
  double dragX_ = 0;
  bool dropping_ = false;
};

// The list of channels to drag from: grouped like the Sensors page.
class ChannelList : public QTreeWidget {
  Q_OBJECT
 public:
  using QTreeWidget::QTreeWidget;

 protected:
  QMimeData* mimeData(const QList<QTreeWidgetItem*>& items) const override;
  QStringList mimeTypes() const override;
};

class GraphsPage : public QWidget {
  Q_OBJECT
 public:
  GraphsPage(ChannelCatalog* catalog, SensorPrefs* prefs, QString machineKey, QWidget* parent = nullptr);
  // Records the catalog's latest values.
  void onSnapshot();

  // Charts as lists of channel ids (for tests and screenshots).
  QList<QStringList> layout() const;

 private:
  struct ChartBox {
    QWidget* card;
    GraphChart* chart;
    QLabel* title;
    QStringList missing;  // channels it had whose device is not plugged in
  };
  void fillList();
  void addChart(const std::vector<size_t>& channels);
  // A chart as it was saved.
  void restore(const QStringList& ids);
  // The catalogue has more channels: some may be what a chart is missing.
  void channelsAdded();
  void removeChart(GraphChart* chart);
  // Puts channels on new charts (one per unit), or on `target` when it
  // plots their unit, else on the first chart of their unit, else a new one.
  void place(const QStringList& ids, GraphChart* target, bool newChart);
  void setSpan(double seconds);
  void zoom(double factor, double anchor);
  void pan(double seconds);
  void goLive();
  void viewChanged();
  void updateTitles();
  void exportPng(const ChartBox& box);
  void exportCsv(const ChartBox& box);
  void load();
  void save() const;

  ChannelCatalog* catalog_;
  const std::vector<Channel>& channels_;
  SensorPrefs* prefs_;
  QString machineKey_;
  std::unique_ptr<lhw::History> history_;
  TimeView view_;
  double latest_ = 0;
  int ticks_ = 0;
  std::vector<ChartBox> charts_;
  std::vector<QStringList> waiting_;  // saved charts with none of their channels here
  QLineEdit* filter_;
  ChannelList* list_;
  QButtonGroup* spans_;
  QToolButton* live_;
  QLabel* range_;
  QVBoxLayout* chartColumn_;
  QScrollArea* scroll_;
  QWidget* dropZone_;
};
