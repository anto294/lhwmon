#include "SensorsPage.h"

#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QMenu>
#include <QMessageBox>
#include <QPainter>
#include <QPushButton>
#include <QScrollBar>
#include <QSet>
#include <QToolButton>
#include <QTreeView>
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
      return theme::temperatureText(value, s.crit.value_or(s.max.value_or(0)));
    case lhw::SensorKind::Fan:
      return c.sky;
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

// "1.5" / "1,5", without trailing zeros.
QString shortNumber(double v) { return QLocale().toString(v, 'g', QLocale::FloatingPointShortest); }

// "× 8 + 0.2 V", "− 2.5 °C": a channel's correction, offsets in the unit shown.
QString correctionText(lhw::SensorKind kind, const lhw::SensorCustom& c) {
  QStringList parts;
  if (c.scale != 1.0) parts << QStringLiteral("× %1").arg(shortNumber(c.scale));
  if (c.offset != 0.0) {
    const double off =
        kind == lhw::SensorKind::Temperature ? lhw::deltaFromCelsius(c.offset, fmt::temperatureUnit()) : c.offset;
    parts << QStringLiteral("%1 %2 %3")
                 .arg(off < 0 ? QStringLiteral("−") : QStringLiteral("+"), shortNumber(std::abs(off)), fmt::unit(kind));
  }
  return parts.join(QLatin1Char(' '));
}

}  // namespace

// ---- SensorModel ----------------------------------------------------------------

SensorModel::SensorModel(const std::vector<lhw::Chip>& chips, const SensorPrefs* prefs, QObject* parent)
    : QAbstractItemModel(parent), chips_(chips), prefs_(prefs) {
  addSensors();
  applied_ = prefs_->settings();
  build();
}

void SensorModel::addSensors() {
  for (size_t ci = chipStart_.size(); ci < chips_.size(); ci++) {
    chipStart_.push_back(static_cast<int>(series_.size()));
    gone_.push_back(false);
    const size_t all = series_.size() + chips_[ci].sensors.size();
    series_.resize(all, lhw::Series(120));
    decided_.resize(all, false);
    active_.resize(all, true);
    mayAppear_.resize(all, false);
  }
}

void SensorModel::chipsAdded() {
  beginResetModel();
  addSensors();
  build();
  endResetModel();
}

void SensorModel::build() {
  const auto& settings = prefs_->settings();
  groups_.clear();
  for (size_t ci : settings.chipIndexes(chips_)) {
    Group g{ci, {}};
    for (size_t si : settings.sensorIndexes(chips_[ci]))
      g.rows.push_back(Row{si, chipStart_[ci] + static_cast<int>(si)});
    groups_.push_back(std::move(g));
  }
}

void SensorModel::reload() {
  const auto& settings = prefs_->settings();
  for (size_t ci = 0; ci < chips_.size(); ci++) {
    for (size_t si = 0; si < chips_[ci].sensors.size(); si++) {
      const std::string& id = chips_[ci].sensors[si].id;
      const auto before = applied_.sensor(id), now = settings.sensor(id);
      if (before.scale != now.scale || before.offset != now.offset)
        series_[static_cast<size_t>(chipStart_[ci]) + si].reset();
    }
  }
  applied_ = settings;
  beginResetModel();
  build();
  endResetModel();
}

void SensorModel::refreshValues() {
  for (int gi = 0; gi < static_cast<int>(groups_.size()); gi++) {
    const int n = static_cast<int>(groups_[gi].rows.size());
    if (n > 0) emit dataChanged(index(0, Name, index(gi, 0)), index(n - 1, History, index(gi, 0)));
  }
}

