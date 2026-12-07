#include "GraphsPage.h"

#include <QButtonGroup>
#include <QDateTime>
#include <QDir>
#include <QDragEnterEvent>
#include <QFile>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QMimeData>
#include <QPainter>
#include <QPainterPath>
#include <QPointer>
#include <QScrollArea>
#include <QSettings>
#include <QStandardPaths>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>
#include <algorithm>
#include <cmath>

#include "Format.h"
#include "Icons.h"
#include "Sampler.h"
#include "SensorPrefs.h"
#include "Theme.h"
#include "Widgets.h"

namespace {

const char* const kMime = "application/x-lhwmon-channels";
// One hour of samples at the default interval of one second.
constexpr size_t kCapacity = 3600;
constexpr double kMinSpan = 10;
constexpr int kPlotHeight = 230;

QString q(const std::string& s) { return QString::fromStdString(s); }

QList<QColor> palette() {
  const auto& c = theme::colors();
  return {
      c.accent, c.blue, c.pink, c.warn, c.violet, c.ok, c.danger, QColor(0x38, 0xbd, 0xf8), QColor(0xfb, 0x92, 0x3c)};
}

QColor colorAt(size_t i) {
  const auto p = palette();
  return p[static_cast<int>(i % static_cast<size_t>(p.size()))];
}

QString sensorIcon(lhw::SensorKind k) {
  switch (k) {
    case lhw::SensorKind::Temperature:
      return QStringLiteral("thermometer");
    case lhw::SensorKind::Fan:
    case lhw::SensorKind::Pwm:
      return QStringLiteral("fan");
    case lhw::SensorKind::Voltage:
    case lhw::SensorKind::Current:
      return QStringLiteral("bolt");
    case lhw::SensorKind::Power:
    case lhw::SensorKind::Energy:
      return QStringLiteral("power");
    case lhw::SensorKind::Frequency:
      return QStringLiteral("clock");
    case lhw::SensorKind::Humidity:
      return QStringLiteral("gauge");
  }
  return QStringLiteral("gauge");
}

QString chipIcon(lhw::ChipClass c) {
  switch (c) {
    case lhw::ChipClass::Cpu:
      return QStringLiteral("cpu");
    case lhw::ChipClass::Gpu:
      return QStringLiteral("gpu");
    case lhw::ChipClass::Storage:
      return QStringLiteral("disk");
    case lhw::ChipClass::Memory:
      return QStringLiteral("memory");
    case lhw::ChipClass::Motherboard:
      return QStringLiteral("board");
    case lhw::ChipClass::Network:
      return QStringLiteral("network");
    case lhw::ChipClass::Battery:
      return QStringLiteral("battery");
    case lhw::ChipClass::Other:
      return QStringLiteral("chip");
  }
  return QStringLiteral("chip");
}

QString unitKey(lhw::SensorKind k) {
  return k == lhw::SensorKind::Temperature ? QStringLiteral("temp") : QString::fromUtf8(lhw::unitOf(k));
}

// A value with its unit, as the legend and the hover box show it.
QString valueText(const GraphChannel& ch, double v) {
  if (!std::isfinite(v)) return QStringLiteral("—");
  if (ch.unit == QLatin1String("temp")) return fmt::temperature(v, ch.decimals);
  if (ch.unit == QLatin1String("B/s")) return fmt::bytes(static_cast<quint64>(std::max(0.0, v))) + QStringLiteral("/s");
  return QStringLiteral("%1 %2").arg(fmt::number(v, ch.decimals), ch.unit);
}

QString chartTitle(const QString& unit) {
  if (unit == QLatin1String("temp")) return GraphsPage::tr("Temperatures");
  if (unit == QLatin1String("%")) return GraphsPage::tr("Load and duty");
  if (unit == QLatin1String("RPM")) return GraphsPage::tr("Fan speeds");
  if (unit == QLatin1String("V")) return GraphsPage::tr("Voltages");
  if (unit == QLatin1String("A")) return GraphsPage::tr("Currents");
  if (unit == QLatin1String("W")) return GraphsPage::tr("Power");
  if (unit == QLatin1String("J")) return GraphsPage::tr("Energy");
  if (unit == QLatin1String("MHz")) return GraphsPage::tr("Clocks");
  if (unit == QLatin1String("B/s")) return GraphsPage::tr("Network traffic");
  if (unit == QLatin1String("%RH")) return GraphsPage::tr("Humidity");
  return unit;
}

// A drop target that opens a new chart.
class DropZone : public QFrame {
 public:
  explicit DropZone(std::function<void(const QStringList&)> onDrop) : onDrop_(std::move(onDrop)) {
    setAcceptDrops(true);
    setMinimumHeight(64);
    auto* l = new QVBoxLayout(this);
    auto* label = new QLabel(GraphsPage::tr("Drop sensors here for a new chart"));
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
    if (!e->mimeData()->hasFormat(QString::fromLatin1(kMime))) return;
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
    onDrop_(QString::fromUtf8(e->mimeData()->data(QString::fromLatin1(kMime))).split('\n', Qt::SkipEmptyParts));
    e->acceptProposedAction();
  }

