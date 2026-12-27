#include "GraphsPage.h"

#include <QButtonGroup>
#include <QDateTime>
#include <QDir>
#include <QDragEnterEvent>
#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QMimeData>
#include <QPainter>
#include <QPainterPath>
#include <QPointer>
#include <QPushButton>
#include <QSaveFile>
#include <QScrollArea>
#include <QSettings>
#include <QStackedWidget>
#include <QStandardPaths>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>
#include <algorithm>
#include <cmath>
#include <utility>

#include "AppControl.h"
#include "Format.h"
#include "HistoryKeeper.h"
#include "Icons.h"
#include "Sampler.h"
#include "SensorPrefs.h"
#include "Theme.h"
#include "Widgets.h"

namespace {

// One hour of samples at the default interval of one second.
constexpr size_t kCapacity = 3600;
constexpr double kMinSpan = 10;
constexpr double kWeek = 7 * 24 * 3600;

QString chartTitle(const QString& unit) {
  if (unit == QLatin1String("temp")) return GraphWorkspace::tr("Temperatures");
  if (unit == QLatin1String("%")) return GraphWorkspace::tr("Load and duty");
  if (unit == QLatin1String("RPM")) return GraphWorkspace::tr("Fan speeds");
  if (unit == QLatin1String("V")) return GraphWorkspace::tr("Voltages");
  if (unit == QLatin1String("A")) return GraphWorkspace::tr("Currents");
  if (unit == QLatin1String("W")) return GraphWorkspace::tr("Power");
  if (unit == QLatin1String("J")) return GraphWorkspace::tr("Energy");
  if (unit == QLatin1String("MHz")) return GraphWorkspace::tr("Clocks");
  if (unit == QLatin1String("B/s")) return GraphWorkspace::tr("Network traffic");
  if (unit == QLatin1String("%RH")) return GraphWorkspace::tr("Humidity");
  return unit;
}

// A drop target that opens a new chart.
class DropZone : public QFrame {
 public:
  explicit DropZone(std::function<void(const QStringList&)> onDrop) : onDrop_(std::move(onDrop)) {
    setAcceptDrops(true);
    setMinimumHeight(64);
    auto* l = new QVBoxLayout(this);
    auto* label = new QLabel(GraphWorkspace::tr("Drop sensors here for a new chart"));
    label->setAlignment(Qt::AlignCenter);
    label->setStyleSheet(QStringLiteral("color: %1;").arg(theme::colors().faint.name()));
    l->addWidget(label);
  }

 protected:
  void paintEvent(QPaintEvent*) override {
    const auto& c = theme::colors();
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    QPen pen(hover_ ? c.accent : c.border, 1.5, Qt::DashLine);
    p.setPen(pen);
    p.setBrush(hover_ ? QColor(c.accent.red(), c.accent.green(), c.accent.blue(), 20) : Qt::transparent);
    p.drawRoundedRect(QRectF(rect()).adjusted(1, 1, -1, -1), 12, 12);
  }
  void dragEnterEvent(QDragEnterEvent* e) override {
    if (!e->mimeData()->hasFormat(QString::fromLatin1(kChannelsMime))) return;
    hover_ = true;
    update();
    e->acceptProposedAction();
  }
  void dragLeaveEvent(QDragLeaveEvent*) override {
    hover_ = false;
    update();
  }
  void dropEvent(QDropEvent* e) override {
    hover_ = false;
    update();
    onDrop_(QString::fromUtf8(e->mimeData()->data(QString::fromLatin1(kChannelsMime))).split('\n', Qt::SkipEmptyParts));
    e->acceptProposedAction();
  }

