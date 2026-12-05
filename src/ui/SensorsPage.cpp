#include "SensorsPage.h"

#include <QApplication>
#include <QCheckBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QPainter>
#include <QPushButton>
#include <QTreeView>
#include <QVBoxLayout>
#include <cmath>

#include "Format.h"
#include "Icons.h"
#include "Sampler.h"
#include "Theme.h"
#include "Widgets.h"

namespace {

// Internal ids: chip rows carry 0, sensor rows carry (group index + 1).
constexpr quintptr kChipId = 0;

QString iconFor(lhw::SensorKind k) {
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

QString iconFor(lhw::ChipClass c) {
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
      return QStringLiteral("power");
    case lhw::ChipClass::Other:
      return QStringLiteral("chip");
  }
  return QStringLiteral("chip");
}

QColor kindColor(lhw::SensorKind k, double value, const lhw::Sensor& s) {
  const auto& c = theme::colors();
  switch (k) {
    case lhw::SensorKind::Temperature:
      return theme::temperatureColor(value, s.crit.value_or(s.max.value_or(0)));
    case lhw::SensorKind::Fan:
      return c.blue;
    case lhw::SensorKind::Pwm:
      return c.accent;
    case lhw::SensorKind::Voltage:
    case lhw::SensorKind::Current:
      return c.violet;
    case lhw::SensorKind::Power:
    case lhw::SensorKind::Energy:
      return c.pink;
    default:
      return c.accent;
  }
}

}  // namespace

// ---- SensorModel ----------------------------------------------------------------

SensorModel::SensorModel(const std::vector<lhw::Chip>& chips, QObject* parent)
    : QAbstractItemModel(parent), chips_(chips) {
  groups_.reserve(chips.size());
  for (const auto& chip : chips) {
    Group g{&chip, {}};
    g.rows.reserve(chip.sensors.size());
    for (const auto& s : chip.sensors) g.rows.push_back(Row{&s});
    groups_.push_back(std::move(g));
  }
}

void SensorModel::update(const Snapshot& s) {
  int flat = 0;
  for (auto& g : groups_) {
    for (auto& r : g.rows) {
      const double v = flat < s.sensors.size() ? s.sensors[flat] : qQNaN();
      flat++;
      r.series.push(v);
      if (!activityDecided_) r.active = std::isfinite(v) && lhw::looksConnected(r.sensor->kind, v);
    }
  }
  for (int gi = 0; gi < static_cast<int>(groups_.size()); gi++) {
    const int n = static_cast<int>(groups_[gi].rows.size());
    if (n == 0) continue;
    const QModelIndex parent = index(gi, 0);
    emit dataChanged(index(0, Current, parent), index(n - 1, History, parent));
  }
  if (!activityDecided_) {
    activityDecided_ = true;
    emit activityKnown();
  }
}

void SensorModel::resetStatistics() {
  for (auto& g : groups_) {
    for (auto& r : g.rows) r.series.reset();
  }
  for (int gi = 0; gi < static_cast<int>(groups_.size()); gi++) {
    const int n = static_cast<int>(groups_[gi].rows.size());
    if (n > 0) emit dataChanged(index(0, Current, index(gi, 0)), index(n - 1, History, index(gi, 0)));
  }
}

QModelIndex SensorModel::index(int row, int column, const QModelIndex& parent) const {
  if (row < 0 || column < 0 || column >= ColumnCount) return {};
  if (!parent.isValid()) {
    if (row >= static_cast<int>(groups_.size())) return {};
    return createIndex(row, column, kChipId);
  }
  if (parent.internalId() != kChipId) return {};
  const int g = parent.row();
  if (g >= static_cast<int>(groups_.size()) || row >= static_cast<int>(groups_[g].rows.size())) return {};
  return createIndex(row, column, static_cast<quintptr>(g + 1));
}

QModelIndex SensorModel::parent(const QModelIndex& child) const {
  if (!child.isValid() || child.internalId() == kChipId) return {};
  return createIndex(static_cast<int>(child.internalId() - 1), 0, kChipId);
}

int SensorModel::rowCount(const QModelIndex& parent) const {
  if (!parent.isValid()) return static_cast<int>(groups_.size());
  if (parent.internalId() != kChipId || parent.column() != 0) return 0;
  return static_cast<int>(groups_[parent.row()].rows.size());
}