 private:
  std::function<void(const QStringList&)> onDrop_;
  bool hover_ = false;
};

QToolButton* flatButton(const QString& text, const QString& tip) {
  auto* b = new QToolButton;
  b->setObjectName(QStringLiteral("PageTab"));
  b->setText(text);
  b->setToolTip(tip);
  b->setCursor(Qt::PointingHandCursor);
  return b;
}

}  // namespace

// ---- GraphChart -------------------------------------------------------------

GraphChart::GraphChart(const lhw::History* history, const std::vector<GraphChannel>* channels, const TimeView* view,
                       QWidget* parent)
    : QWidget(parent), history_(history), all_(channels), view_(view) {
  setAcceptDrops(true);
  setMouseTracking(true);
  setMinimumHeight(kPlotHeight);
  setCursor(Qt::CrossCursor);
}

void GraphChart::setChannels(const std::vector<size_t>& channels) {
  channels_ = channels;
  layoutLegend();
  update();
}

QString GraphChart::unit() const { return channels_.empty() ? QString() : (*all_)[channels_.front()].unit; }

double GraphChart::t1() const {
  if (!view_->live) return view_->end;
  return history_->empty() ? 0 : history_->time(history_->size() - 1);
}

double GraphChart::toDisplay(double v) const { return unit() == QLatin1String("temp") ? fmt::temperatureValue(v) : v; }

QRectF GraphChart::plotRect() const {
  return QRectF(56, legendHeight_ + 8, width() - 56 - 12, height() - legendHeight_ - 8 - 24);
}

void GraphChart::layoutLegend() {
  legend_.clear();
  const QFontMetrics fm(font());
  const double maxW = width() - 16;
  double x = 8, y = 4;
  const double h = fm.height() + 8;
  for (size_t ch : channels_) {
    const GraphChannel& g = (*all_)[ch];
    // Room for "● group · name  000.0 unit  ×".
    const QString text = QStringLiteral("%1 · %2").arg(g.group, g.name);
    const double w = std::min(
        maxW, 14.0 + fm.horizontalAdvance(text) + 10 + fm.horizontalAdvance(QStringLiteral("0000.00 MiB/s")) + 22);
    if (x + w > maxW + 8 && x > 8) {
      x = 8;
      y += h + 4;
    }
    LegendItem item;
    item.rect = QRectF(x, y, w, h);
    item.close = QRectF(x + w - 20, y + (h - 14) / 2, 14, 14);
    legend_.push_back(item);
    x += w + 6;
  }
  legendHeight_ = channels_.empty() ? 0 : static_cast<int>(y + h + 4);
  setFixedHeight(legendHeight_ + kPlotHeight);
}

void GraphChart::resizeEvent(QResizeEvent*) { layoutLegend(); }

QString GraphChart::axisText(double v, double step) const {
  const QString u = unit();
  if (u == QLatin1String("B/s")) return fmt::bytes(static_cast<quint64>(std::max(0.0, v)), 0) + QStringLiteral("/s");
  int decimals = 0;
  for (double s = step; s < 1 - 1e-9 && decimals < 4; s *= 10) decimals++;
  return fmt::number(v, decimals);
}

