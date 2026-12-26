#include "Widgets.h"

#include <QAbstractSpinBox>
#include <QApplication>
#include <QComboBox>
#include <QFocusEvent>
#include <QGraphicsOpacityEffect>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QHelpEvent>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>
#include <QPropertyAnimation>
#include <QScrollArea>
#include <QScrollBar>
#include <QStackedWidget>
#include <QStyle>
#include <QStyleOptionButton>
#include <QTimer>
#include <QToolButton>
#include <QToolTip>
#include <QTreeWidget>
#include <QVBoxLayout>
#include <algorithm>
#include <cmath>

#include "Icons.h"
#include "Theme.h"

void paintSeries(QPainter& p, const QRectF& rect, const lhw::Series& series, const QColor& color, double lo, double hi,
                 bool fill, qreal width) {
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
      p.setBrush(color);
      p.drawEllipse(run.first(), width, width);
      continue;
    }
    QPainterPath line(run.first());
    for (int i = 1; i < run.size(); i++) {
      // Gentle smoothing: cubic through midpoints keeps peaks honest.
      const QPointF a = run[i - 1], b = run[i];
      const qreal mx = (a.x() + b.x()) / 2;
      line.cubicTo(QPointF(mx, a.y()), QPointF(mx, b.y()), b);
    }
    if (fill) {
      QPainterPath area = line;
      area.lineTo(run.last().x(), rect.bottom());
      area.lineTo(run.first().x(), rect.bottom());
      area.closeSubpath();
      QLinearGradient g(rect.topLeft(), rect.bottomLeft());
      QColor top = color;
      top.setAlphaF(0.30f);
      QColor bottom = color;
      bottom.setAlphaF(0.0f);
      g.setColorAt(0, top);
      g.setColorAt(1, bottom);
      p.fillPath(area, g);
    }
    p.setPen(QPen(color, width, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.setBrush(Qt::NoBrush);
    p.drawPath(line);
  }
  p.restore();
}

// ---- LiveChart --------------------------------------------------------------

LiveChart::LiveChart(QWidget* parent) : QWidget(parent) { setMinimumHeight(60); }

void LiveChart::addSeries(const lhw::Series* series, const QColor& color) { lines_.push_back({series, color}); }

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

void LiveChart::paintEvent(QPaintEvent*) {
  const auto& c = theme::colors();
  QPainter p(this);
  p.setRenderHint(QPainter::Antialiasing);
  double lo = lo_, hi = hi_;
  if (!fixed_) {
    bool any = false;
    for (const Line& l : lines_) {
      double a = 0, b = 0;
      if (!l.series->historyRange(a, b)) continue;
      lo = any ? std::min(lo, a) : a;
      hi = any ? std::max(hi, b) : b;
      any = true;
    }
    if (!any) {
      lo = 0;
      hi = minSpan_;
    }
    if (zeroBased_) {
      lo = 0;
      hi = std::max(minSpan_, hi * 1.1);
    }
  }
  if (!fixed_ && !zeroBased_) {
    const double pad = std::max(minSpan_, hi - lo) * 0.15;
    lo -= pad;
    hi += pad;
    if (lo < 0 && lo_ >= 0 && hi > 0) lo = std::max(lo, 0.0);
  }

  // The labels are centred on the first and last line: room for their halves.
  QRectF r = showScale_ ? rect().adjusted(1, 8, -1, -8) : rect().adjusted(1, 4, -1, -2);
  const int scaleW = showScale_ ? fontMetrics().horizontalAdvance(QStringLiteral("0000%1").arg(unit_)) + 6 : 0;
  r.setRight(r.right() - scaleW);

  // Grid: 4 horizontal lines, dashed.
  QPen gridPen(c.grid, 1, Qt::DashLine);
  gridPen.setDashPattern({2, 4});
  p.setPen(gridPen);
  for (int i = 0; i <= 4; i++) {
    const qreal y = r.top() + r.height() * i / 4.0;
    p.drawLine(QPointF(r.left(), y), QPointF(r.right(), y));
  }
  if (showScale_) {
    QFont f = font();
    f.setPointSizeF(f.pointSizeF() * 0.8);
    p.setFont(f);
    p.setPen(c.faint);
    const int decimals = (hi - lo) < 5 ? 1 : 0;
    for (int i : {0, 2, 4}) {
      const double v = hi - (hi - lo) * i / 4.0;
      const qreal y = r.top() + r.height() * i / 4.0;
      p.drawText(QRectF(r.right() + 4, y - 8, scaleW, 16), Qt::AlignLeft | Qt::AlignVCenter,
                 QString::number(v, 'f', decimals));
    }
  }
  for (const Line& l : lines_) paintSeries(p, r, *l.series, theme::live(l.color), lo, hi, lines_.size() <= 2);
}