 private:
  std::function<void(const QStringList&)> onDrop_;
  bool hover_ = false;
};

// The readings on screen: samples as they are; what is shown as minutes, one
// row for each with the mean, the lowest and the highest.
std::string chartCsv(const GraphChart& chart, const GraphData& data, const std::vector<Channel>& all) {
  const double from = data.samplesFrom(), t0 = chart.t0(), t1 = chart.t1();
  const auto timeText = [](double t) {
    return QDateTime::fromMSecsSinceEpoch(static_cast<qint64>(std::llround(t * 1000)))
        .toString(Qt::ISODateWithMs)
        .toStdString();
  };
  const bool digests = data.digests && t0 < from && data.digests->lowerBound(t0) < data.digests->lowerBound(from);
  // One table for both: three columns for each channel where there are digests.
  const size_t each = digests ? 3 : 1;
  std::vector<lhw::CsvColumn> columns;
  const bool fahrenheit = fmt::temperatureUnit() == lhw::TemperatureUnit::Fahrenheit;
  for (size_t ch : chart.channels()) {
    const Channel& g = all[ch];
    lhw::CsvColumn col;
    const bool temp = g.unit == QLatin1String("temp");
    if (temp && fahrenheit) {
      col.scale = 1.8;
      col.offset = 32;
    }
    col.decimals = std::max(g.decimals, 1);
    const QString name = QStringLiteral("%1 · %2").arg(g.group, g.name),
                  unit = temp ? fmt::temperatureSymbol() : g.unit;
    const QString names[] = {name, GraphWorkspace::tr("%1, lowest").arg(name),
                             GraphWorkspace::tr("%1, highest").arg(name)};
    for (size_t k = 0; k < each; k++) {
      col.channel = columns.size();
      col.header = QStringLiteral("%1 [%2]").arg(names[k], unit).toStdString();
      columns.push_back(col);
    }
  }
  const size_t a = data.digests ? data.digests->lowerBound(t0) : 0, b = digests ? data.digests->lowerBound(from) : a;
  const size_t c = data.samples ? data.samples->lowerBound(t0) : 0, d = data.samples ? data.samples->size() : c;
  lhw::History rows(columns.size(), (b - a) + (d - c));
  std::vector<double> values;
  for (size_t i = a; i < b && data.digests->time(i) <= t1; i++) {
    values.clear();
    for (size_t ch : chart.channels()) {
      const lhw::Digest x = data.digests->at(ch, i);
      values.insert(values.end(), {x.mean, x.min, x.max});
    }
    rows.push(data.digests->time(i), values);
  }
  for (size_t i = c; i < d && data.samples->time(i) <= t1; i++) {
    values.clear();
    for (size_t ch : chart.channels()) values.insert(values.end(), each, data.samples->value(ch, i));
    rows.push(data.samples->time(i), values);
  }
  return lhw::historyCsv(rows, columns, t0, t1, timeText);
}

QToolButton* flatButton(const QString& text, const QString& tip) {
  auto* b = new QToolButton;
  b->setObjectName(QStringLiteral("PageTab"));
  b->setText(text);
  b->setToolTip(tip);
  b->setCursor(Qt::PointingHandCursor);
  return b;
}

}  // namespace

// ---- ChannelList ------------------------------------------------------------

QStringList ChannelList::mimeTypes() const { return {QString::fromLatin1(kChannelsMime)}; }

QMimeData* ChannelList::mimeData(const QList<QTreeWidgetItem*>& items) const {
  QStringList ids;
  for (const auto* item : items) {
    const QString id = item->data(0, Qt::UserRole).toString();
    if (!id.isEmpty()) ids << id;
  }
  if (ids.isEmpty()) return nullptr;
  auto* data = new QMimeData;
  data->setData(QString::fromLatin1(kChannelsMime), ids.join('\n').toUtf8());
  return data;
}

// ---- GraphWorkspace ---------------------------------------------------------

GraphWorkspace::GraphWorkspace(ChannelCatalog* catalog, SensorPrefs* prefs, QString machineKey, HistoryKeeper* keeper,
                               QWidget* parent)
    : QWidget(parent),
      catalog_(catalog),
      channels_(catalog->channels()),
      prefs_(prefs),
      machineKey_(std::move(machineKey)),
      keeper_(keeper) {
  history_ = std::make_unique<lhw::History>(channels_.size(), kCapacity);
  data_.samples = history_.get();
  if (keeper_) {
    data_.digests = &keeper_->digests();
    connect(keeper_, &HistoryKeeper::loaded, this, &GraphWorkspace::refreshCharts);
  }
  build();
}

GraphWorkspace::GraphWorkspace(std::unique_ptr<Recording> recording, SensorPrefs* prefs, QWidget* parent)
    : QWidget(parent),
      recording_(std::move(recording)),
      recorded_(std::make_unique<ChannelCatalog>(std::move(recording_->channels))),
      catalog_(recorded_.get()),
      channels_(catalog_->channels()),
      prefs_(prefs) {
  data_.digests = &recording_->rows;
  data_.marks = recording_->marks;
  view_.live = false;
  view_.span = std::max(kMinSpan, recording_->end - recording_->start);
  view_.end = recording_->start + view_.span;
  build();
}

