#include "GraphChart.h"

#include <QDateTime>
#include <QDragEnterEvent>
#include <QLocale>
#include <QMimeData>
#include <QPainter>
#include <QPainterPath>
#include <QRadialGradient>
#include <algorithm>
#include <cmath>
#include <iterator>
#include <limits>

#include "Format.h"
#include "Theme.h"

const char* const kChannelsMime = "application/x-lhwmon-channels";

namespace {

constexpr int kPlotHeight = 230;
// Up to here every sample is drawn; past it they would be a blur.
constexpr double kFineSpan = 3600;
constexpr double kDay = 24 * 3600;

QDateTime dateTime(double t) { return QDateTime::fromMSecsSinceEpoch(static_cast<qint64>(std::llround(t * 1000))); }
// With the names of the days and months in the interface's language.
QString text(const QDateTime& at, const QString& format) { return QLocale().toString(at, format); }

struct Tick {
  double time;
  QString text;
};

// Marks at round clock times, on the hours and days of this place; no more
// than `most`.
std::vector<Tick> timeTicks(double t0, double t1, double most) {
  static const double steps[] = {5,    10,   15,        30,        60,        120,        300,  600,     900,
                                 1800, 3600, 2 * 3600., 3 * 3600., 6 * 3600., 12 * 3600., kDay, 2 * kDay};
  double step = 2 * kDay;
  for (const double s : steps) {
    if ((t1 - t0) / s <= most) {
      step = s;
      break;
    }
  }
  std::vector<Tick> out;
  if (step < 3600) {
    const QString format = step < 60 ? QStringLiteral("HH:mm:ss") : QStringLiteral("HH:mm");
    const double first = std::ceil(t0 / step), count = std::floor(t1 / step) - first + 1;
    for (int i = 0; i < static_cast<int>(count); i++) {
      const double t = (first + i) * step;
      out.push_back({t, dateTime(t).toString(format)});
    }
    return out;
  }
  const int days = std::max(1, static_cast<int>(step / kDay)), hours = std::min(24, static_cast<int>(step / 3600));
  for (QDate day = dateTime(t0).date(); out.size() < 100; day = day.addDays(days)) {
    for (int h = 0; h < 24; h += hours) {
      const QDateTime at(day, QTime(h, 0));
      const double t = static_cast<double>(at.toMSecsSinceEpoch()) / 1000;
      if (t > t1) return out;
      if (t >= t0) out.push_back({t, text(at, h == 0 ? QStringLiteral("ddd d") : QStringLiteral("HH:mm"))});
    }
  }
  return out;
}

}  // namespace

// ---- GraphData ---------------------------------------------------------------

double GraphData::samplesFrom() const {
  return samples && !samples->empty() ? samples->time(0) : std::numeric_limits<double>::infinity();
}

double GraphData::oldest() const {
  const double sample = samples && !samples->empty() ? samples->time(0) : qQNaN();
  const double digest = digests && !digests->empty() ? digests->time(0) : qQNaN();
  return std::fmin(sample, digest);
}

double GraphData::newest() const {
  if (samples && !samples->empty()) return samples->time(samples->size() - 1);
  return digests && !digests->empty() ? digests->time(digests->size() - 1) : qQNaN();
}

QString momentText(double time, bool seconds) {
  const QDateTime at = dateTime(time);
  const QDate today = QDate::currentDate();
  QString clock = at.toString(seconds ? QStringLiteral("HH:mm:ss") : QStringLiteral("HH:mm"));
  if (at.date() == today) return clock;
  const qint64 ago = at.date().daysTo(today);
  const QString day = ago > 0 && ago < 7                 ? QStringLiteral("ddd d")
                      : at.date().year() == today.year() ? QStringLiteral("d MMM")
                                                         : QStringLiteral("d MMM yyyy");
  return text(at, day) + QLatin1Char(' ') + clock;
}

// ---- GraphChart --------------------------------------------------------------

GraphChart::GraphChart(const GraphData* data, const std::vector<Channel>* channels, const TimeView* view,
                       QWidget* parent)
    : QWidget(parent), data_(data), all_(channels), view_(view) {
  setAcceptDrops(true);
  setMouseTracking(true);
  setMinimumHeight(kPlotHeight);
  setCursor(Qt::CrossCursor);
}