QVariant SensorModel::data(const QModelIndex& idx, int role) const {
  if (!idx.isValid()) return {};
  const auto& c = theme::colors();
  if (idx.internalId() == kChipId) {
    const Group& g = groups_[idx.row()];
    if (role == IsChipRole) return true;
    if (role == ChipNameRole) return QString::fromStdString(g.chip->displayName);
    if (idx.column() != Name) return {};
    switch (role) {
      case Qt::DisplayRole:
        return QString::fromStdString(g.chip->displayName);
      case Qt::ToolTipRole:
        return tr("Driver: %1\nDevice: %2")
            .arg(QString::fromStdString(g.chip->name),
                 g.chip->devicePath.empty() ? tr("virtual") : QString::fromStdString(g.chip->devicePath));
      case Qt::DecorationRole:
        return QString(iconFor(g.chip->chipClass));
      default:
        return {};
    }
  }
  const Group& g = groups_[idx.internalId() - 1];
  const Row& r = g.rows[idx.row()];
  const lhw::SensorKind kind = r.sensor->kind;
  switch (role) {
    case IsChipRole:
      return false;
    case ActiveRole:
      return r.active;
    case KindRole:
      return static_cast<int>(kind);
    case ChipNameRole:
      return QString::fromStdString(g.chip->displayName);
    case SeriesRole:
      return QVariant::fromValue(static_cast<const void*>(&r.series));
    case Qt::DecorationRole:
      return idx.column() == Name ? QVariant(QString(iconFor(kind))) : QVariant();
    case Qt::TextAlignmentRole:
      return idx.column() == Name ? QVariant(Qt::AlignLeft | Qt::AlignVCenter)
                                  : QVariant(Qt::AlignRight | Qt::AlignVCenter);
    case Qt::ForegroundRole:
      if (idx.column() == Current) {
        const double v = r.series.last();
        if (!std::isfinite(v)) return c.faint;
        return kind == lhw::SensorKind::Temperature ? kindColor(kind, v, *r.sensor) : c.text;
      }
      if (idx.column() == Name) return r.active ? c.text : c.faint;
      return c.muted;
    case Qt::ToolTipRole: {
      QStringList lines;
      lines << QStringLiteral("%1 (%2)").arg(QString::fromStdString(r.sensor->label),
                                             QString::fromStdString(r.sensor->attr));
      const QString u = fmt::unit(kind);
      auto lim = [&](const char* name, const std::optional<double>& v) {
        if (v) lines << tr("%1 limit: %2 %3").arg(tr(name), fmt::sensorValue(kind, *v), u);
      };
      lim(QT_TR_NOOP("Low"), r.sensor->min);
      lim(QT_TR_NOOP("High"), r.sensor->max);
      lim(QT_TR_NOOP("Critical"), r.sensor->crit);
      lines << QString::fromStdString(r.sensor->inputPath);
      return lines.join('\n');
    }
    case Qt::DisplayRole: {
      const QString u = fmt::unit(kind);
      auto withUnit = [&](double v) {
        return std::isfinite(v) ? QStringLiteral("%1 %2").arg(fmt::sensorValue(kind, v), u) : QStringLiteral("—");
      };
      switch (idx.column()) {
        case Name:
          return QString::fromStdString(r.sensor->label);
        case Current:
          return withUnit(r.series.last());
        case Min:
          return r.series.hasStats() ? withUnit(r.series.min()) : QStringLiteral("—");
        case Max:
          return r.series.hasStats() ? withUnit(r.series.max()) : QStringLiteral("—");
        case Average:
          return r.series.hasStats() ? withUnit(r.series.average()) : QStringLiteral("—");
        default:
          return {};
      }
    }
    default:
      return {};
  }
}

QVariant SensorModel::headerData(int section, Qt::Orientation o, int role) const {
  if (o != Qt::Horizontal) return {};
  if (role == Qt::TextAlignmentRole)
    return section == Name || section == History ? QVariant(Qt::AlignLeft | Qt::AlignVCenter)
                                                 : QVariant(Qt::AlignRight | Qt::AlignVCenter);
  if (role != Qt::DisplayRole) return {};
  switch (section) {
    case Name:
      return tr("Sensor");
    case Current:
      return tr("Current");
    case Min:
      return tr("Min");
    case Max:
      return tr("Max");
    case Average:
      return tr("Average");
    case History:
      return tr("History");
    default:
      return {};
  }
}

// ---- SensorFilter -------------------------------------------------------------

// Qt 6.10 replaced invalidateFilter() with a begin/end pair; the CI's
// Ubuntu 24.04 build still has Qt 6.4, which only has the former.
template <typename F>
void SensorFilter::changeFilter(F&& apply) {
#if QT_VERSION >= QT_VERSION_CHECK(6, 10, 0)
  beginFilterChange();
  apply();
  endFilterChange(QSortFilterProxyModel::Direction::Rows);
#else
  apply();
  invalidateFilter();
#endif
}

void SensorFilter::setShowUnused(bool show) {
  changeFilter([&] { showUnused_ = show; });
}

void SensorFilter::setEssentialOnly(bool on) {
  changeFilter([&] { essentialOnly_ = on; });
}