void GraphChart::paintEvent(QPaintEvent*) {
  const auto& c = theme::colors();
  QPainter p(this);
  p.setRenderHint(QPainter::Antialiasing);
  const QRectF plot = plotRect();
  const double t1 = this->t1(), t0 = t1 - view_->span;
  const bool hovering = hoverX_ >= plot.left() && hoverX_ <= plot.right();
  const double hoverT = t0 + (hoverX_ - plot.left()) / plot.width() * view_->span;
  const size_t hoverIndex = hovering ? history_->nearest(hoverT) : history_->size();
  const bool hoverValid = hoverIndex < history_->size() &&
                          std::abs(history_->time(hoverIndex) - hoverT) < std::max(2.0, view_->span / plot.width() * 8);

  // Legend: colour, name, value at the cursor (or the latest one).
  const QFontMetrics fm(font());
  for (int i = 0; i < legend_.size() && i < static_cast<int>(channels_.size()); i++) {
    const GraphChannel& g = (*all_)[channels_[static_cast<size_t>(i)]];
    const LegendItem& item = legend_[i];
    p.setPen(Qt::NoPen);
    p.setBrush(i == hoverLegend_ ? c.cardHover : c.surface);
    p.drawRoundedRect(item.rect, 8, 8);
    const QColor color = colorAt(static_cast<size_t>(i));
    p.setBrush(color);
    p.drawEllipse(QPointF(item.rect.left() + 10, item.rect.center().y()), 4, 4);
    const size_t at = hoverValid ? hoverIndex : (history_->empty() ? 0 : history_->size() - 1);
    const QString value = valueText(g, history_->value(channels_[static_cast<size_t>(i)], at));
    const double valueW = fm.horizontalAdvance(value);
    const QRectF textRect = item.rect.adjusted(20, 0, -(valueW + 30), 0);
    p.setPen(c.text);
    p.drawText(textRect, Qt::AlignVCenter | Qt::AlignLeft,
               fm.elidedText(QStringLiteral("%1 · %2").arg(g.group, g.name), Qt::ElideMiddle,
                             static_cast<int>(textRect.width())));
    p.setPen(color);
    p.drawText(QRectF(item.rect.right() - valueW - 26, item.rect.top(), valueW, item.rect.height()),
               Qt::AlignVCenter | Qt::AlignRight, value);
    if (i == hoverLegend_) {
      p.setPen(QPen(c.muted, 1.5));
      const QRectF x = item.close.adjusted(3.5, 3.5, -3.5, -3.5);
      p.drawLine(x.topLeft(), x.bottomRight());
      p.drawLine(x.topRight(), x.bottomLeft());
    }
  }

  // Value scale over what is visible.
  double lo = 0, hi = 0;
  bool any = false;
  for (size_t ch : channels_) {
    double a = 0, b = 0;
    if (!lhw::rangeOf(*history_, ch, t0, t1, a, b)) continue;
    a = toDisplay(a);
    b = toDisplay(b);
    lo = any ? std::min(lo, a) : a;
    hi = any ? std::max(hi, b) : b;
    any = true;
  }
  const QString u = unit();
  const bool zeroBased = !channels_.empty() && (*all_)[channels_.front()].zeroBased;
  if (u == QLatin1String("%")) {
    lo = 0;
    hi = std::max(100.0, any ? hi : 100.0);
  } else if (any) {
    if (zeroBased) lo = std::min(0.0, lo);
    double minSpan = u == QLatin1String("temp") ? 4 : std::max(1e-3, std::abs(hi) * 0.05);
    if (u == QLatin1String("RPM")) minSpan = 200;
    if (hi - lo < minSpan) {
      const double mid = (hi + lo) / 2;
      lo = zeroBased ? std::max(0.0, mid - minSpan / 2) : mid - minSpan / 2;
      hi = lo + minSpan;
    }
    const double pad = (hi - lo) * 0.08;
    hi += pad;
    if (!(zeroBased && lo == 0)) lo -= pad;
  } else {
    lo = 0;
    hi = 1;
  }
  const auto ticks = lhw::niceTicks(lo, hi, 5);
  const double step = ticks.size() >= 2 ? ticks[1] - ticks[0] : hi - lo;
  auto yOf = [&](double v) { return plot.bottom() - (v - lo) / (hi - lo) * plot.height(); };
  auto xOf = [&](double t) { return plot.left() + (t - t0) / view_->span * plot.width(); };

  p.setPen(Qt::NoPen);
  p.setBrush(dropping_ ? QColor(c.accent.red(), c.accent.green(), c.accent.blue(), 18) : QColor(Qt::transparent));
  p.drawRoundedRect(plot.adjusted(-4, -4, 4, 4), 8, 8);
  QFont small = font();
  small.setPointSizeF(small.pointSizeF() * 0.85);
  p.setFont(small);
  for (double t : ticks) {
    const double y = yOf(t);
    p.setPen(QPen(c.grid, 1));
    p.drawLine(QPointF(plot.left(), y), QPointF(plot.right(), y));
    p.setPen(c.faint);
    p.drawText(QRectF(0, y - 8, plot.left() - 8, 16), Qt::AlignRight | Qt::AlignVCenter, axisText(t, step));
  }
  // Time marks at round clock times.
  static const double kSteps[] = {5, 10, 15, 30, 60, 120, 300, 600, 900, 1800, 3600};
  double tstep = 3600;
  for (double s : kSteps) {
    if (view_->span / s <= 6) {
      tstep = s;
      break;
    }
  }
  const QString timeFormat = tstep < 60 ? QStringLiteral("HH:mm:ss") : QStringLiteral("HH:mm");
  for (double t = std::ceil(t0 / tstep) * tstep; t <= t1; t += tstep) {
    const double x = xOf(t);
    p.setPen(QPen(c.grid, 1));
    p.drawLine(QPointF(x, plot.top()), QPointF(x, plot.bottom()));
    p.setPen(c.faint);
    p.drawText(QRectF(x - 40, plot.bottom() + 4, 80, 16), Qt::AlignCenter,
               QDateTime::fromMSecsSinceEpoch(static_cast<qint64>(t * 1000)).toString(timeFormat));
  }

  if (channels_.empty()) {
    p.setFont(font());
    p.setPen(c.faint);
    p.drawText(plot, Qt::AlignCenter, tr("Drag sensors from the list onto this chart"));
    return;
  }

  // Lines: per pixel column the min and max of its samples, so spikes
  // survive however long the span; gaps longer than a few samples break it.
  const auto columns = static_cast<size_t>(std::max(1.0, plot.width()));
  const double secondsPerColumn = view_->span / static_cast<double>(columns);
  const size_t n = history_->size();
  const double interval = n >= 2 ? (history_->time(n - 1) - history_->time(0)) / static_cast<double>(n - 1) : 1.0;
  const auto maxGap = static_cast<size_t>(std::ceil(std::max(interval, 0.001) * 3.5 / secondsPerColumn)) + 1;
  p.save();
  p.setClipRect(plot.adjusted(-2, -2, 2, 2));
  for (size_t i = 0; i < channels_.size(); i++) {
    const auto buckets = lhw::bucketize(*history_, channels_[i], t0, t1, columns);
    QPainterPath path;
    size_t lastCol = 0;
    bool open = false;
    for (size_t col = 0; col < buckets.size(); col++) {
      const auto& b = buckets[col];
      if (std::isnan(b.min)) continue;
      const double x = plot.left() + (static_cast<double>(col) + 0.5) * plot.width() / static_cast<double>(columns);
      const double yMin = yOf(toDisplay(b.min)), yMax = yOf(toDisplay(b.max));
      if (!open || col - lastCol > maxGap) {
        path.moveTo(x, yMin);
      } else {
        path.lineTo(x, yMin);
      }
      if (std::abs(yMax - yMin) > 0.5) path.lineTo(x, yMax);
      lastCol = col;
      open = true;
    }
    p.setPen(QPen(colorAt(i), 1.6, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.setBrush(Qt::NoBrush);
    p.drawPath(path);
  }
  p.restore();

  // Cursor: a line and the value of each channel at that time.
  if (hovering && hoverValid && !dragging_) {
    const double t = history_->time(hoverIndex);
    const double x = xOf(t);
    p.setPen(QPen(c.muted, 1, Qt::DashLine));
    p.drawLine(QPointF(x, plot.top()), QPointF(x, plot.bottom()));
    for (size_t i = 0; i < channels_.size(); i++) {
      const double v = history_->value(channels_[i], hoverIndex);
      if (!std::isfinite(v)) continue;
      p.setPen(QPen(c.window, 1.5));
      p.setBrush(colorAt(i));
      p.drawEllipse(QPointF(x, yOf(toDisplay(v))), 3.5, 3.5);
    }
    const QString when =
        QDateTime::fromMSecsSinceEpoch(static_cast<qint64>(t * 1000)).toString(QStringLiteral("HH:mm:ss"));
    p.setFont(small);
    const double w = QFontMetrics(small).horizontalAdvance(when) + 14;
    const QRectF box(std::clamp(x - w / 2, plot.left(), plot.right() - w), plot.bottom() + 2, w, 20);
    p.setPen(Qt::NoPen);
    p.setBrush(c.cardHover);
    p.drawRoundedRect(box, 6, 6);
    p.setPen(c.text);
    p.drawText(box, Qt::AlignCenter, when);
  }
}

void GraphChart::mousePressEvent(QMouseEvent* e) {
  for (int i = 0; i < legend_.size(); i++) {
    if (legend_[i].close.contains(e->position()) && i < static_cast<int>(channels_.size())) {
      emit removeRequested(channels_[static_cast<size_t>(i)]);
      return;
    }
  }
  if (e->button() == Qt::LeftButton && plotRect().contains(e->position())) {
    dragging_ = true;
    dragX_ = e->position().x();
    setCursor(Qt::ClosedHandCursor);
  }
}

void GraphChart::mouseMoveEvent(QMouseEvent* e) {
  const QPointF pos = e->position();
  if (dragging_) {
    const double dx = pos.x() - dragX_;
    dragX_ = pos.x();
    if (dx != 0) emit panRequested(-dx / plotRect().width() * view_->span);
  }
  hoverX_ = pos.x();
  int over = -1;
  for (int i = 0; i < legend_.size(); i++) {
    if (legend_[i].rect.contains(pos)) over = i;
  }
  if (over != hoverLegend_) {
    hoverLegend_ = over;
    setToolTip(over >= 0 ? tr("Click × to take it off the chart") : QString());
  }
  if (!dragging_) setCursor(over >= 0 ? Qt::PointingHandCursor : Qt::CrossCursor);
  update();
}

void GraphChart::mouseReleaseEvent(QMouseEvent*) {
  dragging_ = false;
  setCursor(Qt::CrossCursor);
}

void GraphChart::mouseDoubleClickEvent(QMouseEvent* e) {
  if (plotRect().contains(e->position())) emit liveRequested();
}

void GraphChart::leaveEvent(QEvent*) {
  hoverX_ = -1;
  hoverLegend_ = -1;
  update();
}

void GraphChart::wheelEvent(QWheelEvent* e) {
  const QRectF plot = plotRect();
  if (!plot.contains(e->position()) || e->angleDelta().y() == 0) {
    e->ignore();  // let the page scroll
    return;
  }
  const double anchor = t0() + (e->position().x() - plot.left()) / plot.width() * view_->span;
  emit zoomRequested(e->angleDelta().y() > 0 ? 0.8 : 1.25, anchor);
  e->accept();
}

void GraphChart::dragEnterEvent(QDragEnterEvent* e) {
  if (!e->mimeData()->hasFormat(QString::fromLatin1(kMime))) return;
  dropping_ = true;
  update();
  e->acceptProposedAction();
}

void GraphChart::dragLeaveEvent(QDragLeaveEvent*) {
  dropping_ = false;
  update();
}

void GraphChart::dropEvent(QDropEvent* e) {
  dropping_ = false;
  update();
  emit channelsDropped(
      QString::fromUtf8(e->mimeData()->data(QString::fromLatin1(kMime))).split('\n', Qt::SkipEmptyParts));
  e->acceptProposedAction();
}

// ---- ChannelList ------------------------------------------------------------

QStringList ChannelList::mimeTypes() const { return {QString::fromLatin1(kMime)}; }

QMimeData* ChannelList::mimeData(const QList<QTreeWidgetItem*>& items) const {
  QStringList ids;
  for (const auto* item : items) {
    const QString id = item->data(0, Qt::UserRole).toString();
    if (!id.isEmpty()) ids << id;
  }
  if (ids.isEmpty()) return nullptr;
  auto* data = new QMimeData;
  data->setData(QString::fromLatin1(kMime), ids.join('\n').toUtf8());
  return data;
}

// ---- GraphsPage -------------------------------------------------------------

GraphsPage::GraphsPage(const SystemProfile& profile, const std::vector<lhw::Chip>& chips, SensorPrefs* prefs,
                       QString machineKey, QWidget* parent)
    : QWidget(parent), chips_(chips), prefs_(prefs), machineKey_(std::move(machineKey)) {
  const auto& c = theme::colors();
  buildChannels(profile);
  history_ = std::make_unique<lhw::History>(channels_.size(), kCapacity);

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
  filter_->addAction(QIcon(icons::pixmap("search", c.faint, 16, devicePixelRatioF())), QLineEdit::LeadingPosition);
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
  h->addWidget(side);

  // Charts.
  auto* right = new QVBoxLayout;
  right->setSpacing(12);
  auto* bar = new QHBoxLayout;
  bar->setSpacing(6);
  spans_ = new QButtonGroup(this);
  spans_->setExclusive(false);
  const std::pair<int, QString> spans[] = {
      {60, tr("1 min")}, {300, tr("5 min")}, {900, tr("15 min")}, {1800, tr("30 min")}, {3600, tr("1 hour")}};
  for (const auto& [seconds, text] : spans) {
    auto* b = flatButton(text, tr("Show the last %1").arg(text));
    b->setCheckable(true);
    spans_->addButton(b, seconds);
    bar->addWidget(b);
  }
  bar->addSpacing(8);
  live_ = flatButton(tr("Live"), tr("Follow the newest readings (double-click a chart)"));
  live_->setCheckable(true);
  bar->addWidget(live_);
  bar->addStretch(1);
  range_ = new QLabel;
  range_->setStyleSheet(QStringLiteral("color: %1;").arg(c.faint.name()));
  range_->setToolTip(tr("Wheel over a chart to zoom, drag to move back in time, double-click to follow live again"));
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

  connect(spans_, &QButtonGroup::idClicked, this, [this](int seconds) { setSpan(seconds); });
  connect(live_, &QToolButton::clicked, this, [this] { goLive(); });
  connect(filter_, &QLineEdit::textChanged, this, [this] { fillList(); });
  connect(list_, &QTreeWidget::itemDoubleClicked, this, [this](QTreeWidgetItem* item) {
    const QString id = item->data(0, Qt::UserRole).toString();
    if (!id.isEmpty()) place({id}, nullptr, false);
  });
  connect(prefs_, &SensorPrefs::changed, this, [this] {
    const auto& settings = prefs_->settings();
    for (auto& ch : channels_) {
      for (const auto& chip : chips_) {
        for (const auto& s : chip.sensors) {
          if (q(s.id) != ch.id) continue;
          ch.name = q(settings.sensorName(s));
          ch.group = q(settings.chipName(chip));
          ch.hidden = settings.sensor(s.id).hidden || settings.chip(chip.id).hidden;
        }
      }
    }
    fillList();
    for (auto& box : charts_) box.chart->setChannels(box.chart->channels());
  });
  connect(prefs_, &SensorPrefs::temperatureUnitChanged, this, [this] {
    updateTitles();
    for (auto& box : charts_) box.chart->update();
  });

  load();
  fillList();
  viewChanged();
}

void GraphsPage::buildChannels(const SystemProfile& profile) {
  // Not from hwmon: the processor, memory, graphics cards and network.
  const QString cpu = tr("Processor");
  channels_.push_back({QStringLiteral("cpu:load"), tr("Load"), cpu, QStringLiteral("cpu"), QStringLiteral("%"), 1, true,
                       [](const Snapshot& s) { return s.cpuTotal; }});
  channels_.push_back({QStringLiteral("cpu:clock"), tr("Fastest core clock"), cpu, QStringLiteral("cpu"),
                       QStringLiteral("MHz"), 0, false, [](const Snapshot& s) {
                         double best = qQNaN();
                         for (double m : s.cpuMhz) {
                           if (std::isfinite(m) && !(m <= best)) best = m;
                         }
                         return best;
                       }});
  if (profile.cpuEnergyMeter)
    channels_.push_back({QStringLiteral("cpu:power"), tr("Package power"), cpu, QStringLiteral("cpu"),
                         QStringLiteral("W"), 1, true, [](const Snapshot& s) { return s.cpuPowerW; }});
  channels_.push_back({QStringLiteral("mem:used"), tr("Memory in use"), tr("Memory"), QStringLiteral("memory"),
                       QStringLiteral("%"), 1, true, [](const Snapshot& s) {
                         if (!s.mem || s.mem->total == 0) return qQNaN();
                         return 100.0 * static_cast<double>(s.mem->used()) / static_cast<double>(s.mem->total);
                       }});
  for (size_t i = 0; i < profile.gpus.size(); i++) {
    const auto& g = profile.gpus[i];
    const QString group = q(g.name.empty() ? g.card : g.name);
    const QString base = QStringLiteral("gpu:%1:").arg(q(g.pci.slot));
    auto gpu = [i](double lhw::GpuSample::* field) {
      return [i, field](const Snapshot& s) { return i < s.gpus.size() ? s.gpus[i].*field : qQNaN(); };
    };
    const QString icon = QStringLiteral("gpu");
    channels_.push_back(
        {base + "temp", tr("Temperature"), group, icon, QStringLiteral("temp"), 1, false, gpu(&lhw::GpuSample::temp)});
    channels_.push_back({base + "hotspot", tr("Hotspot"), group, icon, QStringLiteral("temp"), 1, false,
                         gpu(&lhw::GpuSample::hotspot)});
    channels_.push_back({base + "memtemp", tr("Memory temperature"), group, icon, QStringLiteral("temp"), 1, false,
                         gpu(&lhw::GpuSample::memTemp)});
    channels_.push_back(
        {base + "load", tr("Load"), group, icon, QStringLiteral("%"), 0, true, gpu(&lhw::GpuSample::load)});
    channels_.push_back({base + "memload", tr("Memory controller load"), group, icon, QStringLiteral("%"), 0, true,
                         gpu(&lhw::GpuSample::memLoad)});
    channels_.push_back(
        {base + "power", tr("Power"), group, icon, QStringLiteral("W"), 1, true, gpu(&lhw::GpuSample::power)});
    channels_.push_back({base + "clock", tr("Core clock"), group, icon, QStringLiteral("MHz"), 0, false,
                         gpu(&lhw::GpuSample::coreMhz)});
    channels_.push_back({base + "memclock", tr("Memory clock"), group, icon, QStringLiteral("MHz"), 0, false,
                         gpu(&lhw::GpuSample::memMhz)});
    channels_.push_back(
        {base + "fan", tr("Fan"), group, icon, QStringLiteral("RPM"), 0, true, gpu(&lhw::GpuSample::fanRpm)});
    channels_.push_back(
        {base + "fanpct", tr("Fan duty"), group, icon, QStringLiteral("%"), 0, true, gpu(&lhw::GpuSample::fanPercent)});
  }
  for (size_t i = 0; i < profile.networks.size(); i++) {
    const auto& n = profile.networks[i];
    if (!n.physical) continue;
    const QString group = q(n.name);
    const QString icon = n.wireless ? QStringLiteral("wifi") : QStringLiteral("network");
    channels_.push_back({QStringLiteral("net:%1:rx").arg(group), tr("Download"), group, icon, QStringLiteral("B/s"), 0,
                         true, [i](const Snapshot& s) { return i < s.nets.size() ? s.nets[i].rate.rxBps : qQNaN(); }});
    channels_.push_back({QStringLiteral("net:%1:tx").arg(group), tr("Upload"), group, icon, QStringLiteral("B/s"), 0,
                         true, [i](const Snapshot& s) { return i < s.nets.size() ? s.nets[i].rate.txBps : qQNaN(); }});
  }
  // Every hwmon channel, named and ordered like the Sensors page.
  const auto& settings = prefs_->settings();
  std::vector<int> start;
  int flat = 0;
  for (const auto& chip : chips_) {
    start.push_back(flat);
    flat += static_cast<int>(chip.sensors.size());
  }
  for (size_t ci : settings.chipIndexes(chips_)) {
    const auto& chip = chips_[ci];
    for (size_t si : settings.sensorIndexes(chip)) {
      const auto& s = chip.sensors[si];
      const int index = start[ci] + static_cast<int>(si);
      GraphChannel ch{
          q(s.id),
          q(settings.sensorName(s)),
          q(settings.chipName(chip)),
          chipIcon(chip.chipClass),
          unitKey(s.kind),
          settings.sensor(s.id).decimals.value_or(fmt::sensorDecimals(s.kind)),
          s.kind == lhw::SensorKind::Fan || s.kind == lhw::SensorKind::Power || s.kind == lhw::SensorKind::Pwm,
          [index](const Snapshot& snap) { return index < snap.sensors.size() ? snap.sensors[index] : qQNaN(); }};
      ch.hidden = settings.sensor(s.id).hidden || settings.chip(chip.id).hidden;
      ch.icon = sensorIcon(s.kind);
      channels_.push_back(std::move(ch));
    }
  }
}

void GraphsPage::fillList() {
  const auto& c = theme::colors();
  const QString text = filter_->text().trimmed();
  list_->clear();
  QTreeWidgetItem* group = nullptr;
  QString groupName;
  for (const auto& ch : channels_) {
    if (!ch.seen || ch.hidden) continue;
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
    item->setIcon(0, QIcon(icons::pixmap(ch.icon, c.muted, 15, devicePixelRatioF())));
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

int GraphsPage::channelIndex(const QString& id) const {
  for (size_t i = 0; i < channels_.size(); i++) {
    if (channels_[i].id == id) return static_cast<int>(i);
  }
  return -1;
}

void GraphsPage::addChart(const std::vector<size_t>& channels) {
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
  head->addWidget(title);
  head->addStretch(1);
  auto* png = flatButton(tr("PNG"), tr("Save this chart as an image"));
  auto* csv = flatButton(tr("CSV"), tr("Save the samples on screen as a CSV file"));
  auto* close = flatButton(QStringLiteral("×"), tr("Remove this chart"));
  head->addWidget(png);
  head->addWidget(csv);
  head->addWidget(close);
  v->addLayout(head);
  auto* chart = new GraphChart(history_.get(), &channels_, &view_);
  v->addWidget(chart);
  chart->setChannels(channels);
  title->setStyleSheet(QStringLiteral("color: %1;").arg(c.text.name()));
  chartColumn_->insertWidget(chartColumn_->indexOf(dropZone_), card);
  charts_.push_back({card, chart, title});

  connect(chart, &GraphChart::zoomRequested, this, &GraphsPage::zoom);
  connect(chart, &GraphChart::panRequested, this, &GraphsPage::pan);
  connect(chart, &GraphChart::liveRequested, this, &GraphsPage::goLive);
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
    save();
  });
  connect(close, &QToolButton::clicked, this, [this, chart] { removeChart(chart); });
  connect(png, &QToolButton::clicked, this, [this, chart] {
    for (const auto& box : charts_) {
      if (box.chart == chart) exportPng(box);
    }
  });
  connect(csv, &QToolButton::clicked, this, [this, chart] {
    for (const auto& box : charts_) {
      if (box.chart == chart) exportCsv(box);
    }
  });
  updateTitles();
}

void GraphsPage::removeChart(GraphChart* chart) {
  for (auto it = charts_.begin(); it != charts_.end(); ++it) {
    if (it->chart != chart) continue;
    it->card->deleteLater();
    charts_.erase(it);
    break;
  }
  updateTitles();
  save();
}

void GraphsPage::place(const QStringList& ids, GraphChart* target, bool newChart) {
  GraphChart* last = nullptr;
  if (newChart) {
    // One new chart per unit, in the order the channels came.
    std::vector<std::vector<size_t>> groups;
    for (const QString& id : ids) {
      const int index = channelIndex(id);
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
      const int index = channelIndex(id);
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
  save();
  for (const auto& box : charts_) {
    if (box.chart == last)
      QTimer::singleShot(0, this, [this, card = QPointer<QWidget>(box.card)] {
        if (card) scroll_->ensureWidgetVisible(card);
      });
  }
}

void GraphsPage::updateTitles() {
  for (const auto& box : charts_) {
    const QString unit = box.chart->unit();
    const QString symbol = unit == QLatin1String("temp") ? fmt::temperatureSymbol() : unit;
    box.title->setText(
        QStringLiteral("%1 <span style=\"color: %2; font-weight: normal;\">· %3</span>")
            .arg(chartTitle(unit).toHtmlEscaped(), theme::colors().faint.name(), symbol.toHtmlEscaped()));
  }
  dropZone_->setMinimumHeight(charts_.empty() ? 160 : 64);
}

void GraphsPage::setSpan(double seconds) {
  view_.span = seconds;
  view_.live = true;
  viewChanged();
  save();
}

void GraphsPage::zoom(double factor, double anchor) {
  const double t1 = view_.live ? latest_ : view_.end;
  const double t0 = t1 - view_.span;
  const double maxSpan = std::max(3600.0, kMinSpan);
  const double span = std::clamp(view_.span * factor, kMinSpan, maxSpan);
  const double ratio = view_.span > 0 ? (anchor - t0) / view_.span : 1;
  const double oldest = history_->empty() ? latest_ : history_->time(0);
  // Never a view that ends before the oldest sample.
  const double end = std::max(anchor + (1 - ratio) * span, oldest + std::min(span, kMinSpan));
  view_.span = span;
  if (end >= latest_ - 0.5) {
    view_.live = true;
  } else {
    view_.live = false;
    view_.end = end;
  }
  viewChanged();
}

void GraphsPage::pan(double seconds) {
  const double end = (view_.live ? latest_ : view_.end) + seconds;
  const double oldest = history_->empty() ? latest_ : history_->time(0);
  if (end >= latest_) {
    view_.live = true;
  } else {
    view_.live = false;
    view_.end = std::max(end, oldest + std::min(view_.span, 10.0));
  }
  viewChanged();
}

void GraphsPage::goLive() {
  view_.live = true;
  viewChanged();
}

void GraphsPage::viewChanged() {
  for (auto* b : spans_->buttons()) b->setChecked(view_.live && std::abs(spans_->id(b) - view_.span) < 0.5);
  live_->setChecked(view_.live);
  const auto span = static_cast<qint64>(std::llround(view_.span));
  QString text = span < 60        ? tr("%1 s").arg(span)
                 : span % 60 == 0 ? tr("%1 min").arg(span / 60)
                                  : fmt::duration(view_.span);
  if (!view_.live) {
    text = tr("%1 ending at %2")
               .arg(text, QDateTime::fromMSecsSinceEpoch(static_cast<qint64>(view_.end * 1000))
                              .toString(QStringLiteral("HH:mm:ss")));
  }
  range_->setText(view_.live ? QString() : text);
  for (const auto& box : charts_) box.chart->update();
}

void GraphsPage::onSnapshot(const Snapshot& s) {
  std::vector<double> values;
  values.reserve(channels_.size());
  bool newlySeen = false;
  for (auto& ch : channels_) {
    const double v = ch.read(s);
    values.push_back(v);
    if (!ch.seen && std::isfinite(v)) {
      ch.seen = true;
      newlySeen = true;
    }
  }
  latest_ = static_cast<double>(s.msecsSinceEpoch) / 1000.0;
  history_->push(latest_, values);
  if (newlySeen) fillList();
  if (isVisible()) {
    for (const auto& box : charts_) box.chart->update();
  }
}

QList<QStringList> GraphsPage::layout() const {
  QList<QStringList> out;
  for (const auto& box : charts_) {
    QStringList ids;
    for (size_t ch : box.chart->channels()) ids << channels_[ch].id;
    out << ids;
  }
  return out;
}

void GraphsPage::exportPng(const ChartBox& box) {
  const QString dir = QStandardPaths::writableLocation(QStandardPaths::PicturesLocation);
  const QString name =
      QStringLiteral("lhwmon-%1-%2.png")
          .arg(box.chart->unit() == QLatin1String("temp") ? QStringLiteral("temperatures") : QStringLiteral("chart"),
               QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd-HHmmss")));
  const QString file =
      QFileDialog::getSaveFileName(this, tr("Save chart as image"), QDir(dir).filePath(name), tr("PNG image (*.png)"));
  if (file.isEmpty()) return;
  box.card->grab().save(file, "PNG");
}

void GraphsPage::exportCsv(const ChartBox& box) {
  const QString dir = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
  const QString name =
      QStringLiteral("lhwmon-%1.csv").arg(QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd-HHmmss")));
  const QString file =
      QFileDialog::getSaveFileName(this, tr("Save samples as CSV"), QDir(dir).filePath(name), tr("CSV file (*.csv)"));
  if (file.isEmpty()) return;
  std::vector<lhw::CsvColumn> columns;
  const bool fahrenheit = fmt::temperatureUnit() == lhw::TemperatureUnit::Fahrenheit;
  for (size_t ch : box.chart->channels()) {
    const GraphChannel& g = channels_[ch];
    lhw::CsvColumn col;
    col.channel = ch;
    const bool temp = g.unit == QLatin1String("temp");
    const QString unit = temp ? fmt::temperatureSymbol() : g.unit;
    col.header = QStringLiteral("%1 · %2 [%3]").arg(g.group, g.name, unit).toStdString();
    if (temp && fahrenheit) {
      col.scale = 1.8;
      col.offset = 32;
    }
    col.decimals = std::max(g.decimals, 1);
    columns.push_back(col);
  }
  const std::string csv = lhw::historyCsv(*history_, columns, box.chart->t0(), box.chart->t1(), [](double t) {
    return QDateTime::fromMSecsSinceEpoch(static_cast<qint64>(std::llround(t * 1000)))
        .toString(Qt::ISODateWithMs)
        .toStdString();
  });
  QFile out(file);
  if (out.open(QIODevice::WriteOnly | QIODevice::Truncate)) out.write(csv.data(), static_cast<qint64>(csv.size()));
}

void GraphsPage::load() {
  const QJsonObject root =
      QJsonDocument::fromJson(QSettings().value(QStringLiteral("graphs/") + machineKey_).toByteArray()).object();
  view_.span = std::clamp(root.value(QStringLiteral("span")).toDouble(300), kMinSpan, 3600.0);
  const QJsonArray charts = root.value(QStringLiteral("charts")).toArray();
  if (root.isEmpty()) {
    // First visit: the processor and graphics temperatures, and their load.
    QStringList temps, loads;
    if (auto cpu = cpuTemperatureIndex(chips_)) {
      int flat = 0;
      for (const auto& chip : chips_) {
        for (const auto& s : chip.sensors) {
          if (flat++ == *cpu) temps << q(s.id);
        }
      }
    }
    loads << QStringLiteral("cpu:load");
    for (const auto& ch : channels_) {
      if (ch.id.startsWith(QLatin1String("gpu:")) && ch.id.endsWith(QLatin1String(":temp"))) temps << ch.id;
      if (ch.id.startsWith(QLatin1String("gpu:")) && ch.id.endsWith(QLatin1String(":load"))) loads << ch.id;
    }
    for (const QStringList& ids : {temps, loads}) {
      std::vector<size_t> list;
      for (const QString& id : ids) {
        if (const int i = channelIndex(id); i >= 0) list.push_back(static_cast<size_t>(i));
      }
      if (!list.empty()) addChart(list);
    }
    return;
  }
  for (const auto& chartValue : charts) {
    std::vector<size_t> list;
    for (const auto& id : chartValue.toArray()) {
      if (const int i = channelIndex(id.toString()); i >= 0) list.push_back(static_cast<size_t>(i));
    }
    if (!list.empty()) addChart(list);
  }
}

void GraphsPage::save() const {
  QJsonArray charts;
  for (const QStringList& ids : layout()) charts.append(QJsonArray::fromStringList(ids));
  const QJsonObject root{{QStringLiteral("span"), view_.span}, {QStringLiteral("charts"), charts}};
  QSettings().setValue(QStringLiteral("graphs/") + machineKey_, QJsonDocument(root).toJson(QJsonDocument::Compact));
}
