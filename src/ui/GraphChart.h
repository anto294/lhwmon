#pragma once

#include <QColor>
#include <QStringList>
#include <QWidget>
#include <map>
#include <vector>

#include "Channels.h"
#include "History.h"
#include "LongHistory.h"

// The drag and drop type of a list of channel ids.
extern const char* const kChannelsMime;

// The time span every chart shows: the last `span` seconds while live,
// otherwise the span ending at `end`.
struct TimeView {
  double span = 300;
  double end = 0;
  bool live = true;
};

// A moment with a name: the markers of a recording.
struct TimeMark {
  double time = 0;
  QString text;
};

// What the charts draw: every sample as far back as they are kept, and
// before that a digest per minute. A recording has digests alone.
struct GraphData {
  const lhw::History* samples = nullptr;
  const lhw::DigestHistory* digests = nullptr;
  std::vector<TimeMark> marks;

  // From when on there are samples; never: infinity.
  double samplesFrom() const;
  // NaN: nothing yet.
  double oldest() const;
  double newest() const;
};

// "14:32", with the day when it is not today's; `seconds`: "14:32:08".
QString momentText(double time, bool seconds);

// One chart: a legend of its channels (with values at the cursor or the
// latest ones), a value axis, a time axis, and the lines. Where a column
// stands for more than a few samples the line is their mean, over a band from
// the lowest to the highest. Wheel zooms, dragging pans, double-click goes
// back to live; sensors can be dropped on it.
class GraphChart : public QWidget {
  Q_OBJECT
 public:
  GraphChart(const GraphData* data, const std::vector<Channel>* channels, const TimeView* view,
             QWidget* parent = nullptr);
  void setChannels(const std::vector<size_t>& channels);
  const std::vector<size_t>& channels() const { return channels_; }
  QColor colorOf(size_t channel) const;
  QString unit() const;
  // The visible time range.
  double t1() const;
  double t0() const { return t1() - view_->span; }
  // Means and bands rather than every sample.
  bool coarse() const;
  // The readings or what is shown of them changed.
  void refresh();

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
  // A sample or a digest: what the legend and the cursor show.
  struct Row {
    bool there = false, digest = false;
    size_t index = 0;
    double time = 0;
  };
  Row nearest(double t) const;
  lhw::Bucket valueAt(const Row& row, size_t channel) const;
  void layoutLegend();
  QString legendText(const Channel& ch, const lhw::Bucket& v) const;
  QRectF plotRect() const;
  void paintLegend(QPainter& p, const Row& row) const;
  // `taken`: where the time at the cursor goes; the marks behind it are left out.
  void paintTimeAxis(QPainter& p, const QRectF& plot, const QRectF& taken) const;
  void paintMarks(QPainter& p, const QRectF& plot) const;
  void paintLine(QPainter& p, const QRectF& plot, size_t i, double lo, double hi) const;
  void paintPens(QPainter& p, const QRectF& plot, double lo, double hi) const;
  double toDisplay(double v) const;  // °C to the chosen unit, for temperatures
  QString axisText(double v, double step) const;

  const GraphData* data_;
  const std::vector<Channel>* all_;
  const TimeView* view_;
  std::vector<size_t> channels_;
  // Which of the colours each has: its own as long as it is on the chart,
  // whatever comes and goes around it.
  std::map<size_t, size_t> colors_;
  QList<LegendItem> legend_;
  int legendHeight_ = 0;
  bool wideLegend_ = false;
  double hoverX_ = -1;
  int hoverLegend_ = -1;
  bool dragging_ = false;
  double dragX_ = 0;
  bool dropping_ = false;
};