GraphWorkspace::~GraphWorkspace() = default;

void GraphWorkspace::build() {
  const auto& c = theme::colors();
  auto* h = new QHBoxLayout(this);
  h->setContentsMargins(0, 0, 0, 0);
  h->setSpacing(16);

  // Channel list.
  auto* side = new Card;
  side->setFixedWidth(270);
  auto* sv = new QVBoxLayout(side);
  sv->setContentsMargins(12, 12, 12, 12);
  sv->setSpacing(8);
  filter_ = new QLineEdit;
  filter_->setPlaceholderText(tr("Filter…"));
  filter_->setClearButtonEnabled(true);
  filter_->addAction(icons::icon("search", c.faint), QLineEdit::LeadingPosition);
  sv->addWidget(filter_);
  list_ = new ChannelList;
  list_->setHeaderHidden(true);
  list_->setRootIsDecorated(false);
  list_->setIndentation(12);
  list_->setSelectionMode(QAbstractItemView::ExtendedSelection);
  list_->setDragEnabled(true);
  list_->setDragDropMode(QAbstractItemView::DragOnly);
  list_->setFrameShape(QFrame::NoFrame);
  list_->setIconSize(QSize(15, 15));
  list_->setStyleSheet(QStringLiteral("QTreeWidget { background: transparent; }"));
  sv->addWidget(list_, 1);
  auto* hint = new QLabel(tr("Drag onto a chart, or double-click"));
  hint->setWordWrap(true);
  hint->setStyleSheet(QStringLiteral("color: %1;").arg(c.faint.name()));
  sv->addWidget(hint);
  if (!recording_) {
    auto* open = new QPushButton(tr("Open a recording…"));
    open->setToolTip(tr("Show what was recorded on the Logging page, or a chart saved as CSV"));
    open->setCursor(Qt::PointingHandCursor);
    connect(open, &QPushButton::clicked, this, &GraphWorkspace::recordingWanted);
    sv->addWidget(open);
  }
  h->addWidget(side);

  // Charts.
  auto* right = new QVBoxLayout;
  right->setSpacing(12);
  auto* bar = new FlowLayout;
  spans_ = new QButtonGroup(this);
  spans_->setExclusive(false);
  auto* pill = new SlidingPill(this);
  std::vector<std::pair<int, QString>> spans;
  if (!recording_) spans = {{60, tr("1 min")}, {300, tr("5 min")}, {900, tr("15 min")}, {3600, tr("1 hour")}};
  if (keeper_) {
    spans.insert(spans.end(), {{6 * 3600, tr("6 hours")}, {24 * 3600, tr("1 day")}, {7 * 24 * 3600, tr("1 week")}});
  }
  for (const auto& [seconds, text] : spans) {
    auto* b = flatButton(text, tr("Show the last %1").arg(text));
    b->setCheckable(true);
    spans_->addButton(b, seconds);
    pill->follow(b);
    bar->addWidget(b);
  }
  live_ = recording_ ? flatButton(tr("All of it"), tr("Show the whole recording (double-click a chart)"))
                     : flatButton(tr("Live"), tr("Follow the newest readings (double-click a chart)"));
  live_->setCheckable(true);
  bar->addWidget(live_);
  bar->addSpring();
  range_ = new QLabel;
  range_->setStyleSheet(QStringLiteral("color: %1;").arg(c.faint.name()));
  range_->setToolTip(recording_
                         ? tr("Wheel over a chart to zoom, drag to move in time, double-click to see all of it again")
                         : tr("Wheel over a chart to zoom, drag to move back in time, double-click to follow live "
                              "again"));
  bar->addWidget(range_);
  right->addLayout(bar);

  scroll_ = new QScrollArea;
  scroll_->setWidgetResizable(true);
  scroll_->setFrameShape(QFrame::NoFrame);
  scroll_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  auto* holder = new QWidget;
  chartColumn_ = new QVBoxLayout(holder);
  chartColumn_->setContentsMargins(0, 0, 4, 0);
  chartColumn_->setSpacing(14);
  dropZone_ = new DropZone([this](const QStringList& ids) { place(ids, nullptr, true); });
  chartColumn_->addWidget(dropZone_);
  chartColumn_->addStretch(1);
  scroll_->setWidget(holder);
  right->addWidget(scroll_, 1);
  h->addLayout(right, 1);

  connect(spans_, &QButtonGroup::idClicked, this, [this](int seconds) {
    if (view_.live && view_.span == seconds) {
      viewChanged();  // the button stays down
      return;
    }
    setSpan(seconds);
    fadeIn(scroll_);
  });
  connect(live_, &QToolButton::clicked, this, [this] { goLive(); });
  connect(filter_, &QLineEdit::textChanged, this, [this] { fillList(); });
  connect(list_, &QTreeWidget::itemDoubleClicked, this, [this](QTreeWidgetItem* item) {
    const QString id = item->data(0, Qt::UserRole).toString();
    if (!id.isEmpty()) place({id}, nullptr, false);
  });
  connect(catalog_, &ChannelCatalog::namesChanged, this, [this] {
    fillList();
    for (auto& box : charts_) box.chart->setChannels(box.chart->channels());
  });
  connect(catalog_, &ChannelCatalog::appeared, this, [this] {
    fillList();
    if (usual_) usualCharts();
  });
  connect(catalog_, &ChannelCatalog::grew, this, &GraphWorkspace::channelsAdded);
  connect(prefs_, &SensorPrefs::temperatureUnitChanged, this, [this] {
    updateTitles();
    refreshCharts();
  });

  load();
  fillList();
  viewChanged();
}

