#include "CompactPanel.h"

#include <QCloseEvent>
#include <QContextMenuEvent>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QWindow>
#include <cmath>

#include "Channels.h"
#include "Icons.h"
#include "Theme.h"

namespace {

constexpr int kPad = 10;      // around the content
constexpr int kRowGap = 4;    // between rows (column layout)
constexpr int kCellGap = 18;  // between cells (row layout)
constexpr int kNameGap = 14;  // between a name and its value

double scaleFactor(int scale) { return scale <= 0 ? 0.85 : scale == 1 ? 1.0 : 1.3; }

}  // namespace

CompactPanel::CompactPanel(ChannelCatalog* catalog, QWidget* parent)
    : QWidget(parent, Qt::Tool | Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint), catalog_(catalog) {
  setWindowTitle(tr("lhwmon panel"));
  setAttribute(Qt::WA_TranslucentBackground);
  setAttribute(Qt::WA_ShowWithoutActivating);
  setCursor(Qt::OpenHandCursor);
  setToolTip(tr("Drag to move · double click to open lhwmon · right click for options"));
  connect(catalog_, &ChannelCatalog::namesChanged, this, [this] { setChannels(ids_); });
  connect(catalog_, &ChannelCatalog::grew, this, [this] { setChannels(ids_); });
}

void CompactPanel::setChannels(const QStringList& ids) {
  ids_ = ids;
  items_.clear();
  for (const QString& id : ids) {
    const int i = catalog_->indexOf(id);
    if (i >= 0) items_.push_back({i, catalog_->channels()[static_cast<size_t>(i)].name, {}, false, 0});
  }
  nameWidth_ = valueWidth_ = 0;
  refresh();
}

void CompactPanel::setRaised(const QStringList& ids) {
  if (ids == raised_) return;
  raised_ = ids;
  refresh();
}

void CompactPanel::setRow(bool row) {
  if (row_ == row) return;
  row_ = row;
  nameWidth_ = valueWidth_ = 0;
  for (Item& it : items_) it.valueMax = 0;
  relayout();
}

void CompactPanel::setScale(int scale) {
  if (scale_ == scale) return;
  scale_ = scale;
  nameWidth_ = valueWidth_ = 0;
  for (Item& it : items_) it.valueMax = 0;
  relayout();
}

void CompactPanel::setOpacity(int percent) {
  opacity_ = qBound(20, percent, 100);
  update();
}

void CompactPanel::setOnTop(bool onTop) {
  if (onTop_ == onTop) return;
  onTop_ = onTop;
  const bool shown = isVisible();
  setWindowFlag(Qt::WindowStaysOnTopHint, onTop);  // hides the window
  if (shown) show();
}

QFont CompactPanel::nameFont() const {
  QFont f = font();
  f.setPointSizeF(f.pointSizeF() * 0.9 * scaleFactor(scale_));
  return f;
}

QFont CompactPanel::valueFont() const {
  QFont f = font();
  f.setPointSizeF(f.pointSizeF() * (row_ ? 1.25 : 1.0) * scaleFactor(scale_));
  f.setBold(true);
#if QT_VERSION >= QT_VERSION_CHECK(6, 7, 0)
  f.setFeature(QFont::Tag("tnum"), 1);  // digits of equal width: values do not wobble
#endif
  return f;
}

void CompactPanel::refresh() {
  const auto& values = catalog_->values();
  const auto& channels = catalog_->channels();
  for (Item& it : items_) {
    const auto& ch = channels[static_cast<size_t>(it.index)];
    const double v = static_cast<size_t>(it.index) < values.size() ? values[static_cast<size_t>(it.index)] : NAN;
    it.name = ch.name;
    it.value = std::isfinite(v) ? channelValueText(ch, v) : QStringLiteral("–");
    it.raised = raised_.contains(ch.id);
  }
  relayout();
}

void CompactPanel::relayout() {
  const QFontMetrics nm(nameFont()), vm(valueFont());
  for (Item& it : items_) {
    const int vw = vm.horizontalAdvance(it.value);
    nameWidth_ = std::max(nameWidth_, nm.horizontalAdvance(it.name));
    valueWidth_ = std::max(valueWidth_, vw);
    it.valueMax = std::max(it.valueMax, vw);
  }
  const QSize want = sizeHint();
  if (size() != want) {
    setFixedSize(want);
  }
  update();
}

// Cells keep the widest value seen, so a growing number does not shift its neighbours.
int CompactPanel::cellWidth(const Item& it) const {
  return std::max(smallIcon() + 4 + QFontMetrics(nameFont()).horizontalAdvance(it.name), it.valueMax);
}

int CompactPanel::smallIcon() const { return QFontMetrics(nameFont()).height() - 2; }