void GraphChart::setChannels(const std::vector<size_t>& channels) {
  channels_ = channels;
  for (auto it = colors_.begin(); it != colors_.end();)
    it = std::find(channels.begin(), channels.end(), it->first) == channels.end() ? colors_.erase(it) : std::next(it);
  for (const size_t ch : channels) {
    if (colors_.count(ch) > 0) continue;
    // The first that nobody has.
    size_t free = 0;
    while (std::any_of(colors_.begin(), colors_.end(), [free](const auto& c) { return c.second == free; })) free++;
    colors_[ch] = free;
  }
  layoutLegend();
  update();
}

QColor GraphChart::colorOf(size_t channel) const {
  const auto& roles = lhw::seriesRoles();
  const auto it = colors_.find(channel);
  const lhw::Rgb c = lhw::paletteFor(theme::scheme())[roles[(it == colors_.end() ? 0 : it->second) % roles.size()]];
  return {c.r, c.g, c.b};
}

QString GraphChart::unit() const { return channels_.empty() ? QString() : (*all_)[channels_.front()].unit; }

double GraphChart::t1() const {
  if (!view_->live) return view_->end;
  const double newest = data_->newest();
  return std::isfinite(newest) ? newest : 0;
}

bool GraphChart::coarse() const { return view_->span > kFineSpan || !data_->samples; }

void GraphChart::refresh() {
  if (coarse() != wideLegend_) layoutLegend();
  update();
}

double GraphChart::toDisplay(double v) const { return unit() == QLatin1String("temp") ? fmt::temperatureValue(v) : v; }

QRectF GraphChart::plotRect() const {
  return QRectF(56, legendHeight_ + 8, width() - 56 - 12, height() - legendHeight_ - 8 - 24);
}

GraphChart::Row GraphChart::nearest(double t) const {
  Row row;
  if (data_->samples && !data_->samples->empty()) {
    row.index = data_->samples->nearest(t);
    row.time = data_->samples->time(row.index);
    row.there = true;
  }
  if (!data_->digests || data_->digests->empty() || t >= data_->samplesFrom()) return row;
  const size_t i = data_->digests->nearest(t);
  const double time = data_->digests->time(i);
  if (!row.there || std::abs(time - t) < std::abs(row.time - t)) row = {true, true, i, time};
  return row;
}

lhw::Bucket GraphChart::valueAt(const Row& row, size_t channel) const {
  if (!row.there) return {};
  if (row.digest) {
    const lhw::Digest d = data_->digests->at(channel, row.index);
    return {d.min, d.max, d.mean};
  }
  const double v = data_->samples->value(channel, row.index);
  return {v, v, v};
}

// ---- Legend

QString GraphChart::legendText(const Channel& ch, const lhw::Bucket& v) const {
  QString mean = channelValueText(ch, v.mean);
  if (!wideLegend_ || !std::isfinite(v.mean)) return mean;
  const QString low = channelValueText(ch, v.min), high = channelValueText(ch, v.max);
  if (low == high) return mean;
  if (ch.unit == QLatin1String("B/s")) return QStringLiteral("%1 (%2 – %3)").arg(mean, low, high);
  const auto bare = [&](double x) { return fmt::number(toDisplay(x), ch.decimals); };
  return QStringLiteral("%1 (%2 – %3)").arg(mean, bare(v.min), bare(v.max));
}