void GraphWorkspace::showEvent(QShowEvent* e) {
  QWidget::showEvent(e);
  viewChanged();  // from now on there is somebody who wants to see older readings
}

void GraphWorkspace::fillList() {
  const auto& c = theme::colors();
  const QString text = filter_->text().trimmed();
  const KeepScroll scroll(list_);
  list_->clear();
  QTreeWidgetItem* group = nullptr;
  QString groupName;
  for (const auto& ch : channels_) {
    if (!ch.offered()) continue;
    if (!text.isEmpty() && !ch.name.contains(text, Qt::CaseInsensitive) &&
        !ch.group.contains(text, Qt::CaseInsensitive))
      continue;
    if (!group || ch.group != groupName) {
      group = new QTreeWidgetItem(list_, {ch.group});
      group->setFlags(Qt::ItemIsEnabled);
      QFont f = list_->font();
      f.setBold(true);
      group->setFont(0, f);
      group->setForeground(0, c.text);
      groupName = ch.group;
    }
    auto* item = new QTreeWidgetItem(group, {ch.name});
    item->setData(0, Qt::UserRole, ch.id);
    item->setIcon(0, icons::icon(ch.icon, c.muted));
    item->setForeground(0, c.muted);
    item->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsDragEnabled);
    item->setToolTip(0, tr("%1 · %2\nDrag onto a chart, or double-click to add it").arg(ch.group, ch.name));
  }
  if (list_->topLevelItemCount() == 0) {
    auto* none = new QTreeWidgetItem(list_, {text.isEmpty() ? tr("No readings yet") : tr("Nothing matches")});
    none->setFlags(Qt::NoItemFlags);
    none->setForeground(0, c.faint);
  }
  list_->expandAll();
}