void SensorFilter::setText(const QString& text) {
  changeFilter([&] { text_ = text.trimmed(); });
}

bool SensorFilter::filterAcceptsRow(int row, const QModelIndex& parent) const {
  const QModelIndex idx = sourceModel()->index(row, 0, parent);
  // Chip rows are shown when any child is (recursive filtering), never on their own.
  if (idx.data(SensorModel::IsChipRole).toBool()) return false;
  if (!showUnused_ && !idx.data(SensorModel::ActiveRole).toBool()) return false;
  if (essentialOnly_) {
    const auto kind = static_cast<lhw::SensorKind>(idx.data(SensorModel::KindRole).toInt());
    if (kind != lhw::SensorKind::Temperature && kind != lhw::SensorKind::Fan) return false;
  }
  if (text_.isEmpty()) return true;
  return idx.data(Qt::DisplayRole).toString().contains(text_, Qt::CaseInsensitive) ||
         idx.data(SensorModel::ChipNameRole).toString().contains(text_, Qt::CaseInsensitive);
}

// ---- SensorDelegate -----------------------------------------------------------

QSize SensorDelegate::sizeHint(const QStyleOptionViewItem& opt, const QModelIndex& index) const {
  QSize s = QStyledItemDelegate::sizeHint(opt, index);
  s.setHeight(std::max(s.height(), index.data(SensorModel::IsChipRole).toBool() ? 38 : 30));
  return s;
}

void SensorDelegate::paint(QPainter* p, const QStyleOptionViewItem& opt, const QModelIndex& index) const {
  const auto& c = theme::colors();
  const bool chip = index.data(SensorModel::IsChipRole).toBool();
  // Background/hover only: the text and icon are painted below by hand.
  QStyleOptionViewItem o(opt);
  initStyleOption(&o, index);
  o.text.clear();
  o.icon = QIcon();
  o.features &= ~(QStyleOptionViewItem::HasDisplay | QStyleOptionViewItem::HasDecoration);
  const QWidget* w = opt.widget;
  auto paintBackground = [&] {
    QStyle* style = w ? w->style() : QApplication::style();
    style->drawControl(QStyle::CE_ItemViewItem, &o, p, w);
  };

  if (chip) {
    // Group header: tinted band across the whole row, icon + bold name.
    p->save();
    p->fillRect(opt.rect, c.card);
    if (index.column() == SensorModel::Name) {
      const QString icon = index.data(Qt::DecorationRole).toString();
      const int sz = 18;
      const QRect ir(opt.rect.left() + 2, opt.rect.center().y() - sz / 2, sz, sz);
      p->drawPixmap(ir, icons::pixmap(icon, c.accent, sz, p->device()->devicePixelRatioF()));
      QFont f = opt.font;
      f.setBold(true);
      p->setFont(f);
      p->setPen(c.text);
      p->drawText(opt.rect.adjusted(sz + 10, 0, 0, 0), Qt::AlignVCenter | Qt::AlignLeft,
                  index.data(Qt::DisplayRole).toString());
    }
    p->restore();
    return;
  }

  if (index.column() == SensorModel::History) {
    paintBackground();
    const auto* series = static_cast<const lhw::Series*>(index.data(SensorModel::SeriesRole).value<const void*>());
    if (!series) return;
    double lo = 0, hi = 0;
    if (!series->historyRange(lo, hi)) return;
    const double span = std::max(hi - lo, 1e-6);
    lo -= span * 0.2;
    hi += span * 0.2;
    const auto kind = static_cast<lhw::SensorKind>(index.data(SensorModel::KindRole).toInt());
    QColor color = c.accent;
    switch (kind) {
      case lhw::SensorKind::Temperature:
        // Same colour as the Current cell (which knows the chip's limits).
        color = index.sibling(index.row(), SensorModel::Current).data(Qt::ForegroundRole).value<QColor>();
        break;
      case lhw::SensorKind::Fan:
        color = c.blue;
        break;
      case lhw::SensorKind::Voltage:
      case lhw::SensorKind::Current:
        color = c.violet;
        break;
      case lhw::SensorKind::Power:
      case lhw::SensorKind::Energy:
        color = c.pink;
        break;
      default:
        break;
    }
    paintSeries(*p, QRectF(opt.rect).adjusted(6, 5, -10, -5), *series, color, lo, hi, true, 1.4);
    return;
  }

  if (index.column() == SensorModel::Name) {
    paintBackground();
    const QString icon = index.data(Qt::DecorationRole).toString();
    const QColor fg = index.data(Qt::ForegroundRole).value<QColor>();
    const int sz = 15;
    const QRect ir(opt.rect.left() + 2, opt.rect.center().y() - sz / 2, sz, sz);
    QColor ic = c.muted;
    p->drawPixmap(ir, icons::pixmap(icon, ic, sz, p->device()->devicePixelRatioF()));
    p->save();
    p->setPen(fg);
    p->setFont(opt.font);
    p->drawText(opt.rect.adjusted(sz + 9, 0, 0, 0), Qt::AlignVCenter | Qt::AlignLeft,
                opt.fontMetrics.elidedText(index.data().toString(), Qt::ElideRight, opt.rect.width() - sz - 12));
    p->restore();
    return;
  }

  // Value columns: tabular-looking, right aligned, current value bold.
  paintBackground();
  p->save();
  QFont f = opt.font;
  if (index.column() == SensorModel::Current) f.setWeight(QFont::DemiBold);
  p->setFont(f);
  p->setPen(index.data(Qt::ForegroundRole).value<QColor>());
  p->drawText(opt.rect.adjusted(4, 0, -12, 0), Qt::AlignVCenter | Qt::AlignRight, index.data().toString());
  p->restore();
}