// ---- Meter --------------------------------------------------------------------

Meter::Meter(QWidget* parent) : QWidget(parent) {
  setFixedHeight(8);
  color_ = theme::colors().accent;
}

void Meter::setValue(double fraction, const QColor& color) {
  value_ = std::isfinite(fraction) ? std::clamp(fraction, 0.0, 1.0) : 0.0;
  color_ = color;
  update();
}

void Meter::paintEvent(QPaintEvent*) {
  QPainter p(this);
  p.setRenderHint(QPainter::Antialiasing);
  const QRectF r = rect();
  const qreal rad = r.height() / 2;
  p.setPen(Qt::NoPen);
  p.setBrush(theme::colors().grid);
  p.drawRoundedRect(r, rad, rad);
  if (value_ <= 0) return;
  QRectF f = r;
  f.setWidth(std::max(r.height(), r.width() * value_));
  QLinearGradient g(f.topLeft(), f.topRight());
  const QColor color = theme::live(color_);
  g.setColorAt(0, color.darker(130));
  g.setColorAt(1, color);
  p.setBrush(g);
  p.drawRoundedRect(f, rad, rad);
}

// ---- Card -----------------------------------------------------------------

Card::Card(QWidget* parent) : QFrame(parent) { setAttribute(Qt::WA_StyledBackground, false); }

void Card::paintEvent(QPaintEvent*) {
  const auto& c = theme::colors();
  QPainter p(this);
  p.setRenderHint(QPainter::Antialiasing);
  const QRectF r = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);
  QLinearGradient g(r.topLeft(), r.bottomLeft());
  g.setColorAt(0, c.card.lighter(106));
  g.setColorAt(1, c.card);
  p.setPen(QPen(c.border, 1));
  p.setBrush(g);
  p.drawRoundedRect(r, 14, 14);
}

// ---- StatCard ---------------------------------------------------------------

StatCard::StatCard(const QString& icon, const QColor& accent, const QString& caption, QWidget* parent) : Card(parent) {
  const auto& c = theme::colors();
  auto* v = new QVBoxLayout(this);
  v->setContentsMargins(16, 14, 16, 14);
  v->setSpacing(6);

  auto* top = new QHBoxLayout;
  top->setSpacing(8);
  auto* badge = new QLabel;
  badge->setFixedSize(30, 30);
  badge->setAlignment(Qt::AlignCenter);
  QColor bg = accent;
  bg.setAlphaF(0.14f);
  badge->setStyleSheet(QStringLiteral("background: %1; border-radius: 9px;").arg(bg.name(QColor::HexArgb)));
  icons::setLabelIcon(badge, icon, accent, 18);
  auto* cap = new QLabel(caption);
  cap->setStyleSheet(QStringLiteral("color: %1; font-weight: 600;").arg(c.muted.name()));
  top->addWidget(badge);
  top->addWidget(cap, 1);
  v->addLayout(top);

  auto* valueRow = new QHBoxLayout;
  valueRow->setSpacing(4);
  value_ = new ElidedLabel(QStringLiteral("—"));  // not always a number
  value_->setTextFormat(Qt::PlainText);
  QFont vf = value_->font();
  vf.setPointSizeF(vf.pointSizeF() * 2.0);
  vf.setWeight(QFont::Bold);
  value_->setFont(vf);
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

  body_ = new QVBoxLayout;
  body_->setSpacing(6);
  v->addLayout(body_);
}

void StatCard::setValue(const QString& value, const QString& unit) {
  value_->setText(value);
  unit_->setText(unit);
}

void StatCard::setDetail(const QString& detail) { detail_->setText(detail); }

