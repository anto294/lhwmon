#include "ScoreChart.h"

#include <QAccessible>
#include <QHelpEvent>
#include <QPainter>
#include <QPainterPath>
#include <QRegion>
#include <QStringList>
#include <QToolTip>
#include <algorithm>
#include <cmath>

#include "Format.h"
#include "Theme.h"

namespace {

constexpr qreal kBar = 10, kBetweenBars = 5, kBetweenRows = 13;
constexpr qreal kHeader = 22;  // the name of the line
constexpr int kReference = 1000;

// Square where it begins, round where it ends.
void paintBarTo(QPainter& p, const QRectF& rect, const QColor& color) {
  const qreal r = std::min<qreal>(4, rect.width());
  QPainterPath path;
  path.moveTo(rect.topLeft());
  path.lineTo(rect.right() - r, rect.top());
  path.quadTo(rect.right(), rect.top(), rect.right(), rect.top() + r);
  path.lineTo(rect.right(), rect.bottom() - r);
  path.quadTo(rect.right(), rect.bottom(), rect.right() - r, rect.bottom());
  path.lineTo(rect.bottomLeft());
  path.closeSubpath();
  p.fillPath(path, color);
}

}  // namespace

ScoreChart::ScoreChart(QWidget* parent) : QWidget(parent), run_(this, 420, motion::kClick) {
  setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
}

QColor ScoreChart::barColor(int color) {
  const auto& c = theme::colors();
  return color == 0 ? c.accent : color == 1 ? c.blue : c.violet;
}

void ScoreChart::setRows(const QList<Row>& rows) {
  const bool same = rows.size() == rows_.size();
  QList<double> now;  // where the bars are at this moment
  qsizetype i = 0;
  for (const Row& row : rows_)
    for (const Bar& bar : row.bars) {
      const double from = i < from_.size() ? from_[i] : 0;
      now << from + (bar.points - from) * run_.at();
      i++;
    }
  topFrom_ = topFrom_ + (top_ - topFrom_) * run_.at();
  rows_ = rows;
  from_ = same ? now : QList<double>();
  double most = 0;
  QStringList spoken;
  for (const Row& row : rows_)
    for (const Bar& bar : row.bars) {
      most = std::max({most, bar.points, bar.other});
      if (!bar.tip.isEmpty()) spoken << bar.tip;
    }
  // Room to see the reference line, whatever the bars; round numbers of 500.
  top_ = std::max(1500.0, std::ceil(most / 500) * 500);
  if (!same) topFrom_ = top_;
  setAccessibleDescription(spoken.join(QLatin1Char('\n')));
  updateGeometry();
  run_.start();
  update();
}

qreal ScoreChart::rowHeight(const Row& row) const {
  const qreal bars = static_cast<qreal>(row.bars.size()) * (kBar + kBetweenBars) - kBetweenBars;
  return std::max<qreal>(bars, fontMetrics().height());
}

ScoreChart::Place ScoreChart::place() const {
  Place at;
  qreal names = 0;
  for (const Row& row : rows_) names = std::max(names, QFontMetricsF(font()).horizontalAdvance(row.name));
  names = std::min(names, width() * 0.35);
  const qreal numbers = QFontMetricsF(font()).horizontalAdvance(QStringLiteral("00,000")) + 10;
  at.names = QRectF(0, kHeader, names, height() - kHeader);
  at.bars = QRectF(names + 14, kHeader, std::max<qreal>(width() - names - 14 - numbers, 40), height() - kHeader);
  at.top = topFrom_ + (top_ - topFrom_) * run_.at();
  return at;
}

QSize ScoreChart::sizeHint() const {
  qreal h = kHeader;
  for (const Row& row : rows_) h += rowHeight(row) + kBetweenRows;
  return {520, static_cast<int>(std::ceil(h))};
}

QSize ScoreChart::minimumSizeHint() const { return {300, sizeHint().height()}; }