void GraphChart::layoutLegend() {
  legend_.clear();
  wideLegend_ = coarse();
  const QFontMetrics fm(font());
  const double maxW = width() - 16;
  double x = 8, y = 4;
  const double h = fm.height() + 8;
  for (size_t ch : channels_) {
    const Channel& g = (*all_)[ch];
    // Room for "● group · name  000.0 unit  ×".
    const QString text = QStringLiteral("%1 · %2").arg(g.group, g.name);
    const QString value = !wideLegend_                     ? QStringLiteral("0000.00 MiB/s")
                          : g.unit == QLatin1String("B/s") ? QStringLiteral("000.0 MiB/s (000.0 MiB/s – 000.0 MiB/s)")
                                                           : QStringLiteral("0000.0 MHz (0000.0 – 0000.0)");
    const double w = std::min(maxW, 14.0 + fm.horizontalAdvance(text) + 10 + fm.horizontalAdvance(value) + 22);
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

void GraphChart::paintLegend(QPainter& p, const Row& row) const {
  const auto& c = theme::colors();
  const QFontMetrics fm(font());
  for (int i = 0; i < legend_.size() && i < static_cast<int>(channels_.size()); i++) {
    const size_t ch = channels_[static_cast<size_t>(i)];
    const Channel& g = (*all_)[ch];
    const LegendItem& item = legend_[i];
    p.setPen(Qt::NoPen);
    p.setBrush(i == hoverLegend_ ? c.cardHover : c.surface);
    p.drawRoundedRect(item.rect, 8, 8);
    p.setBrush(colorOf(ch));
    p.drawEllipse(QPointF(item.rect.left() + 10, item.rect.center().y()), 4, 4);
    const QString value = legendText(g, valueAt(row, ch));
    const double valueW = fm.horizontalAdvance(value);
    const QRectF textRect = item.rect.adjusted(20, 0, -(valueW + 30), 0);
    p.setPen(c.muted);
    p.drawText(textRect, Qt::AlignVCenter | Qt::AlignLeft,
               fm.elidedText(QStringLiteral("%1 · %2").arg(g.group, g.name), Qt::ElideMiddle,
                             static_cast<int>(textRect.width())));
    p.setPen(c.text);
    p.drawText(QRectF(item.rect.right() - valueW - 26, item.rect.top(), valueW, item.rect.height()),
               Qt::AlignVCenter | Qt::AlignRight, value);
    if (i == hoverLegend_) {
      p.setPen(QPen(c.muted, 1.5));
      const QRectF x = item.close.adjusted(3.5, 3.5, -3.5, -3.5);
      p.drawLine(x.topLeft(), x.bottomRight());
      p.drawLine(x.topRight(), x.bottomLeft());
    }
  }
}

// ---- Plot

void GraphChart::resizeEvent(QResizeEvent*) { layoutLegend(); }

QString GraphChart::axisText(double v, double step) const {
  const QString u = unit();
  if (u == QLatin1String("B/s")) return fmt::bytes(static_cast<quint64>(std::max(0.0, v)), 0) + QStringLiteral("/s");
  int decimals = 0;
  for (double s = step; s < 1 - 1e-9 && decimals < 4; s *= 10) decimals++;
  return fmt::number(v, decimals);
}

void GraphChart::paintTimeAxis(QPainter& p, const QRectF& plot, const QRectF& taken) const {
  const auto& c = theme::colors();
  const QFontMetricsF fm(p.font());
  const double t0 = this->t0();
  for (const Tick& tick : timeTicks(t0, t1(), std::clamp(plot.width() / 58, 3.0, 7.0))) {
    const double x = plot.left() + (tick.time - t0) / view_->span * plot.width();
    p.setPen(QPen(c.grid, 1));
    p.drawLine(QPointF(x, plot.top()), QPointF(x, plot.bottom()));
    const double w = fm.horizontalAdvance(tick.text) / 2 + 2;
    if (x + w > taken.left() && x - w < taken.right()) continue;
    p.setPen(c.faint);
    p.drawText(QRectF(x - 40, plot.bottom() + 4, 80, 16), Qt::AlignCenter, tick.text);
  }
}

void GraphChart::paintMarks(QPainter& p, const QRectF& plot) const {
  const auto& c = theme::colors();
  const double t0 = this->t0(), t1 = this->t1();
  const QFontMetricsF fm(p.font());
  for (const TimeMark& mark : data_->marks) {
    if (mark.time < t0 || mark.time > t1) continue;
    const double x = plot.left() + (mark.time - t0) / view_->span * plot.width();
    p.setPen(QPen(c.warn, 1, Qt::DashLine));
    p.drawLine(QPointF(x, plot.top()), QPointF(x, plot.bottom()));
    const QString text = fm.elidedText(mark.text, Qt::ElideRight, 160);
    const double w = fm.horizontalAdvance(text) + 6;
    p.setPen(c.warn);
    // On the side where there is room.
    const double left = x + w < plot.right() ? x + 4 : x - w;
    p.drawText(QRectF(left, plot.top(), w, fm.height()), Qt::AlignLeft | Qt::AlignVCenter, text);
  }
}

// Per pixel column, the min and max of its samples, so that spikes survive
// however long the span; a gap longer than a few samples breaks the line.
void GraphChart::paintLine(QPainter& p, const QRectF& plot, size_t i, double lo, double hi) const {
  const double t1 = this->t1(), t0 = t1 - view_->span, from = data_->samplesFrom();
  const auto n = static_cast<size_t>(std::max(1.0, plot.width()));
  const double secondsPerColumn = view_->span / static_cast<double>(n);
  const auto columnsIn = [&](double seconds) {
    return static_cast<size_t>(std::ceil(std::max(seconds, 0.001) / secondsPerColumn)) + 1;
  };
  std::vector<lhw::Bucket> samples(n), digests(n);
  size_t sampleGap = 1, digestGap = 1;
  if (data_->samples && from < t1) {
    const lhw::History& h = *data_->samples;
    samples = lhw::bucketize(h, channels_[i], t0, t1, n);
    const double interval = h.size() >= 2 ? (h.time(h.size() - 1) - from) / static_cast<double>(h.size() - 1) : 1;
    sampleGap = columnsIn(interval * 3.5);
  }
  if (data_->digests && t0 < from) {
    digests = lhw::bucketize(*data_->digests, channels_[i], t0, t1, n, from);
    digestGap = columnsIn(data_->digests->step() * 2.5);
  }

  const auto yOf = [&](double v) { return plot.bottom() - (toDisplay(v) - lo) / (hi - lo) * plot.height(); };
  const QColor color = colorOf(channels_[i]);
  QColor faint = color;
  faint.setAlpha(55);
  QPainterPath line;
  // Alone on its chart, a line has its light below it.
  QPolygonF under;
  const auto fillUnder = [&] {
    if (under.size() > 1) {
      under << QPointF(under.last().x(), plot.bottom()) << QPointF(under.first().x(), plot.bottom());
      QColor top = color, bottom = color;
      top.setAlphaF(0.26f);
      bottom.setAlphaF(0);
      QLinearGradient light(plot.topLeft(), plot.bottomLeft());
      light.setColorAt(0, top);
      light.setColorAt(1, bottom);
      p.setPen(Qt::NoPen);
      p.setBrush(light);
      p.drawPolygon(under);
    }
    under.clear();
  };
  QPolygonF high, low;  // the edges of the band under way
  const auto fillBand = [&] {
    if (high.size() > 1) {
      std::reverse(low.begin(), low.end());
      p.setPen(Qt::NoPen);
      p.setBrush(faint);
      p.drawPolygon(high + low);
    }
    high.clear();
    low.clear();
  };
  size_t last = 0;
  bool open = false, lastSample = false;
  for (size_t col = 0; col < n; col++) {
    const bool sample = !std::isnan(samples[col].min);
    const lhw::Bucket& b = sample ? samples[col] : digests[col];
    if (std::isnan(b.min)) continue;
    const bool band = !sample || coarse();
    const double x = plot.left() + (static_cast<double>(col) + 0.5) * plot.width() / static_cast<double>(n);
    const bool joined = open && col - last <= (sample && lastSample ? sampleGap : digestGap);
    if (!joined || !band) fillBand();
    if (!joined) fillUnder();
    const double first = yOf(band ? b.mean : b.min);
    if (joined)
      line.lineTo(x, first);
    else
      line.moveTo(x, first);
    if (channels_.size() == 1) under << QPointF(x, first);
    if (band) {
      high << QPointF(x, yOf(b.max));
      low << QPointF(x, yOf(b.min));
    } else if (std::abs(yOf(b.max) - first) > 0.5) {
      line.lineTo(x, yOf(b.max));
    }
    last = col;
    lastSample = sample;
    open = true;
  }
  fillBand();
  fillUnder();
  p.setPen(QPen(color, 2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
  p.setBrush(Qt::NoBrush);
  p.drawPath(line);
}

// Where each line is now, while the chart follows the readings.
void GraphChart::paintPens(QPainter& p, const QRectF& plot, double lo, double hi) const {
  if (!view_->live || !data_->samples || data_->samples->empty()) return;
  const size_t newest = data_->samples->size() - 1;
  for (const size_t ch : channels_) {
    const double v = data_->samples->value(ch, newest);
    if (!std::isfinite(v)) continue;
    const QPointF at(plot.right(), plot.bottom() - (toDisplay(v) - lo) / (hi - lo) * plot.height());
    const QColor color = colorOf(ch);
    QColor glow = color;
    glow.setAlphaF(0.5f);
    QRadialGradient light(at, 9);
    light.setColorAt(0, glow);
    glow.setAlphaF(0);
    light.setColorAt(1, glow);
    p.setPen(Qt::NoPen);
    p.setBrush(light);
    p.drawEllipse(at, 9, 9);
    p.setPen(QPen(theme::colors().card, 1.5));
    p.setBrush(color);
    p.drawEllipse(at, 3.75, 3.75);
  }
}

void GraphChart::paintEvent(QPaintEvent*) {
  const auto& c = theme::colors();
  QPainter p(this);
  p.setRenderHint(QPainter::Antialiasing);
  const QRectF plot = plotRect();
  const double t1 = this->t1(), t0 = t1 - view_->span;

  // The row under the cursor, or the latest one.
  Row row;
  bool hovering = hoverX_ >= plot.left() && hoverX_ <= plot.right();
  if (hovering) {
    const double t = t0 + (hoverX_ - plot.left()) / plot.width() * view_->span;
    row = nearest(t);
    const double near = std::max({2.0, view_->span / plot.width() * 8, row.digest ? data_->digests->step() : 0.0});
    hovering = row.there && std::abs(row.time - t) < near;
  }
  if (!hovering) row = nearest(data_->samples ? std::numeric_limits<double>::max() : t1);
  paintLegend(p, row);

  // Value scale over what is visible.
  double lo = 0, hi = 0;
  bool any = false;
  const auto include = [&](double a, double b) {
    a = toDisplay(a);
    b = toDisplay(b);
    lo = any ? std::min(lo, a) : a;
    hi = any ? std::max(hi, b) : b;
    any = true;
  };
  for (size_t ch : channels_) {
    double a = 0, b = 0;
    if (data_->samples && lhw::rangeOf(*data_->samples, ch, t0, t1, a, b)) include(a, b);
    if (data_->digests && lhw::rangeOf(*data_->digests, ch, t0, std::min(t1, data_->samplesFrom()), a, b))
      include(a, b);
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

  p.setPen(Qt::NoPen);
  p.setBrush(dropping_ ? QColor(c.accent.red(), c.accent.green(), c.accent.blue(), 18) : QColor(Qt::transparent));
  p.drawRoundedRect(plot.adjusted(-4, -4, 4, 4), 8, 8);
  QFont small = font();
  small.setPointSizeF(small.pointSizeF() * 0.85);
  p.setFont(small);
  for (double v : ticks) {
    const double y = plot.bottom() - (v - lo) / (hi - lo) * plot.height();
    p.setPen(QPen(c.grid, 1));
    p.drawLine(QPointF(plot.left(), y), QPointF(plot.right(), y));
    p.setPen(c.faint);
    p.drawText(QRectF(0, y - 8, plot.left() - 8, 16), Qt::AlignRight | Qt::AlignVCenter, axisText(v, step));
  }
  const bool cursor = hovering && !dragging_ && !channels_.empty();
  const double x = std::clamp(plot.left() + (row.time - t0) / view_->span * plot.width(), plot.left(), plot.right());
  const QString when = cursor ? momentText(row.time, !row.digest || data_->digests->step() < 60) : QString();
  QRectF box;
  if (cursor) {
    const double w = QFontMetricsF(small).horizontalAdvance(when) + 14;
    box = QRectF(std::clamp(x - w / 2, plot.left(), plot.right() - w), plot.bottom() + 2, w, 20);
  }
  paintTimeAxis(p, plot, box);

  if (channels_.empty()) {
    p.setFont(font());
    p.setPen(c.faint);
    p.drawText(plot, Qt::AlignCenter, tr("Drag sensors from the list onto this chart"));
    return;
  }

  p.save();
  p.setClipRect(plot.adjusted(-2, -2, 2, 2));
  for (size_t i = 0; i < channels_.size(); i++) paintLine(p, plot, i, lo, hi);
  p.restore();
  paintPens(p, plot, lo, hi);
  paintMarks(p, plot);

  // Cursor: a line and the value of each channel at that time.
  if (!cursor) return;
  const auto yOf = [&](double v) { return plot.bottom() - (toDisplay(v) - lo) / (hi - lo) * plot.height(); };
  p.setPen(QPen(c.muted, 1, Qt::DashLine));
  p.drawLine(QPointF(x, plot.top()), QPointF(x, plot.bottom()));
  for (size_t i = 0; i < channels_.size(); i++) {
    const double v = valueAt(row, channels_[i]).mean;
    if (!std::isfinite(v)) continue;
    p.setPen(QPen(c.window, 1.5));
    p.setBrush(colorOf(channels_[i]));
    p.drawEllipse(QPointF(x, yOf(v)), 3.5, 3.5);
  }
  p.setFont(small);
  p.setPen(Qt::NoPen);
  p.setBrush(c.cardHover);
  p.drawRoundedRect(box, 6, 6);
  p.setPen(c.text);
  p.drawText(box, Qt::AlignCenter, when);
}

// ---- Mouse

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
  if (!e->mimeData()->hasFormat(QString::fromLatin1(kChannelsMime))) return;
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
      QString::fromUtf8(e->mimeData()->data(QString::fromLatin1(kChannelsMime))).split('\n', Qt::SkipEmptyParts));
  e->acceptProposedAction();
}
