#include "Widgets.h"

#include <QAbstractButton>
#include <QAbstractItemView>
#include <QAbstractSpinBox>
#include <QApplication>
#include <QComboBox>
#include <QDialog>
#include <QFocusEvent>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QHelpEvent>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>
#include <QScreen>
#include <QScrollArea>
#include <QScrollBar>
#include <QStackedWidget>
#include <QStyle>
#include <QStyleOptionButton>
#include <QTextDocument>
#include <QTimer>
#include <QToolButton>
#include <QToolTip>
#include <QTreeWidget>
#include <QVBoxLayout>
#include <algorithm>
#include <cmath>

#include "Format.h"
#include "Icons.h"
#include "Theme.h"

namespace {

QColor faded(QColor color, double alpha) {
  color.setAlphaF(static_cast<float>(color.alphaF() * alpha));
  return color;
}

// `stops` with their opacity going from one value to another.
QGradientStops fading(QGradientStops stops, double from, double to) {
  for (auto& [at, color] : stops) color = faded(color, from + (to - from) * at);
  return stops;
}

QLinearGradient along(const QPointF& from, const QPointF& to, const QGradientStops& stops) {
  QLinearGradient g(from, to);
  g.setStops(stops);
  return g;
}

constexpr double kArea = 0.34;  // how much of its colour a line has right below it

// How steep the line is at a reading, given the steps to it and from it (Fritsch
// and Carlson): level at a peak, so that the line never goes past a reading.
double slope(double before, double after) { return before * after > 0 ? 2 * before * after / (before + after) : 0; }

}  // namespace

SeriesInk seriesInk(const QRectF& rect, const QColor& color, bool area, qreal width) {
  SeriesInk ink;
  ink.line = color;
  ink.width = width;
  if (area) ink.area = along(rect.topLeft(), rect.bottomLeft(), {{0, faded(color, kArea)}, {1, faded(color, 0)}});
  return ink;
}

void paintPen(QPainter& p, const QPointF& at, const QColor& color, const QColor& ring, qreal size) {
  const qreal reach = kPenLight * size, point = 3.75 * size;
  QRadialGradient light(at, reach);
  light.setColorAt(0, faded(color, 0.55));
  light.setColorAt(1, faded(color, 0));
  p.setPen(Qt::NoPen);
  p.setBrush(light);
  p.drawEllipse(at, reach, reach);
  p.setPen(QPen(ring, 1.5 * size));
  p.setBrush(color);
  p.drawEllipse(at, point, point);
}

QString legendText(const QList<QPair<QString, QColor>>& lines) {
  QStringList out;
  for (const auto& [name, color] : lines)
    out << QStringLiteral("<span style=\"color:%1\">●</span>&nbsp;%2").arg(color.name(), name.toHtmlEscaped());
  return out.join(QStringLiteral(" &nbsp; "));
}