void ScoreChart::paintEvent(QPaintEvent*) {
  const auto& c = theme::colors();
  QPainter p(this);
  p.setRenderHint(QPainter::Antialiasing);
  const Place at = place();
  const auto x = [&at](double points) { return at.bars.left() + at.bars.width() * std::min(points / at.top, 1.0); };
  const QFontMetricsF fm(font());

  // Hair lines at round numbers, few of them; the bars begin at the first.
  int step = 500;
  while (at.top / step > 6) step *= 2;
  p.setPen(QPen(c.grid, 1));
  for (int v = 0; v <= at.top; v += step) {
    if (v == kReference) continue;
    const qreal line = std::round(x(v)) + 0.5;
    p.drawLine(QPointF(line, at.bars.top()), QPointF(line, at.bars.bottom()));
  }

  QRegion numbers;  // which the line of the reference must not cross
  qreal y = kHeader + kBetweenRows / 2;
  qsizetype i = 0;
  for (const Row& row : rows_) {
    const qreal height = rowHeight(row);
    p.setPen(c.text);
    p.drawText(QRectF(at.names.left(), y, at.names.width(), height), Qt::AlignLeft | Qt::AlignVCenter,
               fm.elidedText(row.name, Qt::ElideRight, at.names.width()));
    const qreal bars = static_cast<qreal>(row.bars.size()) * (kBar + kBetweenBars) - kBetweenBars;
    qreal top = y + (height - bars) / 2;
    for (const Bar& bar : row.bars) {
      const double from = i < from_.size() ? from_[i] : 0;
      const double points = from + (bar.points - from) * run_.at();
      const qreal end = x(points);
      if (points > 0) {
        const QRectF rect(at.bars.left(), top, std::max<qreal>(end - at.bars.left(), 2), kBar);
        paintBarTo(p, rect, barColor(bar.color));
        const QString number = fmt::number(bar.points, 0);
        const QRectF box(end + 7, top + (kBar - fm.height()) / 2, fm.horizontalAdvance(number), fm.height());
        p.setPen(c.muted);
        p.drawText(box, Qt::AlignLeft | Qt::AlignVCenter, number);
        numbers += box.adjusted(-3, 0, 3, 0).toAlignedRect();
      }
      if (bar.other > 0) {  // with a ring of what it lies on, to be seen on the bar
        const qreal mark = x(bar.other);
        p.setPen(QPen(c.card, 5, Qt::SolidLine, Qt::FlatCap));
        p.drawLine(QPointF(mark, top - 2), QPointF(mark, top + kBar + 2));
        p.setPen(QPen(c.text, 2, Qt::SolidLine, Qt::FlatCap));
        p.drawLine(QPointF(mark, top - 2), QPointF(mark, top + kBar + 2));
      }
      top += kBar + kBetweenBars;
      i++;
    }
    y += height + kBetweenRows;
  }

  // The 1000 points: over the bars, with its name on top.
  const qreal reference = std::round(x(kReference)) + 0.5;
  QPen dashes(c.muted, 1.5);
  dashes.setDashPattern({4, 3});
  p.setPen(dashes);
  p.setClipRegion(QRegion(rect()) - numbers);
  p.drawLine(QPointF(reference, kHeader - 2), QPointF(reference, at.bars.bottom()));
  p.setClipping(false);
  p.setPen(c.muted);
  p.drawText(QRectF(reference - 100, 0, 200, kHeader - 4), Qt::AlignHCenter | Qt::AlignVCenter,
             fmt::number(kReference, 0));
}

const ScoreChart::Bar* ScoreChart::barAt(const QPointF& at) const {
  qreal y = kHeader + kBetweenRows / 2;
  for (const Row& row : rows_) {
    const qreal height = rowHeight(row);
    // A whole row, name included: a thin bar is hard to hit.
    if (at.y() >= y - kBetweenRows / 2 && at.y() < y + height + kBetweenRows / 2 && !row.bars.isEmpty()) {
      const qreal share = (height + kBetweenRows) / static_cast<qreal>(row.bars.size());
      const auto i = static_cast<qsizetype>((at.y() - y + kBetweenRows / 2) / share);
      return &row.bars[std::clamp<qsizetype>(i, 0, row.bars.size() - 1)];
    }
    y += height + kBetweenRows;
  }
  return nullptr;
}

bool ScoreChart::event(QEvent* e) {
  if (e->type() == QEvent::ToolTip) {
    auto* he = static_cast<QHelpEvent*>(e);
    const Bar* bar = barAt(he->pos());
    if (bar && !bar->tip.isEmpty()) {
      QToolTip::showText(he->globalPos(), bar->tip, this);
    } else {
      QToolTip::hideText();
      e->ignore();
    }
    return true;
  }
  return QWidget::event(e);
}