void StatCard::setValueColor(const QColor& color) {
  value_->setStyleSheet(QStringLiteral("color: %1;").arg(color.name()));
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
  marked_.insert(key);
  auto it = rows_.find(key);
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
  const QRectF bar(0.5, 0.5, width() - 1.0, 14);
  QPainterPath clip;
  clip.addRoundedRect(bar, 7, 7);
  p.setClipPath(clip);
  p.fillRect(bar, c.grid);
  if (total_ > 0) {
    qreal x = bar.left();
    for (const Segment& s : segments_) {
      const qreal w = bar.width() * std::clamp(s.value / total_, 0.0, 1.0);
      if (w <= 0) continue;
      // A hairline gap between parts keeps them apart.
      p.fillRect(QRectF(x, bar.top(), std::max<qreal>(0, w - 1.5), bar.height()), theme::live(s.color));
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
    QColor fill = c.accent;
    if (badges_[i].on) {
      fill.setAlphaF(0.14f);
      p.setPen(QPen(QColor(c.accent.red(), c.accent.green(), c.accent.blue(), 90), 1));
      p.setBrush(fill);
    } else {
      p.setPen(QPen(c.border, 1));
      p.setBrush(Qt::NoBrush);
    }
    p.drawRoundedRect(r, 8, 8);
    p.setPen(badges_[i].on ? c.accent.lighter(115) : c.faint);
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
  int shares = 0, height = 0;
  for (const auto& [w, stretch] : parts_) shares += stretch;
  const bool line = width >= from_;
  const int room = width - box_->spacing() * static_cast<int>(parts_.size() - 1);
  for (const auto& [w, stretch] : parts_) {
    const int its = line ? room * stretch / qMax(1, shares) : width;
    const int h =
        qMax(w->hasHeightForWidth() ? w->heightForWidth(its) : w->sizeHint().height(), w->minimumSizeHint().height());
    height = line ? qMax(height, h) : height + h + (height > 0 ? box_->spacing() : 0);
  }
  return height;
}

QSize SideBySide::sizeHint() const { return {from_, heightForWidth(from_)}; }

QSize SideBySide::minimumSizeHint() const {
  int least = 0;
  for (const auto& [w, stretch] : parts_) least = qMax(least, w->minimumSizeHint().width());
  return {least, heightForWidth(qMax(width(), least))};
}

void SideBySide::resizeEvent(QResizeEvent* e) {
  QWidget::resizeEvent(e);
  const auto direction = width() >= from_ ? QBoxLayout::LeftToRight : QBoxLayout::TopToBottom;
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

void fadeIn(QWidget* w) {
  auto* effect = new QGraphicsOpacityEffect(w);
  w->setGraphicsEffect(effect);
  auto* anim = new QPropertyAnimation(effect, "opacity", w);
  anim->setDuration(160);
  anim->setStartValue(0.0);
  anim->setEndValue(1.0);
  anim->setEasingCurve(QEasingCurve::OutCubic);
  // Drop the effect afterwards: it would render the page offscreen forever.
  QObject::connect(anim, &QPropertyAnimation::finished, w, [w] { w->setGraphicsEffect(nullptr); });
  anim->start(QAbstractAnimation::DeleteWhenStopped);
}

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
    if (on_) show(nullptr);
  } else if (e->type() == QEvent::FocusIn) {
    const auto reason = static_cast<QFocusEvent*>(e)->reason();
    auto* w = qobject_cast<QWidget*>(watched);
    // A window that comes forward gives it back to what had it.
    if (w && reason != Qt::ActiveWindowFocusReason && reason != Qt::PopupFocusReason) {
      const bool keyboard = reason == Qt::TabFocusReason || reason == Qt::BacktabFocusReason;
      // These show it themselves; a whole page would be too much.
      const bool own = qobject_cast<QLineEdit*>(w) || qobject_cast<QCheckBox*>(w) || qobject_cast<TabbedPage*>(w) ||
                       w->objectName() == QLatin1String("NavTree");
      show(keyboard && !own ? w : nullptr);
    }
  }
  return QObject::eventFilter(watched, e);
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

// ---- KeepScroll ------------------------------------------------------------------

KeepScroll::KeepScroll(QTreeWidget* list) : list_(list), at_(list->verticalScrollBar()->value()) {}

KeepScroll::~KeepScroll() {
  list_->doItemsLayout();  // how far it can be scrolled is known only then
  list_->verticalScrollBar()->setValue(at_);
}