QSize CompactPanel::sizeHint() const {
  const QFontMetrics nm(nameFont()), vm(valueFont());
  const int n = std::max(1, static_cast<int>(items_.size()));
  if (items_.isEmpty()) return {nm.horizontalAdvance(tr("No sensors chosen")) + 2 * kPad, nm.height() + 2 * kPad};
  if (row_) {
    int width = (n - 1) * kCellGap + 2 * kPad;
    for (const Item& it : items_) width += cellWidth(it);
    return {width, nm.height() + vm.height() + 2 * kPad};
  }
  const int line = std::max(nm.height(), vm.height());
  const int icon = static_cast<int>(16 * scaleFactor(scale_));
  return {icon + 6 + nameWidth_ + kNameGap + valueWidth_ + 2 * kPad, n * line + (n - 1) * kRowGap + 2 * kPad};
}

void CompactPanel::paintEvent(QPaintEvent*) {
  const auto& c = theme::colors();
  QPainter p(this);
  p.setRenderHint(QPainter::Antialiasing);
  QColor bg = c.window;
  bg.setAlphaF(static_cast<float>(opacity_) / 100.0F);
  QPainterPath path;
  path.addRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), 10, 10);
  p.fillPath(path, bg);
  QColor border = c.border;
  border.setAlphaF(std::min(1.0F, static_cast<float>(opacity_) / 100.0F + 0.2F));
  p.setPen(QPen(border, 1));
  p.drawPath(path);

  const QFont nf = nameFont(), vf = valueFont();
  const QFontMetrics nm(nf), vm(vf);
  if (items_.isEmpty()) {
    p.setFont(nf);
    p.setPen(c.muted);
    p.drawText(rect(), Qt::AlignCenter, tr("No sensors chosen"));
    return;
  }
  const auto& channels = catalog_->channels();
  if (row_) {
    int x = kPad;
    for (const Item& it : items_) {
      const int w = cellWidth(it);
      const int si = smallIcon();
      const auto& ch = channels[static_cast<size_t>(it.index)];
      p.drawPixmap(x, kPad + (nm.height() - si) / 2,
                   icons::pixmap(ch.icon, it.raised ? c.danger : channelColor(ch), si, devicePixelRatioF()));
      p.setFont(nf);
      p.setPen(c.muted);
      p.drawText(QRect(x + si + 4, kPad, w - si - 4, nm.height()), Qt::AlignLeft | Qt::AlignVCenter, it.name);
      p.setFont(vf);
      p.setPen(it.raised ? c.danger : c.text);
      p.drawText(QRect(x, kPad + nm.height(), w, vm.height()), Qt::AlignLeft | Qt::AlignVCenter, it.value);
      x += w + kCellGap;
    }
    return;
  }
  const int line = std::max(nm.height(), vm.height());
  const int icon = static_cast<int>(16 * scaleFactor(scale_));
  int y = kPad;
  for (const Item& it : items_) {
    const auto& ch = channels[static_cast<size_t>(it.index)];
    const QColor tint = it.raised ? c.danger : channelColor(ch);
    p.drawPixmap(kPad, y + (line - icon) / 2, icons::pixmap(ch.icon, tint, icon, devicePixelRatioF()));
    const int nx = kPad + icon + 6;
    p.setFont(nf);
    p.setPen(c.muted);
    p.drawText(QRect(nx, y, nameWidth_, line), Qt::AlignLeft | Qt::AlignVCenter, it.name);
    p.setFont(vf);
    p.setPen(it.raised ? c.danger : c.text);
    p.drawText(QRect(width() - kPad - valueWidth_, y, valueWidth_, line), Qt::AlignRight | Qt::AlignVCenter, it.value);
    y += line + kRowGap;
  }
}

void CompactPanel::mousePressEvent(QMouseEvent* e) {
  if (e->button() == Qt::LeftButton && windowHandle()) {
    windowHandle()->startSystemMove();  // X11 and Wayland alike
    e->accept();
    return;
  }
  QWidget::mousePressEvent(e);
}

void CompactPanel::mouseDoubleClickEvent(QMouseEvent* e) {
  if (e->button() == Qt::LeftButton) emit openRequested();
}

void CompactPanel::contextMenuEvent(QContextMenuEvent* e) {
  QMenu menu(this);
  menu.addAction(tr("Open lhwmon"), this, &CompactPanel::openRequested);
  menu.addAction(tr("Choose sensors…"), this, &CompactPanel::chooseRequested);
  QAction* top = menu.addAction(tr("Always on top"));
  top->setCheckable(true);
  top->setChecked(onTop_);
  connect(top, &QAction::toggled, this, &CompactPanel::onTopToggled);
  menu.addSeparator();
  menu.addAction(tr("Close panel"), this, &CompactPanel::closeRequested);
  menu.exec(e->globalPos());
}

void CompactPanel::closeEvent(QCloseEvent* e) {
  // Alt+F4 and the like: the manager hides it (and remembers). Closes from
  // the app itself, as on quit, go through: refusing them would cancel the quit.
  if (!e->spontaneous()) {
    QWidget::closeEvent(e);
    return;
  }
  e->ignore();
  emit closeRequested();
}