void GraphWorkspace::addChart(const std::vector<size_t>& channels) {
  const auto& c = theme::colors();
  auto* card = new Card;
  auto* v = new QVBoxLayout(card);
  v->setContentsMargins(16, 12, 16, 12);
  v->setSpacing(6);
  auto* head = new QHBoxLayout;
  head->setSpacing(4);
  auto* title = new QLabel;
  QFont tf = title->font();
  tf.setBold(true);
  title->setFont(tf);
  title->setMinimumWidth(80);  // in a narrow window it goes on below, next to the buttons
  title->setWordWrap(true);
  head->addWidget(title, 1);
  auto* png = flatButton(tr("PNG"), tr("Save this chart as an image"));
  auto* csv = flatButton(tr("CSV"), tr("Save the samples on screen as a CSV file"));
  auto* close = flatButton(QStringLiteral("×"), tr("Remove this chart"));
  close->setAccessibleName(close->toolTip());  // a screen reader would say "times"
  head->addWidget(png);
  head->addWidget(csv);
  head->addWidget(close);
  v->addLayout(head);
  auto* chart = new GraphChart(&data_, &channels_, &view_);
  v->addWidget(chart);
  chart->setChannels(channels);
  title->setStyleSheet(QStringLiteral("color: %1;").arg(c.text.name()));
  chartColumn_->insertWidget(chartColumn_->indexOf(dropZone_), card);
  charts_.push_back({card, chart, title, {}});

  connect(chart, &GraphChart::zoomRequested, this, &GraphWorkspace::zoom);
  connect(chart, &GraphChart::panRequested, this, &GraphWorkspace::pan);
  connect(chart, &GraphChart::liveRequested, this, &GraphWorkspace::goLive);
  connect(chart, &GraphChart::channelsDropped, this,
          [this, chart](const QStringList& ids) { place(ids, chart, false); });
  connect(chart, &GraphChart::removeRequested, this, [this, chart](size_t channel) {
    auto list = chart->channels();
    list.erase(std::remove(list.begin(), list.end(), channel), list.end());
    if (list.empty()) {
      removeChart(chart);
      return;
    }
    chart->setChannels(list);
    chartsChosen();
  });
  connect(close, &QToolButton::clicked, this, [this, chart] { removeChart(chart); });
  // A copy: while a file is being chosen more charts may come.
  const auto box = [this, chart]() -> ChartBox {
    return *std::find_if(charts_.begin(), charts_.end(), [chart](const ChartBox& b) { return b.chart == chart; });
  };
  connect(png, &QToolButton::clicked, this, [this, box] { exportPng(box()); });
  connect(csv, &QToolButton::clicked, this, [this, box] { exportCsv(box()); });
  updateTitles();
}

void GraphWorkspace::removeChart(GraphChart* chart) {
  for (auto it = charts_.begin(); it != charts_.end(); ++it) {
    if (it->chart != chart) continue;
    it->card->deleteLater();
    charts_.erase(it);
    break;
  }
  updateTitles();
  chartsChosen();
}

void GraphWorkspace::place(const QStringList& ids, GraphChart* target, bool newChart) {
  GraphChart* last = nullptr;
  if (newChart) {
    // One new chart per unit, in the order the channels came.
    std::vector<std::vector<size_t>> groups;
    for (const QString& id : ids) {
      const int index = catalog_->indexOf(id);
      if (index < 0) continue;
      const auto ch = static_cast<size_t>(index);
      auto it = std::find_if(groups.begin(), groups.end(),
                             [&](const auto& g) { return channels_[g.front()].unit == channels_[ch].unit; });
      if (it == groups.end())
        groups.push_back({ch});
      else if (std::find(it->begin(), it->end(), ch) == it->end())
        it->push_back(ch);
    }
    for (const auto& g : groups) {
      addChart(g);
      last = charts_.back().chart;
    }
  } else {
    for (const QString& id : ids) {
      const int index = catalog_->indexOf(id);
      if (index < 0) continue;
      const auto ch = static_cast<size_t>(index);
      const QString unit = channels_[ch].unit;
      // The chart it was dropped on, if it plots the same unit; else the
      // first chart of that unit; else a new one.
      GraphChart* chart = target && (target->channels().empty() || target->unit() == unit) ? target : nullptr;
      for (const auto& box : charts_) {
        if (!chart && box.chart->unit() == unit) chart = box.chart;
      }
      if (!chart) {
        addChart({ch});
        last = charts_.back().chart;
        continue;
      }
      auto list = chart->channels();
      if (std::find(list.begin(), list.end(), ch) == list.end()) list.push_back(ch);
      chart->setChannels(list);
      last = chart;
    }
  }
  updateTitles();
  chartsChosen();
  for (const auto& box : charts_) {
    if (box.chart == last)
      QTimer::singleShot(0, this, [this, card = QPointer<QWidget>(box.card)] {
        if (card) scroll_->ensureWidgetVisible(card);
      });
  }
}

void GraphWorkspace::updateTitles() {
  for (const auto& box : charts_) {
    const QString unit = box.chart->unit();
    const QString symbol = unit == QLatin1String("temp") ? fmt::temperatureSymbol() : unit;
    box.title->setText(
        QStringLiteral("%1 <span style=\"color: %2; font-weight: normal;\">· %3</span>")
            .arg(chartTitle(unit).toHtmlEscaped(), theme::colors().faint.name(), symbol.toHtmlEscaped()));
  }
  dropZone_->setMinimumHeight(charts_.empty() ? 160 : 64);
}