void SensorModel::update(const Snapshot& s) {
  std::vector<int> appeared;
  std::vector<bool> newChip(chips_.size(), false);
  size_t chip = 0;
  for (size_t i = 0; i < series_.size(); i++) {
    const int fi = static_cast<int>(i);
    while (chip + 1 < chips_.size() && chipStart_[chip + 1] <= fi) chip++;
    const double v = fi < s.sensors.size() ? s.sensors[fi] : qQNaN();
    series_[i].push(v);
    if (decided_[i] && !mayAppear_[i]) continue;
    // Decided on the reading the chip reports: a correction must not make
    // an unconnected input look connected.
    const double raw = fi < s.rawSensors.size() ? s.rawSensors[fi] : v;
    const lhw::Sensor& sensor = chips_[chip].sensors[static_cast<size_t>(fi - chipStart_[chip])];
    const bool connected = std::isfinite(raw) && lhw::looksConnected(sensor.kind, raw);
    if (!decided_[i]) {
      decided_[i] = true;
      newChip[chip] = true;
      // Inputs the board profile marks as not wired count as unused.
      active_[i] = connected && !sensor.ignoredByProfile;
      // A fan that stands still and a device that sleeps may start later. A
      // temperature that cannot be true is an input with nothing on it,
      // whatever it drifts to.
      mayAppear_[i] = !connected && !sensor.ignoredByProfile &&
                      !(sensor.kind == lhw::SensorKind::Temperature && std::isfinite(raw));
    } else if (connected) {
      appeared.push_back(fi);
    }
  }
  for (int gi = 0; gi < static_cast<int>(groups_.size()); gi++) {
    const int n = static_cast<int>(groups_[gi].rows.size());
    if (n == 0) continue;
    const QModelIndex parent = index(gi, 0);
    emit dataChanged(index(0, Current, parent), index(n - 1, History, parent));
  }
  if (!activityKnown_) {
    activityKnown_ = true;
    newChip.assign(newChip.size(), false);
    emit activityKnown();
  }
  const auto shown = [this](const Row& r) { return bool(active_[static_cast<size_t>(r.flat)]); };
  for (int gi = 0; gi < static_cast<int>(groups_.size()); gi++) {
    const size_t ci = groups_[gi].chip;
    if (newChip[ci]) emit sensorAppeared(index(gi, 0), true);
    const bool gone = ci < s.hwmon.size() && s.hwmon[ci].empty();
    if (gone == gone_[ci]) continue;
    gone_[ci] = gone;
    emit chipMoved(index(gi, 0), gone);
  }
  for (const int fi : appeared) {
    for (int gi = 0; gi < static_cast<int>(groups_.size()); gi++) {
      const auto& rows = groups_[gi].rows;
      if (std::none_of(rows.begin(), rows.end(), [fi](const Row& r) { return r.flat == fi; })) continue;
      const bool chipIsNew = std::none_of(rows.begin(), rows.end(), shown);
      active_[static_cast<size_t>(fi)] = true;
      mayAppear_[static_cast<size_t>(fi)] = false;
      emit sensorAppeared(index(gi, 0), chipIsNew);
    }
  }
}