void paintSeries(QPainter& p, const QRectF& rect, const lhw::Series& series, const SeriesInk& ink, double lo,
                 double hi) {
  const size_t n = series.size();
  const size_t cap = series.capacity();
  if (n == 0 || cap < 2 || !(hi > lo)) return;
  const double step = rect.width() / static_cast<double>(cap - 1);
  const double x0 = rect.right() - static_cast<double>(n - 1) * step;
  auto yOf = [&](double v) {
    const double t = std::clamp((v - lo) / (hi - lo), 0.0, 1.0);
    return rect.bottom() - t * rect.height();
  };

  // Split into runs of finite samples; each run is one path.
  QList<QPolygonF> runs;
  QPolygonF cur;
  for (size_t i = 0; i < n; i++) {
    const double v = series.at(i);
    if (!std::isfinite(v)) {
      if (!cur.isEmpty()) runs.push_back(cur);
      cur.clear();
      continue;
    }
    cur << QPointF(x0 + static_cast<double>(i) * step, yOf(v));
  }
  if (!cur.isEmpty()) runs.push_back(cur);

  p.save();
  p.setRenderHint(QPainter::Antialiasing);
  for (const QPolygonF& run : runs) {
    if (run.size() == 1) {
      p.setPen(Qt::NoPen);
      p.setBrush(ink.line);
      p.drawEllipse(run.first(), ink.width, ink.width);
      continue;
    }
    QPainterPath line(run.first());
    double from = run[1].y() - run[0].y();
    for (int i = 1; i < run.size(); i++) {
      const QPointF a = run[i - 1], b = run[i];
      const double rise = b.y() - a.y(), third = (b.x() - a.x()) / 3;
      const double to = i + 1 < run.size() ? slope(rise, run[i + 1].y() - b.y()) : rise;
      line.cubicTo(QPointF(a.x() + third, a.y() + from / 3), QPointF(b.x() - third, b.y() - to / 3), b);
      from = to;
    }
    if (ink.area.style() != Qt::NoBrush) {
      QPainterPath area = line;
      area.lineTo(run.last().x(), rect.bottom() + ink.floor);
      area.lineTo(run.first().x(), rect.bottom() + ink.floor);
      area.closeSubpath();
      p.fillPath(area, ink.area);
    }
    p.setPen(QPen(ink.line, ink.width, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.setBrush(Qt::NoBrush);
    p.drawPath(line);
  }
  p.restore();
}

QFont figures(QFont font, double scale) {
  font.setPointSizeF(font.pointSizeF() * scale);
  font.setWeight(QFont::Bold);
#if QT_VERSION >= QT_VERSION_CHECK(6, 7, 0)
  font.setFeature(QFont::Tag("tnum"), 1);
#endif
  return font;
}

// ---- LiveChart --------------------------------------------------------------

namespace {

constexpr qreal kPaperEdge = 2;  // room for half the width of a line

// The value under the pen when the paper is `at` of the way to the newest
// reading: on the curve that paintSeries() draws between the last two.
double underPen(const lhw::Series& series, double at) {
  const size_t n = series.size();
  const double b = series.last();
  if (n < 2 || at >= 1 || !std::isfinite(b)) return b;
  const double a = series.at(n - 2);
  if (!std::isfinite(a)) return b;
  const double rise = b - a, before = n > 2 ? a - series.at(n - 3) : rise;
  const double from = std::isfinite(before) ? slope(before, rise) : rise, t = at, u = 1 - at;
  return a * u * u * (1 + 2 * t) + from * t * u * u + b * t * t * (3 - 2 * t) - rise * t * t * u;
}

}  // namespace

LiveChart::LiveChart(QWidget* parent)
    : QWidget(parent), pen_(this, 420, motion::kReading), low_(this, 420), high_(this, 420) {
  setMinimumHeight(60);
}

void LiveChart::add(const lhw::Series* series, const QColor& color, Ink ink, double crit) {
  lines_.push_back({series, color, ink, crit});
}
void LiveChart::addSeries(const lhw::Series* series, const QColor& color) { add(series, color, Ink::Color, 0); }
void LiveChart::addLoad(const lhw::Series* series) { add(series, theme::colors().accent, Ink::Load, 0); }
void LiveChart::addTemperature(const lhw::Series* series, double crit) {
  add(series, theme::colors().heat, Ink::Temperature, crit);
}

void LiveChart::clear() {
  lines_.clear();
  revision_ = 0;  // what comes next starts anew, scale included
  drawnFor_.clear();
  pen_.finish();
  update();
}

void LiveChart::setRange(double lo, double hi) {
  fixed_ = true;
  zeroBased_ = false;
  lo_ = lo;
  hi_ = hi;
}

void LiveChart::setAutoRange(double minSpan) {
  fixed_ = false;
  zeroBased_ = false;
  minSpan_ = minSpan;
}

void LiveChart::setAutoTop(double minTop) {
  fixed_ = false;
  zeroBased_ = true;
  minSpan_ = minTop;
}

void LiveChart::setBleed(qreal radius) {
  bleed_ = radius;
  showScale_ = false;
}

lhw::Scale LiveChart::wanted() const {
  if (fixed_) return {lo_, hi_};
  double lo = 0, hi = 0;
  bool any = false;
  for (const Line& l : lines_) {
    double a = 0, b = 0;
    if (!l.series->historyRange(a, b)) continue;
    lo = any ? std::min(lo, a) : a;
    hi = any ? std::max(hi, b) : b;
    any = true;
  }
  if (!any) return {0, minSpan_};
  if (zeroBased_) lo = std::min(0.0, lo);
  const lhw::Scale fits = lhw::roundScale(lo, hi, minSpan_);
  // The one there is stays while it will do: the lines would jump up and down
  // with every reading that comes in or goes out.
  const bool holds = scale_.lo <= lo && hi <= scale_.hi && scale_.hi - scale_.lo <= 1.7 * (fits.hi - fits.lo);
  return revision_ > 0 && holds ? scale_ : fits;
}

QRectF LiveChart::plot() const {
  // From edge to edge: the area goes on down to the card's edge.
  if (bleed_ > 0) return QRectF(rect()).adjusted(0, kPenLight, -kPenLight - 5, -7);
  if (!showScale_) return QRectF(rect()).adjusted(1, 6, -kPenLight, -6);
  // The labels are centred on the first and last line: room for their halves.
  const int labels = fontMetrics().horizontalAdvance(QStringLiteral("0000%1").arg(unit_)) + 6;
  return QRectF(rect()).adjusted(1, 8, -labels - kPenLight, -8);
}

SeriesInk LiveChart::inkOf(const Line& line, const QRectF& rect, double lo, double hi) const {
  const bool alone = lines_.size() == 1;
  SeriesInk ink;
  ink.width = 2;
  ink.floor = bleed_ > 0 ? height() - plot().bottom() : 0;
  const QPointF top = rect.topLeft(), bottom(rect.left(), rect.bottom() + ink.floor);
  if (line.ink != Ink::Color) {
    const auto stops = line.ink == Ink::Load ? theme::loadStops(hi, lo) : theme::temperatureStops(hi, lo, line.crit);
    ink.line = along(top, rect.bottomLeft(), stops);
    ink.area = along(top, bottom, fading(stops, kArea, 0));
    return ink;
  }
  const QColor color = theme::live(line.color);
  // Alone, it comes from the next hue; with others it is known by its colour.
  if (alone) {
    QLinearGradient g(rect.topRight(), rect.topLeft());
    g.setStops(theme::duotone(color));
    ink.line = g;
  } else {
    ink.line = color;
  }
  if (lines_.size() <= 2)
    ink.area = along(top, bottom, {{0, faded(color, alone ? kArea : kArea * 0.7)}, {1, faded(color, 0)}});
  return ink;
}

// The lines with the newest reading at the right end, on a sheet a little
// larger than `rect`.
void LiveChart::draw(const QRectF& rect, double lo, double hi) {
  const qreal dpr = devicePixelRatioF();
  const QSizeF size(rect.width() + 2 * kPaperEdge, height());
  paper_ = QPixmap((size * dpr).toSize().expandedTo({1, 1}));
  paper_.setDevicePixelRatio(dpr);
  paper_.fill(Qt::transparent);
  QPainter p(&paper_);
  const QRectF to(kPaperEdge, rect.top(), rect.width(), rect.height());
  for (const Line& l : lines_) paintSeries(p, to, *l.series, inkOf(l, to, lo, hi), lo, hi);
  // The oldest readings fade away rather than being cut off.
  const qreal fade = std::min(48.0, rect.width() * 0.2);
  p.setCompositionMode(QPainter::CompositionMode_DestinationIn);
  p.fillRect(QRectF(0, 0, fade, size.height()), along({0, 0}, {fade, 0}, {{0, QColor(0, 0, 0, 0)}, {1, Qt::black}}));
}

void LiveChart::paintEvent(QPaintEvent*) {
  const auto& c = theme::colors();
  const QRectF r = plot();
  if (r.width() < 4 || r.height() < 4) return;

  size_t revision = 1;
  size_t steps = 2;
  for (const Line& l : lines_) {
    revision += l.series->revision();
    steps = std::max(steps, l.series->capacity());
  }
  const double step = r.width() / static_cast<double>(steps - 1);
  if (revision != revision_) {
    const bool first = revision_ == 0;
    const lhw::Scale before = scale_;
    scale_ = wanted();
    if (first) {
      low_.jump(scale_.lo);
      high_.jump(scale_.hi);
    } else {
      if (!(scale_ == before)) {
        low_.to(scale_.lo);
        high_.to(scale_.hi);
      }
      if (motion::allowed(this)) pen_.start();
    }
    revision_ = revision;
  }
  const double lo = low_.now(), hi = high_.now();
  const QString now = QStringLiteral("%1 %2 %3 %4 %5 %6 %7")
                          .arg(revision)
                          .arg(lo)
                          .arg(hi)
                          .arg(width())
                          .arg(height())
                          .arg(devicePixelRatioF())
                          .arg(theme::revision());
  if (now != drawnFor_) {
    draw(r, lo, hi);
    drawnFor_ = now;
  }

  QPainter p(this);
  p.setRenderHint(QPainter::Antialiasing);
  if (showScale_) {
    QFont f = font();
    f.setPointSizeF(f.pointSizeF() * 0.8);
    p.setFont(f);
    const double half = (scale_.hi - scale_.lo) / 2;
    int decimals = 0;
    for (double s = half; s > 0 && std::abs(s - std::round(s)) > s * 1e-6 && decimals < 3; s *= 10) decimals++;
    for (const int i : {0, 1, 2}) {
      const qreal y = r.top() + r.height() * i / 2.0;
      p.setPen(QPen(c.grid, 1));
      p.drawLine(QPointF(r.left(), y), QPointF(r.right(), y));
      p.setPen(c.faint);
      p.drawText(QRectF(r.right() + kPenLight + 3, y - 8, width() - r.right() - kPenLight - 3, 16),
                 Qt::AlignLeft | Qt::AlignVCenter, fmt::number(scale_.hi - half * i, decimals));
    }
  }

  const double at = pen_.at();
  p.save();
  if (bleed_ > 0) {
    QPainterPath card;
    card.addRoundedRect(QRectF(0, -2 * bleed_, width(), height() + 2 * bleed_), bleed_, bleed_);
    p.setClipPath(card);
    p.setClipRect(QRectF(0, 0, r.right(), height()), Qt::IntersectClip);
  } else {
    p.setClipRect(QRectF(0, 0, r.right(), height()));
  }
  p.drawPixmap(QPointF(r.left() - kPaperEdge + (1 - at) * step, 0), paper_);
  p.restore();

  for (const Line& l : lines_) {
    const double v = underPen(*l.series, at);
    if (!std::isfinite(v) || !(hi > lo)) continue;
    const QPointF pen(r.right(), r.bottom() - std::clamp((v - lo) / (hi - lo), 0.0, 1.0) * r.height());
    const QColor color = l.ink == Ink::Load          ? theme::loadColor(v)
                         : l.ink == Ink::Temperature ? theme::temperatureColor(v, l.crit)
                                                     : theme::live(l.color);
    paintPen(p, pen, color, c.card);
  }
}

// ---- Meter --------------------------------------------------------------------

void paintBar(QPainter& p, const QRectF& rect, double value, const QGradientStops& stops, const QColor& color) {
  const qreal radius = rect.height() / 2;
  p.setPen(Qt::NoPen);
  p.setBrush(theme::colors().grid);
  p.drawRoundedRect(rect, radius, radius);
  if (!theme::highContrast()) {
    p.setBrush(faded(color, 0.10));
    p.drawRoundedRect(rect, radius, radius);
  }
  if (!(value > 0)) return;
  p.setBrush(along(rect.topLeft(), rect.topRight(), stops));
  p.drawRoundedRect(QRectF(rect.topLeft(), QSizeF(std::max(rect.height(), rect.width() * value), rect.height())),
                    radius, radius);
}

Meter::Meter(QWidget* parent) : QWidget(parent), value_(this), color_(theme::colors().accent) { setFixedHeight(8); }

void Meter::set(double fraction, const QColor& color, bool load) {
  if (load != load_ || color != color_) update();
  load_ = load;
  color_ = color;
  value_.to(std::isfinite(fraction) ? std::clamp(fraction, 0.0, 1.0) : 0.0);
}
void Meter::setValue(double fraction, const QColor& color) { set(fraction, color, false); }
void Meter::setLoad(double fraction) { set(fraction, theme::colors().accent, true); }

void Meter::paintEvent(QPaintEvent*) {
  QPainter p(this);
  p.setRenderHint(QPainter::Antialiasing);
  const QColor color = theme::live(color_);
  const double value = value_.now();
  paintBar(p, rect(), value, load_ ? theme::loadStops(0, 100) : theme::duotone(color),
           load_ ? theme::loadColor(value * 100) : color);
}

// ---- SpinningIcon -----------------------------------------------------------

SpinningIcon::SpinningIcon(const QString& icon, const QColor& color, QWidget* parent)
    : QWidget(parent), icon_(icon), color_(color) {
  setFixedSize(30, 30);
}

void SpinningIcon::setRpm(double rpm) {
  turns_ = std::isfinite(rpm) && rpm > 0 ? std::min(2.0, 0.25 + rpm / 2000) : 0;
  const bool turn = turns_ > 0 && motion::allowed(this);
  if (turn && timer_ == 0) {
    since_.start();
    timer_ = startTimer(40, Qt::PreciseTimer);
  } else if (!turn && timer_ != 0) {
    killTimer(timer_);
    timer_ = 0;
  }
}

void SpinningIcon::timerEvent(QTimerEvent*) {
  if (!motion::allowed(this)) {
    killTimer(timer_);
    timer_ = 0;
    return;
  }
  // The blades are four, a quarter of a turn apart: never as far in one step.
  angle_ = std::fmod(angle_ + std::min(45.0, turns_ * 360 * static_cast<double>(since_.restart()) / 1000), 360.0);
  update();
}

void SpinningIcon::paintEvent(QPaintEvent*) {
  QPainter p(this);
  p.setRenderHint(QPainter::Antialiasing);
  p.setRenderHint(QPainter::SmoothPixmapTransform);
  const QColor color = theme::live(color_);
  const QRectF r = rect();
  p.setPen(Qt::NoPen);
  p.setBrush(along(r.topLeft(), r.bottomRight(), theme::duotone(color, 1, 0.24, 0.10)));
  p.drawRoundedRect(r, 9, 9);
  constexpr int kSide = 20;
  p.translate(r.center());
  p.rotate(angle_);
  const QPixmap pm = icons::pixmap(icon_, color, kSide, devicePixelRatioF());
  p.drawPixmap(QPointF(-kSide / 2.0, -kSide / 2.0), pm);
}

// ---- Card -----------------------------------------------------------------

Card::Card(QWidget* parent) : QFrame(parent) { setAttribute(Qt::WA_StyledBackground, false); }

void Card::setHue(const QColor& hue) {
  hue_ = hue;
  surface_ = {};
  update();
}

void Card::hideEvent(QHideEvent* e) {
  surface_ = {};
  QFrame::hideEvent(e);
}

void Card::paintEvent(QPaintEvent*) {
  if (surface_.isNull() || surfaceSize_ != size() || surfaceRevision_ != theme::revision()) {
    surface_ = theme::cardSurface(size(), hue_);
    surfaceSize_ = size();
    surfaceRevision_ = theme::revision();
  }
  QPainter p(this);
  p.setRenderHint(QPainter::Antialiasing);
  theme::paintCard(p, rect(), kRadius, surface_);
}

QLabel* iconBadge(const QString& icon, const QColor& color, int side) {
  auto* badge = new QLabel;
  badge->setFixedSize(side, side);
  badge->setAlignment(Qt::AlignCenter);
  QColor from = theme::live(color), to = theme::partner(color);
  from.setAlphaF(0.26f);
  to.setAlphaF(0.10f);
  badge->setStyleSheet(QStringLiteral("background: qlineargradient(x1:0, y1:0, x2:1, y2:1, stop:0 %1, stop:1 %2); "
                                      "border-radius: 9px;")
                           .arg(from.name(QColor::HexArgb), to.name(QColor::HexArgb)));
  icons::setLabelIcon(badge, icon, color, side * 3 / 5);
  return badge;
}

// ---- StatCard ---------------------------------------------------------------

StatCard::StatCard(const QString& icon, const QColor& accent, const QString& caption, QWidget* parent) : Card(parent) {
  const auto& c = theme::colors();
  setHue(accent);
  all_ = new QVBoxLayout(this);
  all_->setContentsMargins(0, 0, 0, 0);
  all_->setSpacing(0);
  auto* v = new QVBoxLayout;
  v->setContentsMargins(16, 14, 16, 0);
  v->setSpacing(6);
  all_->addLayout(v);

  auto* top = new QHBoxLayout;
  top->setSpacing(10);
  auto* cap = new QLabel(caption);
  cap->setStyleSheet(QStringLiteral("color: %1; font-weight: 600;").arg(c.muted.name()));
  top->addWidget(iconBadge(icon, accent));
  top->addWidget(cap, 1);
  v->addLayout(top);

  auto* valueRow = new QHBoxLayout;
  valueRow->setSpacing(5);
  value_ = new ElidedLabel(QStringLiteral("—"));  // not always a number
  value_->setTextFormat(Qt::PlainText);
  value_->setFont(figures(value_->font(), 2.1));
  value_->setStyleSheet(QStringLiteral("color: %1;").arg(c.text.name()));
  unit_ = new QLabel;
  unit_->setStyleSheet(QStringLiteral("color: %1; font-weight: 600;").arg(c.muted.name()));
  valueRow->addWidget(value_, 0, Qt::AlignBaseline);
  valueRow->addWidget(unit_, 0, Qt::AlignBaseline);
  valueRow->addStretch(1);
  v->addLayout(valueRow);

  detail_ = new QLabel;
  detail_->setTextFormat(Qt::PlainText);
  detail_->setStyleSheet(QStringLiteral("color: %1;").arg(c.muted.name()));
  detail_->setWordWrap(true);
  v->addWidget(detail_);

  // Side by side, cards have their names, values and details in line, and the
  // rest at the bottom.
  all_->addStretch(1);
  body_ = new QVBoxLayout;
  body_->setContentsMargins(16, 8, 16, 14);
  body_->setSpacing(6);
  all_->addLayout(body_);
}

void StatCard::setChart(LiveChart* chart, int height) {
  chart->setBleed(kRadius - 1);
  chart->setFixedHeight(height);
  body_->setContentsMargins(16, 8, 16, 2);
  auto* edge = new QVBoxLayout;  // the card keeps its border
  edge->setContentsMargins(1, 0, 1, 1);
  edge->addWidget(chart);
  all_->addLayout(edge);
}

void StatCard::setValue(const QString& value, const QString& unit) {
  value_->setText(value);
  unit_->setText(unit);
}

void StatCard::setDetail(const QString& detail) { detail_->setText(detail); }

void StatCard::setValueColor(const QColor& color) {
  const QString sheet = QStringLiteral("color: %1;").arg(color.name());
  if (value_->styleSheet() != sheet) value_->setStyleSheet(sheet);
}

// ---- InfoCard -----------------------------------------------------------------

InfoCard::InfoCard(const InfoSection& section, QWidget* parent) : Card(parent) {
  const auto& c = theme::colors();
  auto* v = new QVBoxLayout(this);
  v->setContentsMargins(18, 14, 18, 14);
  v->setSpacing(10);

  auto* head = new QHBoxLayout;
  head->setSpacing(8);
  if (!section.icon.isEmpty()) {
    auto* ic = new QLabel;
    icons::setLabelIcon(ic, section.icon, c.accent, 18);
    head->addWidget(ic);
  }
  auto* title = new QLabel(section.title);
  title->setTextFormat(Qt::PlainText);
  title->setStyleSheet(QStringLiteral("color: %1; font-weight: 700; font-size: 11.5pt;").arg(c.text.name()));
  head->addWidget(title, 1);
  v->addLayout(head);

  auto* grid = new QGridLayout;
  grid->setHorizontalSpacing(18);
  grid->setVerticalSpacing(7);
  grid->setColumnStretch(1, 1);
  int row = 0;
  for (const InfoRow& r : section.rows) {
    auto* f = new QLabel(r.field);
    f->setTextFormat(Qt::PlainText);
    f->setStyleSheet(QStringLiteral("color: %1;").arg(c.muted.name()));
    f->setAlignment(Qt::AlignLeft | Qt::AlignTop);
    auto* val = new QLabel(r.value);
    val->setTextFormat(Qt::PlainText);
    val->setStyleSheet(QStringLiteral("color: %1;").arg(c.text.name()));
    val->setTextInteractionFlags(Qt::TextSelectableByMouse);
    val->setWordWrap(true);
    grid->addWidget(f, row, 0);
    grid->addWidget(val, row, 1);
    row++;
  }
  v->addLayout(grid);
  v->addStretch(1);
}

// ---- SectionCard --------------------------------------------------------------

SectionCard::SectionCard(const QString& icon, const QString& title, QWidget* parent) : Card(parent) {
  const auto& c = theme::colors();
  auto* v = new QVBoxLayout(this);
  v->setContentsMargins(18, 14, 18, 16);
  v->setSpacing(12);

  // The note at the right end, or below the title where both do not fit.
  auto* head = new FlowLayout(8, 4);
  if (!icon.isEmpty()) {
    auto* ic = new QLabel;
    icons::setLabelIcon(ic, icon, c.accent, 18);
    head->addWidget(ic);
  }
  auto* t = new ElidedLabel(title);
  t->setStyleSheet(QStringLiteral("color: %1; font-weight: 700; font-size: 11.5pt;").arg(c.text.name()));
  head->addWidget(t);
  head->addSpring();
  note_ = new QLabel;
  note_->setStyleSheet(QStringLiteral("color: %1;").arg(c.muted.name()));
  note_->setTextFormat(Qt::RichText);
  head->addWidget(note_);
  v->addLayout(head);

  body_ = new QVBoxLayout;
  body_->setSpacing(8);
  v->addLayout(body_);
}

void SectionCard::setNote(const QString& note) { note_->setText(note); }

// ---- LiveInfoCard ----------------------------------------------------------------

LiveInfoCard::LiveInfoCard(const QString& icon, const QString& title, QWidget* parent)
    : SectionCard(icon, title, parent) {
  grid_ = new QGridLayout;
  grid_->setHorizontalSpacing(18);
  grid_->setVerticalSpacing(7);
  grid_->setColumnStretch(1, 1);
  body()->addLayout(grid_);
  body()->addStretch(1);
}

void LiveInfoCard::setRow(const QString& key, const QString& field, const QString& value, const QString& tooltip) {
  put(key, field, value, tooltip, false);
}

void LiveInfoCard::setRichRow(const QString& key, const QString& field, const QString& html, const QString& tooltip) {
  put(key, field, html, tooltip, true);
}

void LiveInfoCard::put(const QString& key, const QString& field, const QString& value, const QString& tooltip,
                       bool rich) {
  const auto& c = theme::colors();
  auto it = rows_.find(key);
  if (value.isEmpty()) {
    marked_.remove(key);
    if (it != rows_.end()) {
      it->field->setVisible(false);
      it->value->setVisible(false);
    }
    return;
  }
  marked_.insert(key);
  if (it == rows_.end()) {
    Row r;
    r.field = new QLabel(field);
    r.field->setTextFormat(Qt::PlainText);
    r.field->setStyleSheet(QStringLiteral("color: %1;").arg(c.muted.name()));
    r.field->setAlignment(Qt::AlignLeft | Qt::AlignTop);
    r.value = new QLabel;
    r.value->setStyleSheet(QStringLiteral("color: %1;").arg(c.text.name()));
    r.value->setWordWrap(true);
    const int row = grid_->rowCount();
    grid_->addWidget(r.field, row, 0);
    grid_->addWidget(r.value, row, 1);
    it = rows_.insert(key, r);
  }
  it->field->setText(field);
  it->field->setToolTip(tooltip);
  const Qt::TextFormat format = rich ? Qt::RichText : Qt::PlainText;
  if (it->value->textFormat() != format) {
    it->value->setTextFormat(format);
    it->value->setTextInteractionFlags(rich ? Qt::TextSelectableByMouse | Qt::LinksAccessibleByMouse
                                            : Qt::TextInteractionFlags(Qt::TextSelectableByMouse));
  }
  if (it->value->text() != value) it->value->setText(value);
  it->field->setVisible(true);
  it->value->setVisible(true);
}

void LiveInfoCard::hideUnmarked() {
  for (auto it = rows_.begin(); it != rows_.end(); ++it) {
    const bool show = marked_.contains(it.key());
    it->field->setVisible(show);
    it->value->setVisible(show);
  }
}

// ---- SegmentBar ------------------------------------------------------------------

SegmentBar::SegmentBar(QWidget* parent) : QWidget(parent) {
  setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
  setFixedHeight(52);
}

void SegmentBar::setSegments(const QList<Segment>& segments, double total) {
  segments_ = segments;
  total_ = total;
  update();
}

void SegmentBar::paintEvent(QPaintEvent*) {
  const auto& c = theme::colors();
  QPainter p(this);
  p.setRenderHint(QPainter::Antialiasing);
  const QRectF bar(0, 0, width(), 14);
  QPainterPath clip;
  clip.addRoundedRect(bar, 7, 7);
  p.setClipPath(clip);
  p.setPen(Qt::NoPen);
  if (!(total_ > 0)) {
    p.fillRect(bar, c.grid);
  } else {
    qreal x = bar.left();
    for (const Segment& s : segments_) {
      const qreal w = bar.width() * std::clamp(s.value / total_, 0.0, 1.0);
      if (w <= 0) continue;
      // What the card is made of shows between two parts, and keeps them apart.
      const QRectF part(x, bar.top(), std::max<qreal>(1, w - 2), bar.height());
      p.setBrush(along(part.topLeft(), part.topRight(), theme::duotone(theme::live(s.color), 0.45)));
      p.drawRoundedRect(part, 3, 3);
      x += w;
    }
  }
  p.setClipping(false);

  // Legend.
  QFont bold = font();
  bold.setWeight(QFont::DemiBold);
  const QFontMetricsF fm(font()), fmb(bold);
  qreal x = 0;
  const qreal y = bar.bottom() + 14;
  for (const Segment& s : segments_) {
    p.setPen(Qt::NoPen);
    p.setBrush(theme::live(s.color));
    p.drawEllipse(QRectF(x, y + 5, 9, 9));
    x += 15;
    p.setFont(font());
    p.setPen(c.muted);
    p.drawText(QPointF(x, y + 13), s.label);
    x += fm.horizontalAdvance(s.label) + 6;
    p.setFont(bold);
    p.setPen(c.text);
    p.drawText(QPointF(x, y + 13), s.amount);
    x += fmb.horizontalAdvance(s.amount) + 26;
  }
}

// ---- BadgeFlow ------------------------------------------------------------------

namespace {
constexpr qreal kBadgeH = 26, kBadgeGap = 6, kBadgePadX = 10;
}

BadgeFlow::BadgeFlow(QWidget* parent) : QWidget(parent) {
  QSizePolicy sp(QSizePolicy::Preferred, QSizePolicy::Preferred);
  sp.setHeightForWidth(true);
  setSizePolicy(sp);
}

void BadgeFlow::setBadges(const QList<Badge>& badges) {
  badges_ = badges;
  updateGeometry();
  update();
}

QList<QRectF> BadgeFlow::layoutFor(int width) const {
  QList<QRectF> out;
  QFont f = font();
  f.setWeight(QFont::DemiBold);
  const QFontMetricsF fm(f);
  qreal x = 0, y = 0;
  for (const Badge& b : badges_) {
    const qreal w = fm.horizontalAdvance(b.text) + 2 * kBadgePadX;
    if (x > 0 && x + w > width) {
      x = 0;
      y += kBadgeH + kBadgeGap;
    }
    out.push_back(QRectF(x, y, w, kBadgeH));
    x += w + kBadgeGap;
  }
  return out;
}

int BadgeFlow::heightForWidth(int width) const {
  const QList<QRectF> r = layoutFor(std::max(width, 1));
  return r.isEmpty() ? 0 : static_cast<int>(std::ceil(r.last().bottom()));
}

QSize BadgeFlow::sizeHint() const { return {400, heightForWidth(400)}; }

void BadgeFlow::paintEvent(QPaintEvent*) {
  const auto& c = theme::colors();
  QPainter p(this);
  p.setRenderHint(QPainter::Antialiasing);
  QFont f = font();
  f.setWeight(QFont::DemiBold);
  p.setFont(f);
  const QList<QRectF> rects = layoutFor(width());
  for (int i = 0; i < badges_.size(); i++) {
    const QRectF r = rects[i].adjusted(0.5, 0.5, -0.5, -0.5);
    if (badges_[i].on) {
      p.setPen(QPen(theme::highContrast() ? c.accent : faded(c.accent, 0.35), 1));
      p.setBrush(along(r.topLeft(), r.topRight(), theme::duotone(c.accent, 1, 0.20, 0.10)));
    } else {
      p.setPen(QPen(c.border, 1));
      p.setBrush(Qt::NoBrush);
    }
    p.drawRoundedRect(r, 8, 8);
    p.setPen(badges_[i].on ? c.text : c.faint);
    p.drawText(r, Qt::AlignCenter, badges_[i].text);
  }
}

bool BadgeFlow::event(QEvent* e) {
  if (e->type() == QEvent::ToolTip) {
    auto* he = static_cast<QHelpEvent*>(e);
    const QList<QRectF> rects = layoutFor(width());
    for (int i = 0; i < rects.size(); i++) {
      if (rects[i].contains(he->pos()) && !badges_[i].tooltip.isEmpty()) {
        QToolTip::showText(he->globalPos(), badges_[i].tooltip, this);
        return true;
      }
    }
    QToolTip::hideText();
    e->ignore();
    return true;
  }
  return QWidget::event(e);
}

// ---- ResponsiveGrid ----------------------------------------------------

ResponsiveGrid::ResponsiveGrid(int minColumnWidth, int maxColumns, QWidget* parent)
    : QWidget(parent), minColumnWidth_(minColumnWidth), maxColumns_(qMax(1, maxColumns)) {
  grid_ = new QGridLayout(this);
  grid_->setContentsMargins(0, 0, 0, 0);
  grid_->setSpacing(14);
  // The grid's own minimum would pin the widget to its current column
  // count; the column count follows the width instead.
  grid_->setSizeConstraint(QLayout::SetNoConstraint);
  setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Preferred);
  QSizePolicy sp = sizePolicy();
  sp.setHeightForWidth(true);
  setSizePolicy(sp);
}

void ResponsiveGrid::addWidget(QWidget* w) {
  items_.push_back(w);
  w->setMinimumWidth(0);
  // Forced: a new item must be placed even when the column count stays the same.
  relayout(columnsFor(width() > 0 ? width() : 1200), true);
  if (isVisible()) setMinimumHeight(heightForWidth(width()));
}

QList<QWidget*> ResponsiveGrid::visibleItems() const {
  QList<QWidget*> out;
  for (QWidget* w : items_)
    if (!hidden_.contains(w)) out.push_back(w);
  return out;
}

void ResponsiveGrid::setItemVisible(QWidget* w, bool visible) {
  if (hidden_.contains(w) == !visible) return;
  if (visible)
    hidden_.removeAll(w);
  else
    hidden_.push_back(w);
  w->setVisible(visible);
  relayout(columnsFor(width() > 0 ? width() : 1200), true);
  setMinimumHeight(heightForWidth(width() > 0 ? width() : 1200));
}

int ResponsiveGrid::columnsFor(int width) const {
  const int n = qMax(1, static_cast<int>(visibleItems().size()));
  const int sp = grid_->horizontalSpacing();
  int cols = qBound(1, (width + sp) / (minColumnWidth_ + sp), qMin(maxColumns_, n));
  const int rows = (n + cols - 1) / cols;
  return (n + rows - 1) / rows;  // balanced: 5 in 2 rows -> 3 columns, not 4
}

void ResponsiveGrid::relayout(int columns, bool force) {
  if (columns == columns_ && !force) return;
  columns_ = columns;
  for (QWidget* w : items_) grid_->removeWidget(w);
  for (int c = 0; c < grid_->columnCount(); c++) grid_->setColumnStretch(c, 0);
  const QList<QWidget*> shown = visibleItems();
  for (int i = 0; i < shown.size(); i++) grid_->addWidget(shown[i], i / columns, i % columns);
  for (int c = 0; c < columns; c++) grid_->setColumnStretch(c, 1);
  updateGeometry();
}

int ResponsiveGrid::heightForWidth(int width) const {
  const int cols = columnsFor(width);
  const int sp = grid_->horizontalSpacing();
  const int colWidth = (width - sp * (cols - 1)) / cols;
  int total = 0, rowHeight = 0;
  const QList<QWidget*> items = visibleItems();
  for (int i = 0; i < items.size(); i++) {
    const QWidget* w = items[i];
    const int h = w->hasHeightForWidth() ? w->heightForWidth(colWidth) : w->sizeHint().height();
    rowHeight = qMax(rowHeight, qMax(h, w->minimumSizeHint().height()));
    if (i % cols == cols - 1 || i == items.size() - 1) {
      total += rowHeight + (total > 0 ? grid_->verticalSpacing() : 0);
      rowHeight = 0;
    }
  }
  return total;
}

QSize ResponsiveGrid::sizeHint() const { return {800, heightForWidth(800)}; }

QSize ResponsiveGrid::minimumSizeHint() const { return {minColumnWidth_, heightForWidth(minColumnWidth_)}; }

void ResponsiveGrid::resizeEvent(QResizeEvent* e) {
  QWidget::resizeEvent(e);
  const int cols = columnsFor(width());
  if (cols != columns_) {
    relayout(cols);
    setMinimumHeight(heightForWidth(width()));
  }
}

// ---- FlowLayout --------------------------------------------------------

FlowLayout::FlowLayout(int horizontalSpacing, int verticalSpacing, QWidget* parent)
    : QLayout(parent), horizontal_(horizontalSpacing), vertical_(verticalSpacing) {
  setContentsMargins(0, 0, 0, 0);
}

FlowLayout::~FlowLayout() { qDeleteAll(items_); }

QLayoutItem* FlowLayout::takeAt(int index) {
  if (index < 0 || index >= items_.size()) return nullptr;
  if (index < spring_) spring_--;
  return items_.takeAt(index);
}

void FlowLayout::setGeometry(const QRect& rect) {
  QLayout::setGeometry(rect);
  place(rect, true);
}

QSize FlowLayout::sizeHint() const {
  int width = 0, height = 0;
  for (const QLayoutItem* item : items_) {
    if (item->isEmpty()) continue;
    width += item->sizeHint().width() + (width > 0 ? horizontal_ : 0);
    height = qMax(height, item->sizeHint().height());
  }
  return {width, height};
}

QSize FlowLayout::minimumSize() const {
  QSize least;
  for (const QLayoutItem* item : items_)
    if (!item->isEmpty()) least = least.expandedTo(item->minimumSize());
  return least;
}

int FlowLayout::place(const QRect& rect, bool move) const {
  struct Placed {
    QLayoutItem* item;
    int index, x;
    QSize size;
  };
  QList<Placed> line;
  int x = 0, y = 0, height = 0;
  const auto direction = parentWidget() ? parentWidget()->layoutDirection() : Qt::LeftToRight;
  const auto endLine = [&] {
    if (move) {
      const bool shared = !line.isEmpty() && line.first().index < spring_;
      const int free = rect.width() - (x - horizontal_);
      for (const Placed& p : line) {
        const int left = rect.x() + p.x + (shared && p.index >= spring_ ? qMax(0, free) : 0);
        const QRect at(QPoint(left, rect.y() + y + (height - p.size.height()) / 2), p.size);
        p.item->setGeometry(QStyle::visualRect(direction, rect, at));
      }
    }
    line.clear();
    y += height;
    x = height = 0;
  };
  for (int i = 0; i < items_.size(); i++) {
    QLayoutItem* item = items_[i];
    if (item->isEmpty()) continue;
    QSize size = item->sizeHint();
    size.setWidth(qMin(size.width(), qMax(rect.width(), item->minimumSize().width())));
    if (!line.isEmpty() && x + size.width() > rect.width()) {
      endLine();
      y += vertical_;
    }
    line.push_back({item, i, x, size});
    x += size.width() + horizontal_;
    height = qMax(height, size.height());
  }
  endLine();
  return y;
}

// ---- SideBySide --------------------------------------------------------

namespace {

// Taken away on purpose, not just not shown yet.
bool takenAway(const QWidget* w) { return w->isHidden() && w->testAttribute(Qt::WA_WState_ExplicitShowHide); }

int likedWidth(const QWidget* w) {
  return w->sizeHint().expandedTo(w->minimumSize()).boundedTo(w->maximumSize()).width();
}

}  // namespace

SideBySide::SideBySide(int from, QWidget* parent) : QWidget(parent), from_(from) {
  box_ = new QBoxLayout(QBoxLayout::LeftToRight, this);
  box_->setContentsMargins(0, 0, 0, 0);
  box_->setSpacing(16);
  // Its own minimum, that of the line, would keep it from ever getting narrower.
  box_->setSizeConstraint(QLayout::SetNoConstraint);
  QSizePolicy sp(QSizePolicy::Preferred, QSizePolicy::Preferred);
  sp.setHeightForWidth(true);
  setSizePolicy(sp);
}

void SideBySide::addWidget(QWidget* w, int stretch) {
  parts_.push_back({w, stretch});
  box_->addWidget(w, stretch);
}

int SideBySide::heightForWidth(int width) const {
  int shares = 0, height = 0, sharing = 0;
  for (const auto& [w, stretch] : parts_) {
    if (takenAway(w)) continue;
    shares += stretch;
    sharing += stretch > 0 ? 1 : 0;
  }
  const bool line = inLine(width);
  const int room = width - besides() - box_->spacing() * qMax(0, sharing - 1);
  for (const auto& [w, stretch] : parts_) {
    if (takenAway(w)) continue;
    const int its = !line ? width : stretch == 0 ? likedWidth(w) : room * stretch / shares;
    const int h =
        qMax(w->hasHeightForWidth() ? w->heightForWidth(its) : w->sizeHint().height(), w->minimumSizeHint().height());
    height = line ? qMax(height, h) : height + h + (height > 0 ? box_->spacing() : 0);
  }
  return height;
}

QSize SideBySide::sizeHint() const {
  const int width = from_ + besides();
  return {width, heightForWidth(width)};
}

QSize SideBySide::minimumSizeHint() const {
  int least = 0;
  for (const auto& [w, stretch] : parts_) least = qMax(least, w->minimumSizeHint().width());
  return {least, heightForWidth(qMax(width(), least))};
}

void SideBySide::resizeEvent(QResizeEvent* e) {
  QWidget::resizeEvent(e);
  arrange();
}

bool SideBySide::event(QEvent* e) {
  // One of the parts has become wider, or there is one more.
  if (e->type() == QEvent::LayoutRequest) arrange();
  return QWidget::event(e);
}

int SideBySide::besides() const {
  int width = 0;
  for (const auto& [w, stretch] : parts_)
    if (stretch == 0 && !takenAway(w)) width += likedWidth(w) + box_->spacing();
  return width;
}

void SideBySide::arrange() {
  const auto direction = inLine(width()) ? QBoxLayout::LeftToRight : QBoxLayout::TopToBottom;
  if (box_->direction() == direction) return;
  box_->setDirection(direction);
  updateGeometry();
}

// ---- ElidedLabel -------------------------------------------------------

ElidedLabel::ElidedLabel(const QString& text, Qt::TextElideMode mode, QWidget* parent)
    : QLabel(text, parent), mode_(mode) {
  setTextFormat(Qt::PlainText);
}

QSize ElidedLabel::minimumSizeHint() const {
  const QSize all = QLabel::minimumSizeHint();
  return {qMin(all.width(), fontMetrics().averageCharWidth() * 8), all.height()};
}

bool ElidedLabel::fits() const { return fontMetrics().horizontalAdvance(text()) <= contentsRect().width(); }

bool ElidedLabel::event(QEvent* e) {
  if (e->type() == QEvent::ToolTip && toolTip().isEmpty() && !fits()) {
    QToolTip::showText(static_cast<QHelpEvent*>(e)->globalPos(), Qt::convertFromPlainText(text()), this);
    return true;
  }
  return QLabel::event(e);
}

void ElidedLabel::paintEvent(QPaintEvent* e) {
  if (fits()) {
    QLabel::paintEvent(e);
    return;
  }
  QPainter p(this);
  p.setPen(palette().color(isEnabled() ? QPalette::Active : QPalette::Disabled, QPalette::WindowText));
  p.drawText(contentsRect(), static_cast<int>(alignment()) | Qt::TextSingleLine,
             fontMetrics().elidedText(text(), mode_, contentsRect().width()));
}

// ---- WrapLabel ---------------------------------------------------------

WrapLabel::WrapLabel(const QString& text, QWidget* parent) : QLabel(text, parent) { setWordWrap(true); }

QSize WrapLabel::sizeHint() const {
  ensurePolished();
  const int line = fontMetrics().horizontalAdvance(text()) + 2 * margin() + 2;
  return {line, qMax(heightForWidth(line), fontMetrics().height())};
}

void prefersWidth(QBoxLayout* box, int width) {
  box->addItem(new QSpacerItem(width, 0, QSizePolicy::Preferred, QSizePolicy::Fixed));
}

// ---- WrapCheckBox ------------------------------------------------------

WrapCheckBox::WrapCheckBox(const QString& text, QWidget* parent) : QCheckBox(text, parent) {
  QSizePolicy sp(QSizePolicy::Preferred, QSizePolicy::Preferred, QSizePolicy::CheckBox);
  sp.setHeightForWidth(true);
  setSizePolicy(sp);
}

QSize WrapCheckBox::indicator() const {
  QStyleOptionButton o;
  initStyleOption(&o);
  return {style()->pixelMetric(QStyle::PM_IndicatorWidth, &o, this),
          style()->pixelMetric(QStyle::PM_IndicatorHeight, &o, this)};
}

int WrapCheckBox::textLeft() const {
  QStyleOptionButton o;
  initStyleOption(&o);
  return indicator().width() + style()->pixelMetric(QStyle::PM_CheckBoxLabelSpacing, &o, this);
}

int WrapCheckBox::heightForWidth(int width) const {
  ensurePolished();
  const QRect room(0, 0, qMax(1, width - textLeft()), 10000);
  return qMax(fontMetrics().boundingRect(room, Qt::TextWordWrap, text()).height(), indicator().height()) + 4;
}

QSize WrapCheckBox::sizeHint() const {
  ensurePolished();
  return {textLeft() + fontMetrics().horizontalAdvance(text()) + 4,
          qMax(fontMetrics().height(), indicator().height()) + 4};
}

QSize WrapCheckBox::minimumSizeHint() const {
  ensurePolished();
  int longest = 0;
  for (const QString& word : text().split(QLatin1Char(' ')))
    longest = qMax(longest, fontMetrics().horizontalAdvance(word));
  return {textLeft() + longest + 4, sizeHint().height()};
}

void WrapCheckBox::paintEvent(QPaintEvent*) {
  QPainter p(this);
  QStyleOptionButton o;
  initStyleOption(&o);
  const QSize box = indicator();
  // Both as high as the first line, or the box where it is the higher.
  const int first = qMax(fontMetrics().height(), box.height());
  o.rect = QStyle::visualRect(layoutDirection(), rect(), QRect(QPoint(0, 2 + (first - box.height()) / 2), box));
  style()->drawPrimitive(QStyle::PE_IndicatorCheckBox, &o, &p, this);
  const QRect words(textLeft(), 2 + (first - fontMetrics().height()) / 2, width() - textLeft(), height());
  p.setPen(palette().color(isEnabled() ? QPalette::Active : QPalette::Disabled, QPalette::WindowText));
  p.drawText(
      QStyle::visualRect(layoutDirection(), rect(), words),
      static_cast<int>(QStyle::visualAlignment(layoutDirection(), Qt::AlignLeft | Qt::AlignTop)) | Qt::TextWordWrap,
      text());
}

// ---- TabbedPage --------------------------------------------------------

namespace {

constexpr qreal kRise = 10;  // how far below its place a page starts

// Lies over a page that comes in, with a picture of it: the page is drawn
// once, however many steps there are.
class Reveal : public QWidget {
 public:
  explicit Reveal(QWidget* page)
      : QWidget(page->parentWidget()), page_(page), run_(this, 220, motion::kClick, [this] { step(); }) {
    setAttribute(Qt::WA_TransparentForMouseEvents);
    setAttribute(Qt::WA_OpaquePaintEvent);
    setFocusPolicy(Qt::NoFocus);
    setObjectName(QStringLiteral("Reveal"));
    for (QWidget* w = parentWidget(); w && !ground_; w = w->parentWidget()) ground_ = qobject_cast<Backdrop*>(w);
    setGeometry(page->geometry());
    show();
    raise();
    run_.start();
    if (!run_.on()) deleteLater();
  }

 protected:
  void paintEvent(QPaintEvent*) override {
    QPainter p(this);
    if (ground_)
      theme::paintBackdrop(p, rect(), mapTo(ground_, QPoint(0, 0)));
    else
      p.fillRect(rect(), theme::colors().window);
    if (picture_.isNull()) return;
    const double at = run_.at();
    p.setOpacity(at);
    p.drawPixmap(QPointF(0, (1 - at) * kRise), picture_);
  }

 private:
  void step() {
    if (!run_.on() || !page_ || !page_->isVisible()) {
      hide();
      deleteLater();
      return;
    }
    // Not at the very first: the page has yet to be laid out.
    if (started_ && picture_.isNull()) {
      const qreal dpr = devicePixelRatioF();
      picture_ = QPixmap((QSizeF(page_->size()) * dpr).toSize());
      picture_.setDevicePixelRatio(dpr);
      picture_.fill(Qt::transparent);
      page_->render(&picture_, QPoint(), QRegion(), QWidget::DrawChildren);
    }
    started_ = true;
    update();
  }

  QPointer<QWidget> page_;
  Backdrop* ground_ = nullptr;
  QPixmap picture_;
  bool started_ = false;
  motion::Run run_;
};

}  // namespace

void fadeIn(QWidget* w) {
  QWidget* parent = w->parentWidget();
  if (!parent) return;
  for (QWidget* before : parent->findChildren<QWidget*>(QStringLiteral("Reveal"), Qt::FindDirectChildrenOnly)) {
    before->hide();
    before->deleteLater();
  }
  if (motion::allowed(w) && !w->size().isEmpty()) new Reveal(w);
}

// ---- Backdrop ----------------------------------------------------------

Backdrop::Backdrop(QWidget* parent) : QWidget(parent) { setAttribute(Qt::WA_OpaquePaintEvent); }

void Backdrop::paintEvent(QPaintEvent* e) {
  QPainter p(this);
  for (const QRect& part : e->region()) theme::paintBackdrop(p, part);
}

// ---- SlidingPill -------------------------------------------------------

SlidingPill::SlidingPill(QWidget* bar, qreal radius)
    : QWidget(bar), radius_(radius), run_(this, 280, motion::kClick, [this] { moved(); }) {
  setAttribute(Qt::WA_TransparentForMouseEvents);
  setFocusPolicy(Qt::NoFocus);
  bar->installEventFilter(this);
  setGeometry(bar->rect());
  lower();
}

void SlidingPill::follow(QAbstractButton* button) {
  button->setProperty("slides", true);  // its own highlight goes, see the style sheet
  button->installEventFilter(this);
  connect(button, &QAbstractButton::toggled, this, [this, button](bool on) {
    if (on) slideTo(button);
    update();
  });
  if (button->isChecked()) on_ = button;
}

QRectF SlidingPill::place(const QAbstractButton* button) const {
  return QRectF(QPointF(button->mapTo(parentWidget(), QPoint(0, 0))), QSizeF(button->size()));
}

QRectF SlidingPill::now() const {
  const QRectF to = place(on_);
  const double at = run_.at();
  if (at >= 1) return to;
  const auto between = [at](double a, double b) { return a + (b - a) * at; };
  return {between(from_.x(), to.x()), between(from_.y(), to.y()), between(from_.width(), to.width()),
          between(from_.height(), to.height())};
}

void SlidingPill::moved() {
  if (!on_ || on_->isHidden()) {
    update();
    return;
  }
  update(from_.united(place(on_)).toAlignedRect().adjusted(-1, -1, 1, 1));
}

void SlidingPill::slideTo(QAbstractButton* button) {
  if (on_ == button) return;
  const bool known = on_ && !on_->isHidden();
  if (known) from_ = now();
  on_ = button;
  if (known)
    run_.start();
  else
    run_.finish();
}

void SlidingPill::paintEvent(QPaintEvent*) {
  if (!on_ || !on_->isChecked() || on_->isHidden()) return;
  const bool dark = theme::scheme() == lhw::ColorScheme::Dark, sharp = theme::highContrast();
  const QColor accent = theme::colors().accent;
  const QRectF r = now().adjusted(0.5, 0.5, -0.5, -0.5);
  const qreal radius = radius_ > 0 ? radius_ : r.height() / 2;
  QPainter p(this);
  p.setRenderHint(QPainter::Antialiasing);
  p.setPen(QPen(faded(accent, sharp ? 1 : dark ? 0.30 : 0.28), 1));
  p.setBrush(along(r.topLeft(), r.topRight(),
                   sharp ? theme::duotone(accent, 1, 0.24, 0.24)
                         : theme::duotone(accent, 1, dark ? 0.26 : 0.18, dark ? 0.14 : 0.10)));
  p.drawRoundedRect(r, radius, radius);
}

bool SlidingPill::eventFilter(QObject* watched, QEvent* e) {
  switch (e->type()) {
    case QEvent::Resize:
      if (watched == parentWidget()) setGeometry(parentWidget()->rect());
      [[fallthrough]];
    case QEvent::Move:
    case QEvent::Show:
    case QEvent::Hide:
      update();
      break;
    default:
      break;
  }
  return QWidget::eventFilter(watched, e);
}

namespace {

class WholeKeeper : public QObject {
 public:
  explicit WholeKeeper(QDialog* dialog) : QObject(dialog), dialog_(dialog) { dialog->installEventFilter(this); }

 protected:
  bool eventFilter(QObject* watched, QEvent* e) override {
    if (e->type() == QEvent::Show || (e->type() == QEvent::LayoutRequest && dialog_->isVisible())) fit();
    return QObject::eventFilter(watched, e);
  }

 private:
  void fit() {
    const QLayout* layout = dialog_->layout();
    if (!layout || !layout->hasHeightForWidth()) return;
    constexpr int kTitle = 48;  // the desktop's, above it
    const QScreen* screen = dialog_->screen();
    const int most = screen ? screen->availableGeometry().height() - kTitle : QWIDGETSIZE_MAX;
    const int needed = std::min(layout->totalHeightForWidth(dialog_->width()), most);
    if (dialog_->height() < needed) dialog_->resize(dialog_->width(), needed);
  }

  QDialog* dialog_;
};

}  // namespace

void keepWhole(QDialog* dialog) { new WholeKeeper(dialog); }

void nameFields(QWidget* w) {
  const auto fieldIn = [](const QLayoutItem* item) -> QWidget* {
    QWidget* f = item ? item->widget() : nullptr;
    return qobject_cast<QComboBox*>(f) || qobject_cast<QAbstractSpinBox*>(f) || qobject_cast<QLineEdit*>(f) ? f
                                                                                                            : nullptr;
  };
  for (const QLayout* layout : w->findChildren<QLayout*>()) {
    const auto* grid = qobject_cast<const QGridLayout*>(layout);
    for (int i = 0; i < layout->count(); i++) {
      auto* label = qobject_cast<QLabel*>(layout->itemAt(i)->widget());
      if (!label || label->buddy() || label->text().isEmpty()) continue;
      const QLayoutItem* next = layout->itemAt(i + 1);
      if (grid) {
        int row = 0, column = 0, rows = 0, columns = 0;
        grid->getItemPosition(i, &row, &column, &rows, &columns);
        next = grid->itemAtPosition(row, column + columns);
      }
      if (QWidget* field = fieldIn(next)) label->setBuddy(field);
    }
  }
}

namespace {

class FocusOutline : public QWidget {
 public:
  FocusOutline(QWidget* parent, qreal radius, const QColor& color) : QWidget(parent), radius_(radius), color_(color) {
    setObjectName(QStringLiteral("FocusOutline"));
    setAttribute(Qt::WA_TransparentForMouseEvents);
    setFocusPolicy(Qt::NoFocus);
  }

 protected:
  void paintEvent(QPaintEvent*) override {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(QPen(color_, 2));
    p.drawRoundedRect(QRectF(rect()).adjusted(1, 1, -1, -1), radius_, radius_);
  }

 private:
  qreal radius_;
  QColor color_;
};

}  // namespace

KeyboardFocus::KeyboardFocus(QObject* parent) : QObject(parent) { qApp->installEventFilter(this); }

void KeyboardFocus::show(QWidget* w) {
  if (outline_) {
    // Not at once: Qt may be going through the widgets next to it (a window that closes).
    outline_->hide();
    outline_->deleteLater();
    outline_.clear();
  }
  on_ = w;
  if (!w || !w->parentWidget()) return;
  // The tabs and the access button are pills.
  const bool pill = w->objectName() == QLatin1String("PageTab") || w->objectName() == QLatin1String("AccessPill");
  const bool filled = w->objectName() == QLatin1String("Primary");  // with the accent itself
  const auto& c = theme::colors();
  outline_ = new FocusOutline(w->parentWidget(), pill ? w->height() / 2.0 : 7, filled ? c.text : c.accent);
  outline_->setGeometry(w->geometry());
  outline_->show();
  outline_->raise();
}

bool KeyboardFocus::eventFilter(QObject* watched, QEvent* e) {
  if (watched == on_ && outline_) {
    if (e->type() == QEvent::Move || e->type() == QEvent::Resize) outline_->setGeometry(on_->geometry());
    if (e->type() == QEvent::Hide || e->type() == QEvent::ParentAboutToChange) show(nullptr);
  }
  if (e->type() == QEvent::MouseButtonPress) {
    last_ = Last::Mouse;
    if (on_) show(nullptr);
  } else if (e->type() == QEvent::KeyPress) {
    // Only what moves it: Esc and Enter are for whoever uses a mouse, too.
    const auto* key = static_cast<QKeyEvent*>(e);
    if ((key->key() == Qt::Key_Tab || key->key() == Qt::Key_Backtab) &&
        !(key->modifiers() & (Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier)))
      last_ = Last::Keys;
  } else if (e->type() == QEvent::FocusIn) {
    const auto reason = static_cast<QFocusEvent*>(e)->reason();
    auto* w = qobject_cast<QWidget*>(watched);
    // A window that comes forward gives it back to what had it. A dialog that
    // opens is itself told of it, before what is inside: there is nothing to
    // outline yet.
    const bool back = reason == Qt::ActiveWindowFocusReason;
    if (w && !w->isWindow() && reason != Qt::PopupFocusReason && (!back || last_ == Last::Keys)) {
      const bool keyboard =
          back || ((reason == Qt::TabFocusReason || reason == Qt::BacktabFocusReason) && last_ != Last::Mouse);
      // These show it themselves; a whole page would be too much.
      const bool own = qobject_cast<QLineEdit*>(w) || qobject_cast<QCheckBox*>(w) || qobject_cast<TabbedPage*>(w) ||
                       w->objectName() == QLatin1String("NavTree");
      show(keyboard && !own ? w : nullptr);
    }
  }
  return QObject::eventFilter(watched, e);
}

namespace {

// With line breaks in place of some spaces, for no more than that many
// characters in a line.
QString inLines(QString text, qsizetype most) {
  qsizetype start = 0, space = -1;
  for (qsizetype i = 0; i < text.size(); i++) {
    if (text[i] == QLatin1Char('\n')) {
      start = i + 1;
      space = -1;
    } else if (text[i] == QLatin1Char(' ')) {
      space = i;
    }
    if (i - start < most || space < 0) continue;
    text[space] = QLatin1Char('\n');
    start = space + 1;
    space = -1;
  }
  return text;
}

}  // namespace

WrappedTips::WrappedTips(QObject* parent) : QObject(parent) { qApp->installEventFilter(this); }

bool WrappedTips::eventFilter(QObject* watched, QEvent* e) {
  if (e->type() != QEvent::ToolTip) return QObject::eventFilter(watched, e);
  auto* w = qobject_cast<QWidget*>(watched);
  if (!w) return false;
  const auto* help = static_cast<QHelpEvent*>(e);
  QString text = w->toolTip();
  QRect about;
  // Of a list, that of the row.
  if (const auto* view = qobject_cast<QAbstractItemView*>(w->parentWidget()); view && view->viewport() == w) {
    const QModelIndex row = view->indexAt(help->pos());
    text = row.data(Qt::ToolTipRole).toString();
    about = view->visualRect(row);
  }
  if (Qt::mightBeRichText(text)) return false;  // Qt wraps those
  const QString lines = inLines(text, 80);
  if (lines == text) return false;
  QToolTip::showText(help->globalPos(), lines, w, about);
  return true;
}

TabbedPage::TabbedPage(QWidget* parent) : QWidget(parent) {
  auto* v = new QVBoxLayout(this);
  v->setContentsMargins(0, 0, 0, 0);
  v->setSpacing(0);
  bar_ = new QWidget;
  barLayout_ = new QHBoxLayout(bar_);
  barLayout_->setContentsMargins(28, 0, 28, 14);
  barLayout_->setSpacing(6);
  barLayout_->addStretch(1);
  pill_ = new SlidingPill(bar_);
  v->addWidget(bar_);
  stack_ = new QStackedWidget;
  v->addWidget(stack_, 1);
  setFocusPolicy(Qt::StrongFocus);
}

int TabbedPage::addTab(const QString& id, const QString& title, QWidget* content, bool fill) {
  auto* area = new QScrollArea;
  area->setWidgetResizable(true);
  area->setFrameShape(QFrame::NoFrame);
  auto* holder = new QWidget;
  auto* l = new QVBoxLayout(holder);
  l->setContentsMargins(28, 4, 28, 24);
  if (fill) {
    l->addWidget(content, 1);
  } else {
    l->addWidget(content);
    l->addStretch(1);
  }
  area->setWidget(holder);
  const int index = stack_->addWidget(area);

  auto* b = new QToolButton;
  b->setObjectName(QStringLiteral("PageTab"));
  b->setText(title);
  b->setCheckable(true);
  b->setAutoExclusive(true);
  b->setCursor(Qt::PointingHandCursor);
  b->setChecked(index == 0);
  connect(b, &QToolButton::clicked, this, [this, index] { setCurrent(index); });
  barLayout_->insertWidget(index, b);
  pill_->follow(b);
  buttons_.push_back(b);
  ids_.push_back(id);
  updateBar();
  return index;
}

void TabbedPage::replaceTab(int index, QWidget* content) {
  auto* area = qobject_cast<QScrollArea*>(stack_->widget(index));
  if (!area) return;
  auto* layout = static_cast<QVBoxLayout*>(area->widget()->layout());
  const int stretch = layout->stretch(0), scroll = area->verticalScrollBar()->value();
  QLayoutItem* item = layout->takeAt(0);
  delete item->widget();
  delete item;
  layout->insertWidget(0, content, stretch);
  content->show();
  // The new one has its height once it is laid out.
  QTimer::singleShot(0, area, [area, scroll] { area->verticalScrollBar()->setValue(scroll); });
}

void TabbedPage::setTabVisible(int index, bool visible) {
  if (index < 0 || index >= buttons_.size()) return;
  buttons_[index]->setVisible(visible);
  if (!visible && current() == index) {
    for (int i = 0; i < buttons_.size(); i++) {
      if (!buttons_[i]->isHidden()) {
        setCurrent(i, false);
        break;
      }
    }
  }
  updateBar();
}

void TabbedPage::updateBar() {
  int shown = 0;
  for (auto* b : buttons_) shown += b->isHidden() ? 0 : 1;
  bar_->setVisible(shown > 1);
}

bool TabbedPage::showTab(const QString& id) {
  const int i = ids_.indexOf(id);
  if (i < 0 || buttons_[i]->isHidden()) return false;
  setCurrent(i, false);
  return true;
}

int TabbedPage::current() const { return stack_->currentIndex(); }

void TabbedPage::setCurrent(int index, bool animate) {
  if (index < 0 || index >= buttons_.size()) return;
  buttons_[index]->setChecked(true);
  if (index == stack_->currentIndex()) return;
  stack_->setCurrentIndex(index);
  if (animate) fadeIn(stack_->currentWidget());
}

void TabbedPage::keyPressEvent(QKeyEvent* e) {
  // Ctrl+PgUp / Ctrl+PgDown, like browser tabs.
  if (e->modifiers() & Qt::ControlModifier && (e->key() == Qt::Key_PageDown || e->key() == Qt::Key_PageUp)) {
    const int step = e->key() == Qt::Key_PageDown ? 1 : -1;
    for (int i = current() + step; i >= 0 && i < buttons_.size(); i += step) {
      if (!buttons_[i]->isHidden()) {
        setCurrent(i);
        return;
      }
    }
    return;
  }
  QWidget::keyPressEvent(e);
}

void sayWhyEmpty(QTreeWidget* list, const QString& text) {
  if (list->topLevelItemCount() > 0) return;
  auto* item = new QTreeWidgetItem(list, {text});
  item->setFlags(Qt::NoItemFlags);
  item->setForeground(0, theme::colors().faint);
  item->setFirstColumnSpanned(true);
}

// ---- KeepScroll ------------------------------------------------------------------

KeepScroll::KeepScroll(QTreeWidget* list) : list_(list), at_(list->verticalScrollBar()->value()) {}

KeepScroll::~KeepScroll() {
  list_->doItemsLayout();  // how far it can be scrolled is known only then
  list_->verticalScrollBar()->setValue(at_);
}