void GraphWorkspace::setSpan(double seconds) {
  view_.span = seconds;
  view_.live = true;
  viewChanged();
  save();
}

double GraphWorkspace::oldest() const {
  if (recording_) return recording_->start;
  double from = data_.oldest();
  if (keeper_) from = std::fmin(from, keeper_->oldestFile());
  return std::isfinite(from) ? from : latest_;
}

double GraphWorkspace::newest() const { return recording_ ? recording_->end : latest_; }

void GraphWorkspace::zoom(double factor, double anchor) {
  const double t1 = view_.live ? latest_ : view_.end;
  const double t0 = t1 - view_.span;
  const double longest = recording_ ? std::max(kMinSpan, recording_->end - recording_->start) : keeper_ ? kWeek : 3600;
  const double span = std::clamp(view_.span * factor, kMinSpan, longest);
  const double ratio = view_.span > 0 ? (anchor - t0) / view_.span : 1;
  // Never a view that ends before the oldest reading.
  const double end = std::max(anchor + (1 - ratio) * span, oldest() + std::min(span, kMinSpan));
  view_.span = span;
  view_.live = !recording_ && end >= latest_ - 0.5;
  view_.end = std::min(end, newest());
  if (recording_) view_.end = std::max(view_.end, recording_->start + span);
  viewChanged();
}

void GraphWorkspace::pan(double seconds) {
  const double end = (view_.live ? latest_ : view_.end) + seconds;
  view_.live = !recording_ && end >= latest_;
  // A recording fills the charts; of the live readings, the oldest may be at
  // their right end.
  const double first = recording_ ? recording_->start + view_.span : oldest() + std::min(view_.span, kMinSpan);
  view_.end = std::min(std::max(end, first), std::max(newest(), first));
  viewChanged();
}

void GraphWorkspace::goLive() {
  if (recording_) {
    view_.span = std::max(kMinSpan, recording_->end - recording_->start);
    view_.end = recording_->start + view_.span;
  } else {
    view_.live = true;
  }
  viewChanged();
}

void GraphWorkspace::viewChanged() {
  for (auto* b : spans_->buttons()) b->setChecked(view_.live && std::abs(spans_->id(b) - view_.span) < 0.5);
  const bool all = recording_ && view_.span >= recording_->end - recording_->start;
  live_->setChecked(recording_ ? all : view_.live);
  const auto span = static_cast<qint64>(std::llround(view_.span));
  const QString text = span < 60                       ? tr("%1 s").arg(span)
                       : span % 60 == 0 && span < 7200 ? tr("%1 min").arg(span / 60)
                                                       : fmt::duration(view_.span);
  range_->setText(view_.live ? QString() : tr("%1 ending at %2").arg(text, momentText(view_.end, view_.span <= 3600)));
  if (keeper_ && isVisible()) {
    const double from = (view_.live ? latest_ : view_.end) - view_.span;
    if (latest_ > 0 && from < data_.samplesFrom()) keeper_->need(from);
  }
  refreshCharts();
}

void GraphWorkspace::refreshCharts() {
  for (const auto& box : charts_) box.chart->refresh();
}

void GraphWorkspace::onSnapshot() {
  // The clock was wrong until now (or this is the first reading): what was
  // read then would stand between the minutes from the files and the present.
  const bool first = catalog_->time() - latest_ > kWeek;
  if (first) history_->clear();
  latest_ = catalog_->time();
  history_->push(latest_, catalog_->values());
  if (!isVisible()) return;
  if (first)
    viewChanged();
  else
    refreshCharts();
}

QList<QStringList> GraphWorkspace::layout() const {
  QList<QStringList> out;
  for (const auto& box : charts_) {
    QStringList ids;
    for (size_t ch : box.chart->channels()) ids << channels_[ch].id;
    out << ids + box.missing;
  }
  for (const QStringList& ids : waiting_) out << ids;
  return out;
}

void GraphWorkspace::restore(const QStringList& ids) {
  std::vector<size_t> list;
  QStringList missing;
  for (const QString& id : ids) {
    if (const int i = catalog_->indexOf(id); i >= 0)
      list.push_back(static_cast<size_t>(i));
    else
      missing << id;
  }
  if (!list.empty()) {
    addChart(list);
    charts_.back().missing = missing;
  } else if (!missing.isEmpty()) {
    waiting_.push_back(missing);
  }
}