// ---- SensorsPage ----------------------------------------------------------------

SensorsPage::SensorsPage(const std::vector<lhw::Chip>& chips, QWidget* parent) : QWidget(parent) {
  auto* v = new QVBoxLayout(this);
  v->setContentsMargins(0, 0, 0, 0);
  v->setSpacing(12);

  auto* bar = new QHBoxLayout;
  bar->setSpacing(10);
  search_ = new QLineEdit;
  search_->setPlaceholderText(tr("Filter sensors…"));
  search_->setClearButtonEnabled(true);
  search_->addAction(QIcon(icons::pixmap("search", theme::colors().faint, 16, devicePixelRatioF())),
                     QLineEdit::LeadingPosition);
  search_->setMaximumWidth(320);
  showUnused_ = new QCheckBox(tr("Show unused channels"));
  showUnused_->setToolTip(
      tr("Channels that read 0, an impossible temperature or a stopped fan at startup are\n"
         "usually inputs with nothing connected to them, and are hidden by default."));
  auto* reset = new QPushButton(tr("Reset min/max"));
  count_ = new QLabel;
  count_->setStyleSheet(QStringLiteral("color: %1;").arg(theme::colors().faint.name()));
  bar->addWidget(search_, 1);
  bar->addWidget(showUnused_);
  bar->addStretch(1);
  bar->addWidget(count_);
  bar->addWidget(reset);
  v->addLayout(bar);

  model_ = new SensorModel(chips, this);
  filter_ = new SensorFilter(this);
  filter_->setRecursiveFilteringEnabled(true);
  filter_->setSourceModel(model_);

  view_ = new QTreeView;
  view_->setModel(filter_);
  view_->setItemDelegate(new SensorDelegate(view_));
  view_->setUniformRowHeights(false);
  view_->setRootIsDecorated(false);
  view_->setIndentation(14);
  view_->setSelectionMode(QAbstractItemView::NoSelection);
  view_->setFocusPolicy(Qt::NoFocus);
  view_->setMouseTracking(true);
  view_->setItemsExpandable(true);
  view_->setExpandsOnDoubleClick(true);
  view_->setAnimated(true);
  auto* h = view_->header();
  h->setStretchLastSection(true);
  h->setSectionResizeMode(SensorModel::Name, QHeaderView::Interactive);
  h->resizeSection(SensorModel::Name, 300);
  for (int col : {SensorModel::Current, SensorModel::Min, SensorModel::Max, SensorModel::Average})
    h->resizeSection(col, 110);
  h->setMinimumSectionSize(80);
  v->addWidget(view_, 1);

  connect(search_, &QLineEdit::textChanged, this, [this](const QString& t) {
    filter_->setText(t);
    expandAll();
  });
  connect(showUnused_, &QCheckBox::toggled, this, [this](bool on) {
    filter_->setShowUnused(on);
    expandAll();
  });
  connect(reset, &QPushButton::clicked, model_, &SensorModel::resetStatistics);
  connect(model_, &SensorModel::activityKnown, this, [this] {
    filter_->invalidate();
    expandAll();
  });
  expandAll();
}

void SensorsPage::setExpert(bool expert) {
  showUnused_->setVisible(expert);
  if (!expert) showUnused_->setChecked(false);
  view_->setColumnHidden(SensorModel::Average, !expert);
  filter_->setEssentialOnly(!expert);
  expandAll();
}

void SensorsPage::expandAll() {
  view_->expandAll();
  count_->setText(tr("%n sensor(s)", nullptr, visibleSensorCount()));
}

int SensorsPage::visibleSensorCount() const {
  int n = 0;
  for (int i = 0; i < filter_->rowCount(); i++) n += filter_->rowCount(filter_->index(i, 0));
  return n;
}

void SensorsPage::onSnapshot(const Snapshot& s) { model_->update(s); }