void SensorModel::resetStatistics() {
  for (auto& series : series_) series.reset();
  refreshValues();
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
  const auto& settings = prefs_->settings();
  if (idx.internalId() == kChipId) {
    const Group& g = groups_[idx.row()];
    const lhw::Chip& chip = chips_[g.chip];
    const bool hidden = settings.chip(chip.id).hidden;
    if (role == IsChipRole) return true;
    if (role == ChipRole) return static_cast<int>(g.chip);
    if (role == SensorRole) return -1;
    if (role == HiddenRole) return hidden;
    if (role == GoneRole) return bool(gone_[g.chip]);
    if (role == ChipNameRole) return QString::fromStdString(settings.chipName(chip));
    if (idx.column() != Name) return {};
    switch (role) {
      case Qt::DisplayRole: {
        const QString name = QString::fromStdString(settings.chipName(chip));
        return hidden ? tr("%1 · hidden").arg(name) : name;
      }
      case Qt::ToolTipRole: {
        QStringList lines;
        if (settings.chipName(chip) != chip.displayName) lines << QString::fromStdString(chip.displayName);
        lines << tr("Driver: %1\nDevice: %2")
                     .arg(QString::fromStdString(chip.name),
                          chip.devicePath.empty() ? tr("virtual") : QString::fromStdString(chip.devicePath));
        if (!chip.profile.empty())
          lines << tr("Channel names and scaling: the lm-sensors profile of this board (%1)")
                       .arg(QString::fromStdString(chip.profile));
        lines << tr("Right-click to rename, hide or move it");
        return lines.join('\n');
      }
      case Qt::DecorationRole:
        return QString(iconFor(chip.chipClass));
      default:
        return {};
    }
  }
  const Group& g = groups_[idx.internalId() - 1];
  const Row& r = g.rows[idx.row()];
  const lhw::Chip& chip = chips_[g.chip];
  const lhw::Sensor& sensor = chip.sensors[r.sensor];
  const lhw::SensorCustom custom = settings.sensor(sensor.id);
  const lhw::Series& series = series_[static_cast<size_t>(r.flat)];
  const bool active = active_[static_cast<size_t>(r.flat)];
  const bool hidden = custom.hidden || settings.chip(chip.id).hidden;
  const lhw::SensorKind kind = sensor.kind;
  switch (role) {
    case IsChipRole:
      return false;
    case ActiveRole:
      return active;
    case GoneRole:
      return bool(gone_[g.chip]);
    case HiddenRole:
      return hidden;
    case ChipRole:
      return static_cast<int>(g.chip);
    case SensorRole:
      return static_cast<int>(r.sensor);
    case KindRole:
      return static_cast<int>(kind);
    case ChipNameRole:
      return QString::fromStdString(settings.chipName(chip));
    case SeriesRole:
      return QVariant::fromValue(static_cast<const void*>(&series));
    case Qt::DecorationRole:
      return idx.column() == Name ? QVariant(QString(iconFor(kind))) : QVariant();
    case Qt::TextAlignmentRole:
      return idx.column() == Name ? QVariant(Qt::AlignLeft | Qt::AlignVCenter)
                                  : QVariant(Qt::AlignRight | Qt::AlignVCenter);
    case Qt::ForegroundRole:
      if (idx.column() == Current) {
        const double v = series.last();
        if (!std::isfinite(v)) return c.faint;
        if (hidden) return c.muted;
        return kind == lhw::SensorKind::Temperature ? kindColor(kind, v, sensor) : c.text;
      }
      if (idx.column() == Name) return active && !hidden ? c.text : c.faint;
      return c.muted;
    case Qt::ToolTipRole: {
      QStringList lines;
      lines << QStringLiteral("%1 (%2)").arg(QString::fromStdString(sensor.label), QString::fromStdString(sensor.attr));
      const QString u = fmt::unit(kind);
      auto lim = [&](const char* name, const std::optional<double>& v) {
        if (v) lines << tr("%1 limit: %2 %3").arg(tr(name), fmt::sensorValue(kind, *v), u);
      };
      lim(QT_TR_NOOP("Low"), sensor.min);
      lim(QT_TR_NOOP("High"), sensor.max);
      lim(QT_TR_NOOP("Critical"), sensor.crit);
      if (custom.corrects()) lines << tr("Corrected: %1").arg(correctionText(kind, custom));
      lines << QString::fromStdString(sensor.inputPath);
      lines << tr("Right-click to rename, hide, move or correct it");
      return lines.join('\n');
    }
    case Qt::DisplayRole: {
      const QString u = fmt::unit(kind);
      const int decimals = custom.decimals.value_or(-1);
      auto withUnit = [&](double v) {
        return std::isfinite(v) ? QStringLiteral("%1 %2").arg(fmt::sensorValue(kind, v, decimals), u)
                                : QStringLiteral("—");
      };
      switch (idx.column()) {
        case Name: {
          const QString name = QString::fromStdString(settings.sensorName(sensor));
          return custom.hidden ? tr("%1 · hidden").arg(name) : name;
        }
        case Current:
          return withUnit(series.last());
        case Min:
          return series.hasStats() ? withUnit(series.min()) : QStringLiteral("—");
        case Max:
          return series.hasStats() ? withUnit(series.max()) : QStringLiteral("—");
        case Average:
          return series.hasStats() ? withUnit(series.average()) : QStringLiteral("—");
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

void SensorFilter::setShowHidden(bool show) {
  changeFilter([&] { showHidden_ = show; });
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
  if (idx.data(SensorModel::GoneRole).toBool()) return false;
  if (!showUnused_ && !idx.data(SensorModel::ActiveRole).toBool()) return false;
  if (!showHidden_ && idx.data(SensorModel::HiddenRole).toBool()) return false;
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
  // The row the arrows are on, while the table has the keyboard: like the mouse's.
  const auto* view = qobject_cast<const QAbstractItemView*>(opt.widget);
  const bool here = view && view->hasFocus() && view->currentIndex().siblingAtColumn(0) == index.siblingAtColumn(0);
  // Background/hover only: the text and icon are painted below by hand.
  QStyleOptionViewItem o(opt);
  initStyleOption(&o, index);
  o.text.clear();
  o.icon = QIcon();
  o.features &= ~(QStyleOptionViewItem::HasDisplay | QStyleOptionViewItem::HasDecoration);
  if (here) o.state |= QStyle::State_MouseOver;
  const QWidget* w = opt.widget;
  auto paintBackground = [&] {
    QStyle* style = w ? w->style() : QApplication::style();
    style->drawControl(QStyle::CE_ItemViewItem, &o, p, w);
  };

  if (chip) {
    // Group header: tinted band across the whole row, icon + bold name.
    p->save();
    p->fillRect(opt.rect, here ? c.cardHover : c.card);
    if (index.column() == SensorModel::Name) {
      const QString icon = index.data(Qt::DecorationRole).toString();
      const int sz = 18;
      const QRect ir(opt.rect.left() + 2, opt.rect.center().y() - sz / 2, sz, sz);
      p->drawPixmap(ir, icons::pixmap(icon, c.accent, sz, p->device()->devicePixelRatioF()));
      QFont f = opt.font;
      f.setBold(true);
      p->setFont(f);
      p->setPen(index.data(SensorModel::HiddenRole).toBool() ? c.faint : c.text);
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
        color = c.sky;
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
    const QRectF to = QRectF(opt.rect).adjusted(6, 5, -10, -5);
    paintSeries(*p, to, *series, seriesInk(to, color, true, 1.5), lo, hi);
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

// ---- SensorDialog -------------------------------------------------------------

SensorDialog::SensorDialog(const lhw::Chip& chip, const lhw::Sensor& sensor, lhw::SensorCustom custom, double raw,
                           QWidget* parent)
    : QDialog(parent), sensor_(sensor), raw_(raw) {
  const auto& c = theme::colors();
  setWindowTitle(tr("Customise sensor"));
  auto* v = new QVBoxLayout(this);
  v->setContentsMargins(20, 18, 20, 16);
  v->setSpacing(14);

  auto* title = new QLabel(QString::fromStdString(sensor.label));
  QFont tf = title->font();
  tf.setPointSizeF(tf.pointSizeF() * 1.25);
  tf.setBold(true);
  title->setFont(tf);
  auto* where = new QLabel(
      QStringLiteral("%1 · %2").arg(QString::fromStdString(chip.displayName), QString::fromStdString(sensor.attr)));
  where->setStyleSheet(QStringLiteral("color: %1;").arg(c.muted.name()));
  v->addWidget(title);
  v->addWidget(where);

  const bool temperature = sensor.kind == lhw::SensorKind::Temperature;
  const QString unit = fmt::unit(sensor.kind);
  auto* form = new QFormLayout;
  form->setHorizontalSpacing(14);
  form->setVerticalSpacing(10);
  form->setLabelAlignment(Qt::AlignLeft);
  name_ = new QLineEdit;
  name_->setPlaceholderText(QString::fromStdString(sensor.label));
  name_->setMinimumWidth(260);
  form->addRow(tr("Name"), name_);

  scale_ = new QDoubleSpinBox;
  scale_->setDecimals(3);
  scale_->setRange(0.001, 1000);  // never 0: every reading would be the offset
  scale_->setSingleStep(0.1);
  scale_->setPrefix(QStringLiteral("× "));
  scale_->setToolTip(
      tr("For a reading behind a resistor divider the driver does not know about: a +12 V line read "
         "through a 1:8 divider needs × 8."));
  form->addRow(tr("Multiply by"), scale_);
  offset_ = new QDoubleSpinBox;
  offset_->setDecimals(temperature ? 1 : 3);
  offset_->setRange(-1000, 1000);
  offset_->setSingleStep(temperature ? 0.5 : 0.01);
  offset_->setSuffix(QStringLiteral(" ") + unit);
  offset_->setToolTip(tr("Added after the multiplication: for a sensor that reads a few degrees high or low."));
  form->addRow(tr("Then add"), offset_);

  decimals_ = new QComboBox;
  decimals_->addItem(tr("Automatic (%1)").arg(fmt::sensorDecimals(sensor.kind)), -1);
  for (int d = 0; d <= 3; d++) decimals_->addItem(QString::number(d), d);
  form->addRow(tr("Decimals"), decimals_);
  v->addLayout(form);

  preview_ = new QLabel;
  preview_->setStyleSheet(QStringLiteral("color: %1;").arg(c.text.name()));
  v->addWidget(preview_);

  hidden_ = new QCheckBox(tr("Hide this sensor"));
  v->addWidget(hidden_);

  auto* note =
      new QLabel(tr("Corrections change the values lhwmon shows. Fan control keeps using the readings "
                    "exactly as the chip reports them."));
  note->setWordWrap(true);
  note->setStyleSheet(QStringLiteral("color: %1;").arg(c.faint.name()));
  v->addWidget(note);

  auto* buttons =
      new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel | QDialogButtonBox::RestoreDefaults);
  buttons->button(QDialogButtonBox::RestoreDefaults)->setText(tr("Reset"));
  v->addWidget(buttons);
  connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
  connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
  connect(buttons->button(QDialogButtonBox::RestoreDefaults), &QPushButton::clicked, this,
          [this] { setFields(lhw::SensorCustom{}); });

  setFields(custom);
  for (auto* s : {scale_, offset_})
    connect(s, qOverload<double>(&QDoubleSpinBox::valueChanged), this, &SensorDialog::updatePreview);
  connect(decimals_, qOverload<int>(&QComboBox::currentIndexChanged), this, &SensorDialog::updatePreview);
  updatePreview();
  nameFields(this);
  keepWhole(this);
}

void SensorDialog::setFields(const lhw::SensorCustom& custom) {
  name_->setText(QString::fromStdString(custom.name));
  scale_->setValue(custom.scale);
  // Offsets are stored in °C; typed in the unit shown.
  offset_->setValue(sensor_.kind == lhw::SensorKind::Temperature
                        ? lhw::deltaFromCelsius(custom.offset, fmt::temperatureUnit())
                        : custom.offset);
  decimals_->setCurrentIndex(std::max(0, decimals_->findData(custom.decimals.value_or(-1))));
  hidden_->setChecked(custom.hidden);
}

lhw::SensorCustom SensorDialog::result() const {
  lhw::SensorCustom c;
  c.name = name_->text().trimmed().toStdString();
  if (c.name == sensor_.label) c.name.clear();
  c.scale = scale_->value();
  c.offset = sensor_.kind == lhw::SensorKind::Temperature
                 ? lhw::deltaToCelsius(offset_->value(), fmt::temperatureUnit())
                 : offset_->value();
  if (const int d = decimals_->currentData().toInt(); d >= 0) c.decimals = d;
  c.hidden = hidden_->isChecked();
  return c;
}

void SensorDialog::updatePreview() {
  if (!std::isfinite(raw_)) {
    preview_->setText(tr("No reading right now."));
    return;
  }
  const lhw::SensorCustom c = result();
  const QString unit = fmt::unit(sensor_.kind);
  const int decimals = c.decimals.value_or(-1);
  const QString reported = QStringLiteral("%1 %2").arg(fmt::sensorValue(sensor_.kind, raw_, decimals), unit);
  if (!c.corrects()) {
    preview_->setText(tr("Reads %1").arg(reported));
    return;
  }
  const QString shown =
      QStringLiteral("%1 %2").arg(fmt::sensorValue(sensor_.kind, raw_ * c.scale + c.offset, decimals), unit);
  preview_->setText(tr("The chip reports %1, shown as %2").arg(reported, shown));
}

// ---- SensorsPage ----------------------------------------------------------------

SensorsPage::SensorsPage(const std::vector<lhw::Chip>& chips, SensorPrefs* prefs, QWidget* parent)
    : QWidget(parent), chips_(chips), prefs_(prefs) {
  auto* v = new QVBoxLayout(this);
  v->setContentsMargins(0, 0, 0, 0);
  v->setSpacing(12);

  auto* bar = new FlowLayout(10, 8);
  search_ = new QLineEdit;
  search_->setPlaceholderText(tr("Filter sensors…"));
  search_->setClearButtonEnabled(true);
  search_->addAction(icons::icon(QStringLiteral("search"), theme::colors().faint), QLineEdit::LeadingPosition);
  search_->setFixedWidth(260);
  showUnused_ = new QCheckBox(tr("Unused channels"));
  showUnused_->setToolTip(
      tr("Channels that read 0, an impossible temperature or a stopped fan at startup are\n"
         "usually inputs with nothing connected to them, and are hidden by default."));
  showHidden_ = new QCheckBox;
  showHidden_->setToolTip(tr("Show the sensors and chips you hid, to bring them back"));
  auto* reset = new QPushButton(tr("Reset min/max"));
  count_ = new QLabel;
  count_->setStyleSheet(QStringLiteral("color: %1;").arg(theme::colors().faint.name()));
  bar->addWidget(search_);
  bar->addWidget(showUnused_);
  bar->addWidget(showHidden_);
  bar->addSpring();
  bar->addWidget(count_);
  missing_ = new QPushButton;
  missing_->setFlat(true);
  missing_->setCursor(Qt::PointingHandCursor);
  missing_->setToolTip(tr("Why a sensor may be missing, and how to fix it"));
  connect(missing_, &QPushButton::clicked, this, &SensorsPage::diagnosticsRequested);
  setSuggestions(0);
  bar->addWidget(missing_);
  bar->addWidget(reset);
  v->addLayout(bar);

  model_ = new SensorModel(chips, prefs_, this);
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
  view_->setFocusPolicy(Qt::TabFocus);
  view_->setAccessibleName(tr("Sensors"));
  setFocusProxy(view_);  // the arrows, once Ctrl+Tab has come here
  view_->setMouseTracking(true);
  view_->setItemsExpandable(true);
  view_->setExpandsOnDoubleClick(true);
  view_->setAnimated(true);
  view_->setContextMenuPolicy(Qt::CustomContextMenu);
  auto* h = view_->header();
  h->setStretchLastSection(true);
  h->setSectionResizeMode(SensorModel::Name, QHeaderView::Interactive);
  h->setMinimumSectionSize(80);
  view_->viewport()->installEventFilter(this);  // see fitColumns()
  connect(h, &QHeaderView::sectionResized, this, [this](int column, int before, int now) {
    // Not the last, which follows the window, nor one that is hidden or shown again.
    if (!fitting_ && column != SensorModel::History && before > 0 && now > 0) widthsChosen_ = true;
  });
  v->addWidget(view_, 1);

  connect(search_, &QLineEdit::textChanged, this, [this](const QString& t) {
    filter_->setText(t);
    expandAll();
  });
  connect(showUnused_, &QCheckBox::toggled, this, [this](bool on) {
    filter_->setShowUnused(on);
    expandAll();
  });
  connect(showHidden_, &QCheckBox::toggled, this, [this](bool on) {
    filter_->setShowHidden(on);
    expandAll();
  });
  connect(prefs_, &SensorPrefs::temperatureUnitChanged, model_, &SensorModel::refreshValues);
  connect(prefs_, &SensorPrefs::changed, this, [this] {
    model_->reload();
    updateHiddenToggle();
    expandAll();
  });
  connect(reset, &QPushButton::clicked, model_, &SensorModel::resetStatistics);
  connect(model_, &SensorModel::activityKnown, this, [this] {
    filter_->invalidate();
    expandAll();
  });
  const auto refilter = [this](const QModelIndex& chip, bool open) {
    filter_->invalidate();
    if (open) view_->expand(filter_->mapFromSource(chip));  // the others stay as they were left
    updateCount();
  };
  connect(model_, &SensorModel::sensorAppeared, this, refilter);
  connect(model_, &SensorModel::chipMoved, this,
          [refilter](const QModelIndex& chip, bool gone) { refilter(chip, !gone); });
  connect(view_, &QTreeView::customContextMenuRequested, this, &SensorsPage::showMenu);
  connect(view_, &QTreeView::doubleClicked, this, [this](const QModelIndex& idx) {
    const int sensor = idx.data(SensorModel::SensorRole).toInt();
    if (sensor >= 0)
      customise(static_cast<size_t>(idx.data(SensorModel::ChipRole).toInt()), static_cast<size_t>(sensor));
  });
  updateHiddenToggle();
  expandAll();
}

bool SensorsPage::eventFilter(QObject* watched, QEvent* e) {
  if (watched == view_->viewport() && e->type() == QEvent::Resize) fitColumns();
  return QWidget::eventFilter(watched, e);
}

void SensorsPage::fitColumns() {
  if (widthsChosen_) return;
  fitting_ = true;
  // The names get what the readings leave them, up to 300; the history the rest.
  const int width = view_->viewport()->width();
  const QList<int> readings = {SensorModel::Current, SensorModel::Min, SensorModel::Max, SensorModel::Average};
  const auto shown =
      std::count_if(readings.begin(), readings.end(), [this](int c) { return !view_->isColumnHidden(c); });
  const int each = width < 760 ? 92 : 110;
  for (const int column : readings) view_->header()->resizeSection(column, each);
  view_->header()->resizeSection(SensorModel::Name, std::clamp(width - static_cast<int>(shown) * each - 100, 160, 300));
  fitting_ = false;
}

void SensorsPage::updateHiddenToggle() {
  const size_t n = prefs_->settings().hiddenCount();
  showHidden_->setText(tr("Hidden (%1)").arg(n));
  showHidden_->setVisible(n > 0);
  if (n == 0 && showHidden_->isChecked()) showHidden_->setChecked(false);
}

namespace {

// What a menu is about, at its top. A section of Qt's would be an empty line:
// with a style sheet it does not write its text.
void addTitle(QMenu& menu, const std::string& name) {
  auto* title = menu.addAction(QString::fromStdString(name).replace(QLatin1Char('&'), QLatin1String("&&")));
  QFont f = menu.font();
  f.setBold(true);
  title->setFont(f);
  title->setEnabled(false);
  menu.addSeparator();
}

}  // namespace

void SensorsPage::showMenu(const QPoint& pos) {
  const QModelIndex idx = view_->indexAt(pos);
  QMenu menu(this);
  lhw::SensorSettings settings = prefs_->settings();
  auto apply = [this](const lhw::SensorSettings& s) { prefs_->update(s); };
  if (idx.isValid()) {
    const size_t ci = static_cast<size_t>(idx.data(SensorModel::ChipRole).toInt());
    const int si = idx.data(SensorModel::SensorRole).toInt();
    const lhw::Chip& chip = chips_[ci];
    if (si >= 0) {
      const lhw::Sensor& sensor = chip.sensors[static_cast<size_t>(si)];
      lhw::SensorCustom custom = settings.sensor(sensor.id);
      addTitle(menu, settings.sensorName(sensor));
      menu.addAction(tr("Customise…"), this, [this, ci, si] { customise(ci, static_cast<size_t>(si)); });
      menu.addAction(custom.hidden ? tr("Show") : tr("Hide"), this, [=]() mutable {
        custom.hidden = !custom.hidden;
        settings.setSensor(sensor.id, custom);
        apply(settings);
      });
      auto* up = menu.addAction(tr("Move up"), this, [=]() mutable {
        if (settings.moveSensor(chip, sensor.id, -1)) apply(settings);
      });
      auto* down = menu.addAction(tr("Move down"), this, [=]() mutable {
        if (settings.moveSensor(chip, sensor.id, +1)) apply(settings);
      });
      const auto order = settings.sensorIndexes(chip);
      up->setEnabled(!order.empty() && order.front() != static_cast<size_t>(si));
      down->setEnabled(!order.empty() && order.back() != static_cast<size_t>(si));
      auto* reset = menu.addAction(tr("Reset"), this, [=]() mutable {
        settings.setSensor(sensor.id, lhw::SensorCustom{});
        apply(settings);
      });
      reset->setEnabled(!custom.isDefault());
    } else {
      lhw::ChipCustom custom = settings.chip(chip.id);
      addTitle(menu, settings.chipName(chip));
      menu.addAction(tr("Rename…"), this, [this, ci] { renameChip(ci); });
      menu.addAction(custom.hidden ? tr("Show the whole chip") : tr("Hide the whole chip"), this, [=]() mutable {
        custom.hidden = !custom.hidden;
        settings.setChip(chip.id, custom);
        apply(settings);
      });
      auto* up = menu.addAction(tr("Move up"), this, [=]() mutable {
        if (settings.moveChip(chips_, chip.id, -1)) apply(settings);
      });
      auto* down = menu.addAction(tr("Move down"), this, [=]() mutable {
        if (settings.moveChip(chips_, chip.id, +1)) apply(settings);
      });
      const auto order = settings.chipIndexes(chips_);
      up->setEnabled(!order.empty() && order.front() != ci);
      down->setEnabled(!order.empty() && order.back() != ci);
      const bool customised = !custom.isDefault() || settings.sensorOrder.count(chip.id) > 0;
      auto* reset = menu.addAction(tr("Reset name and order"), this, [=]() mutable {
        settings.setChip(chip.id, lhw::ChipCustom{});
        settings.sensorOrder.erase(chip.id);
        apply(settings);
      });
      reset->setEnabled(customised);
    }
    menu.addSeparator();
  }
  auto* all = menu.addAction(tr("Reset every customisation…"), this, [this] {
    if (QMessageBox::question(this, tr("Reset every customisation"),
                              tr("Every sensor and chip gets back its detected name, order, value and visibility. "
                                 "The temperature unit stays as it is.")) == QMessageBox::Yes)
      prefs_->resetAll();
  });
  all->setEnabled(!prefs_->settings().empty());
  menu.exec(view_->viewport()->mapToGlobal(pos));
}

void SensorsPage::customise(size_t ci, size_t si) {
  if (ci >= chips_.size() || si >= chips_[ci].sensors.size()) return;
  // Copies: a device may be plugged in while the dialog is open.
  const lhw::Chip chip = chips_[ci];
  const lhw::Sensor& sensor = chip.sensors[si];
  int flat = static_cast<int>(si);
  for (size_t i = 0; i < ci; i++) flat += static_cast<int>(chips_[i].sensors.size());
  SensorDialog dialog(chip, sensor, prefs_->settings().sensor(sensor.id), flat < raw_.size() ? raw_[flat] : qQNaN(),
                      this);
  if (dialog.exec() != QDialog::Accepted) return;
  lhw::SensorSettings settings = prefs_->settings();
  settings.setSensor(sensor.id, dialog.result());
  prefs_->update(settings);
}

bool SensorsPage::customiseSensor(const QString& id) {
  for (size_t ci = 0; ci < chips_.size(); ci++) {
    for (size_t si = 0; si < chips_[ci].sensors.size(); si++) {
      if (QString::fromStdString(chips_[ci].sensors[si].id) == id) {
        customise(ci, si);
        return true;
      }
    }
  }
  return false;
}

void SensorsPage::renameChip(size_t ci) {
  const lhw::Chip chip = chips_[ci];  // a copy, as above
  lhw::SensorSettings settings = prefs_->settings();
  lhw::ChipCustom custom = settings.chip(chip.id);
  bool ok = false;
  const QString name =
      QInputDialog::getText(
          this, tr("Rename chip"),
          tr("Name for %1 (empty for the detected name):").arg(QString::fromStdString(chip.displayName)),
          QLineEdit::Normal, QString::fromStdString(settings.chipName(chip)), &ok)
          .trimmed();
  if (!ok) return;
  custom.name = name == QString::fromStdString(chip.displayName) ? std::string() : name.toStdString();
  settings.setChip(chip.id, custom);
  prefs_->update(settings);
}

void SensorsPage::setExpert(bool expert) {
  showUnused_->setVisible(expert);
  if (!expert) showUnused_->setChecked(false);
  view_->setColumnHidden(SensorModel::Average, !expert);
  fitColumns();
  filter_->setEssentialOnly(!expert);
  expandAll();
}

void SensorsPage::expandAll() {
  view_->expandAll();
  updateCount();
}

void SensorsPage::chipsAdded() {
  // The rows are made again: the chips the user closed stay closed, the view
  // stays where it was.
  QSet<int> closed;
  for (int i = 0; i < filter_->rowCount(); i++) {
    const QModelIndex row = filter_->index(i, 0);
    if (!view_->isExpanded(row)) closed.insert(row.data(SensorModel::ChipRole).toInt());
  }
  const int scroll = view_->verticalScrollBar()->value();
  model_->chipsAdded();
  view_->expandAll();
  for (int i = 0; i < filter_->rowCount(); i++) {
    const QModelIndex row = filter_->index(i, 0);
    if (closed.contains(row.data(SensorModel::ChipRole).toInt())) view_->collapse(row);
  }
  view_->verticalScrollBar()->setValue(scroll);
  updateCount();
}

void SensorsPage::updateCount() {
  const int n = visibleSensorCount();
  count_->setText(n == 1 ? tr("1 sensor") : tr("%1 sensors").arg(n));
}

int SensorsPage::visibleSensorCount() const {
  int n = 0;
  for (int i = 0; i < filter_->rowCount(); i++) n += filter_->rowCount(filter_->index(i, 0));
  return n;
}

void SensorsPage::onSnapshot(const Snapshot& s) {
  raw_ = s.rawSensors;
  model_->update(s);
}

void SensorsPage::setSuggestions(int count) {
  const auto& c = theme::colors();
  if (count > 0) {
    missing_->setText(count == 1 ? tr("A fix for missing sensors") : tr("%1 fixes for missing sensors").arg(count));
    missing_->setStyleSheet(QStringLiteral("color: %1; font-weight: 600;").arg(c.warn.name()));
  } else {
    missing_->setText(tr("Missing a sensor?"));
    missing_->setStyleSheet(QStringLiteral("color: %1;").arg(c.muted.name()));
  }
}