void GraphWorkspace::channelsAdded() {
  history_->grow(channels_.size());
  for (ChartBox& box : charts_) {
    auto list = box.chart->channels();
    QStringList missing;
    for (const QString& id : box.missing) {
      if (const int i = catalog_->indexOf(id); i >= 0)
        list.push_back(static_cast<size_t>(i));
      else
        missing << id;
    }
    if (missing.size() == box.missing.size()) continue;
    box.missing = missing;
    box.chart->setChannels(list);
  }
  for (const QStringList& ids : std::exchange(waiting_, {})) restore(ids);
  viewChanged();
}

void GraphWorkspace::exportPng(const ChartBox& box) {
  const QString dir = app::startFolder(QStandardPaths::writableLocation(QStandardPaths::PicturesLocation));
  const QString name =
      QStringLiteral("lhwmon-%1-%2.png")
          .arg(box.chart->unit() == QLatin1String("temp") ? QStringLiteral("temperatures") : QStringLiteral("chart"),
               QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd-HHmmss")));
  const QString file =
      QFileDialog::getSaveFileName(this, tr("Save chart as image"), QDir(dir).filePath(name), tr("PNG image (*.png)"));
  if (file.isEmpty()) return;
  if (!box.card->grab().save(file, "PNG"))
    QMessageBox::warning(this, tr("Save chart as image"), tr("Could not save %1.").arg(file));
}

void GraphWorkspace::exportCsv(const ChartBox& box) {
  const QString dir = app::startFolder(QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation));
  const QString name =
      QStringLiteral("lhwmon-%1.csv").arg(QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd-HHmmss")));
  const QString file =
      QFileDialog::getSaveFileName(this, tr("Save samples as CSV"), QDir(dir).filePath(name), tr("CSV file (*.csv)"));
  if (file.isEmpty()) return;
  const std::string csv = chartCsv(*box.chart, data_, channels_);
  QSaveFile out(file);
  const auto size = static_cast<qint64>(csv.size());
  if (!out.open(QIODevice::WriteOnly) || out.write(csv.data(), size) != size || !out.commit())
    QMessageBox::warning(this, tr("Save samples as CSV"), tr("Could not save %1: %2").arg(file, out.errorString()));
}

void GraphWorkspace::load() {
  if (recording_) {
    // A chart per unit, with no more lines than can be told apart.
    std::vector<std::vector<size_t>> groups;
    for (size_t ch = 0; ch < channels_.size(); ch++) {
      if (!channels_[ch].seen) continue;
      auto it = std::find_if(groups.begin(), groups.end(),
                             [&](const auto& g) { return channels_[g.front()].unit == channels_[ch].unit; });
      if (it == groups.end())
        groups.push_back({ch});
      else if (it->size() < 6)
        it->push_back(ch);
    }
    for (const auto& g : groups) addChart(g);
    return;
  }
  const QJsonObject root =
      QJsonDocument::fromJson(QSettings().value(QStringLiteral("graphs/") + machineKey_).toByteArray()).object();
  view_.span = std::clamp(root.value(QStringLiteral("span")).toDouble(300), kMinSpan, keeper_ ? kWeek : 3600.0);
  if (!root.contains(QStringLiteral("charts"))) {
    usual_ = true;
    usualCharts();
    return;
  }
  const QJsonArray charts = root.value(QStringLiteral("charts")).toArray();
  for (const auto& chartValue : charts) {
    QStringList ids;
    for (const auto& id : chartValue.toArray()) ids << id.toString();
    restore(ids);
  }
}

void GraphWorkspace::usualCharts() {
  std::vector<size_t> temps, loads;
  for (const QString& id : catalog_->defaultChannels()) {
    const auto i = static_cast<size_t>(catalog_->indexOf(id));
    (channels_[i].unit == QLatin1String("temp") ? temps : loads).push_back(i);
  }
  std::vector<std::vector<size_t>> wanted, there;
  for (const auto& list : {temps, loads})
    if (!list.empty()) wanted.push_back(list);
  for (const auto& box : charts_) there.push_back(box.chart->channels());
  if (wanted == there) return;
  while (charts_.size() > wanted.size()) {
    charts_.back().card->deleteLater();
    charts_.pop_back();
  }
  for (size_t i = 0; i < wanted.size(); i++) {
    if (i < charts_.size())
      charts_[i].chart->setChannels(wanted[i]);
    else
      addChart(wanted[i]);
  }
  updateTitles();
}

void GraphWorkspace::chartsChosen() {
  usual_ = false;
  save();
}

void GraphWorkspace::save() const {
  if (recording_) return;
  QJsonObject root{{QStringLiteral("span"), view_.span}};
  if (!usual_) {
    QJsonArray charts;
    for (const QStringList& ids : layout()) charts.append(QJsonArray::fromStringList(ids));
    root[QStringLiteral("charts")] = charts;
  }
  QSettings().setValue(QStringLiteral("graphs/") + machineKey_, QJsonDocument(root).toJson(QJsonDocument::Compact));
}

// ---- GraphsPage --------------------------------------------------------------

GraphsPage::GraphsPage(ChannelCatalog* catalog, SensorPrefs* prefs, const QString& machineKey, HistoryKeeper* keeper,
                       QWidget* parent)
    : QWidget(parent), prefs_(prefs) {
  auto* v = new QVBoxLayout(this);
  v->setContentsMargins(0, 0, 0, 0);
  v->setSpacing(12);

  banner_ = new Card;
  auto* h = new QHBoxLayout(banner_);
  h->setContentsMargins(16, 10, 12, 10);
  auto* icon = new QLabel;
  icons::setLabelIcon(icon, QStringLiteral("record"), theme::colors().accent, 18);
  h->addWidget(icon);
  about_ = new QLabel;
  about_->setTextFormat(Qt::PlainText);
  about_->setWordWrap(true);
  h->addWidget(about_, 1);
  close_ = new QPushButton;
  close_->setCursor(Qt::PointingHandCursor);
  connect(close_, &QPushButton::clicked, this, &GraphsPage::closeRecording);
  h->addWidget(close_);
  banner_->setVisible(false);
  v->addWidget(banner_);

  stack_ = new QStackedWidget;
  live_ = new GraphWorkspace(catalog, prefs, machineKey, keeper);
  connect(live_, &GraphWorkspace::recordingWanted, this, &GraphsPage::recordingWanted);
  stack_->addWidget(live_);
  v->addWidget(stack_, 1);
}

GraphsPage::~GraphsPage() { stopReading(); }

void GraphsPage::stopReading() {
  cancel_ = true;
  if (reader_.joinable()) reader_.join();
  cancel_ = false;
}

void GraphsPage::openRecording(const QStringList& files) {
  if (files.isEmpty()) return;
  stopReading();
  QString name = QFileInfo(*std::min_element(files.begin(), files.end())).fileName();
  if (files.size() > 1) name = tr("%1 and %n more", nullptr, static_cast<int>(files.size()) - 1).arg(name);
  about_->setText(tr("Reading %1…").arg(name));
  close_->setText(tr("Cancel"));
  banner_->setVisible(true);
  const int turn = ++turn_;
  reader_ = std::thread([this, files, name, turn] {
    QString error;
    auto read = std::make_shared<std::optional<Recording>>(readRecording(files, &error, &cancel_));
    if (cancel_) return;
    QMetaObject::invokeMethod(
        this,
        [this, read, name, error, turn] {
          if (turn != turn_) return;  // cancelled just as it was done
          if (*read) {
            showRecording(std::make_unique<Recording>(std::move(**read)), name);
          } else {
            closeRecording();
            QMessageBox::warning(this, tr("Open a recording"), error);
          }
        },
        Qt::QueuedConnection);
  });
}

void GraphsPage::showRecording(std::unique_ptr<Recording> recording, const QString& name) {
  const double start = recording->start, end = recording->end;
  auto* shown = new GraphWorkspace(std::move(recording), prefs_);
  stack_->addWidget(shown);
  stack_->setCurrentWidget(shown);
  delete std::exchange(recording_, shown);
  about_->setText(tr("%1 · from %2 to %3").arg(name, momentText(start, false), momentText(end, false)));
  close_->setText(tr("Back to live"));
  banner_->setVisible(true);
}

void GraphsPage::closeRecording() {
  turn_++;
  stopReading();
  banner_->setVisible(false);
  stack_->setCurrentWidget(live_);
  delete std::exchange(recording_, nullptr);
}
