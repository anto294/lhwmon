#include "AlertsPage.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDateTime>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QSpinBox>
#include <QTimer>
#include <QTreeWidget>
#include <QVBoxLayout>
#include <cmath>

#include "Channels.h"
#include "Format.h"
#include "Icons.h"
#include "Smart.h"
#include "Theme.h"
#include "Widgets.h"

namespace {

// How a channel's values are typed in: °C or °F for temperatures, MiB/s for
// traffic, the channel's unit otherwise.
struct Entry {
  double scale = 1, offset = 0;
  QString suffix;
  int decimals = 1;
  double max = 1e6;
};

Entry entryFor(const Channel& ch) {
  Entry e;
  if (ch.unit == QLatin1String("temp")) {
    if (fmt::temperatureUnit() == lhw::TemperatureUnit::Fahrenheit) {
      e.scale = 1.8;
      e.offset = 32;
    }
    e.suffix = QStringLiteral(" ") + fmt::temperatureSymbol();
    e.max = 400;
  } else if (ch.unit == QLatin1String("B/s")) {
    e.scale = 1.0 / (1024 * 1024);
    e.suffix = QStringLiteral(" MiB/s");
    e.decimals = 2;
  } else if (!ch.unit.isEmpty()) {
    e.suffix = QStringLiteral(" ") + ch.unit;
    e.decimals = std::clamp(ch.decimals, 0, 3);
  } else {
    e.max = 1e12;  // a sensor that is not there: nobody knows its unit
  }
  return e;
}

constexpr double kWarned = static_cast<double>(lhw::DriveHealth::Level::Warning);

// Where to start from when nothing is known of what is wanted: nearly full, or
// how it is now.
double usual(const Channel& ch, double now) {
  if (ch.unit == QLatin1String("%")) return 90;
  return std::isfinite(now) ? now : 0;
}

// In the list of sensors, the one of an alert whose device is not there.
constexpr int kNotThere = -1;

QLabel* faint(const QString& text) {
  auto* l = new QLabel(text);
  l->setWordWrap(true);
  l->setStyleSheet(QStringLiteral("color: %1;").arg(theme::colors().faint.name()));
  return l;
}

}  // namespace

// ---- AlertDialog ------------------------------------------------------------

AlertDialog::AlertDialog(AlertManager* manager, ChannelCatalog* catalog, const Alert& alert, bool expert,
                         QWidget* parent)
    : QDialog(parent), manager_(manager), catalog_(catalog), alert_(alert) {
  const auto& c = theme::colors();
  setWindowTitle(tr("Alert"));
  setMinimumWidth(500);
  auto* v = new QVBoxLayout(this);
  v->setSpacing(12);
  auto* g = new QGridLayout;
  g->setHorizontalSpacing(12);
  g->setVerticalSpacing(10);
  g->setColumnStretch(1, 1);
  int row = 0;
  auto addRow = [&](const QString& label, QWidget* field, bool show = true) {
    auto* l = new QLabel(label);
    l->setStyleSheet(QStringLiteral("color: %1;").arg(c.muted.name()));
    g->addWidget(l, row, 0);
    g->addWidget(field, row, 1);
    l->setVisible(show);
    field->setVisible(show);
    row++;
  };

  channel_ = new QComboBox;
  channel_->setMaxVisibleItems(20);
  const auto& all = catalog_->channels();
  // Of a device that is not plugged in: it keeps its place until the user
  // chooses another.
  const QString id = QString::fromStdString(alert.rule.channel);
  if (!id.isEmpty() && catalog_->indexOf(id) < 0) channel_->addItem(id, kNotThere);
  for (size_t i = 0; i < all.size(); i++) {
    const Channel& ch = all[i];
    const bool current = ch.id == id;
    if (!current && !ch.offered(true)) continue;
    channel_->addItem(icons::icon(ch.icon, c.muted), QStringLiteral("%1 · %2").arg(ch.group, ch.name),
                      static_cast<int>(i));
    if (current) channel_->setCurrentIndex(channel_->count() - 1);
  }
  addRow(tr("Sensor"), channel_);
  now_ = faint({});
  g->addWidget(now_, row++, 1);

  auto* when = new QWidget;
  auto* wl = new QHBoxLayout(when);
  wl->setContentsMargins(0, 0, 0, 0);
  condition_ = new QComboBox;
  threshold_ = new QDoubleSpinBox;
  wl->addWidget(condition_);
  wl->addWidget(threshold_, 1);
  addRow(tr("When it"), when);

  duration_ = new QSpinBox;
  duration_->setRange(0, 3600);
  duration_->setSuffix(tr(" s"));
  duration_->setSpecialValueText(tr("at once"));
  duration_->setValue(static_cast<int>(std::lround(alert.rule.duration)));
  duration_->setToolTip(tr("How long the reading must stay past the threshold: short spikes are ignored"));
  addRow(tr("For at least"), duration_);

  hysteresis_ = new QDoubleSpinBox;
  hysteresis_->setToolTip(
      tr("The alert ends only once the reading is this far back from the threshold, so a value hovering around "
         "it does not raise the alert again and again"));
  addRow(tr("Ends when back by"), hysteresis_, expert);
  cooldown_ = new QSpinBox;
  cooldown_->setRange(0, 1440);
  cooldown_->setSuffix(tr(" min"));
  cooldown_->setSpecialValueText(tr("none"));
  cooldown_->setValue(static_cast<int>(std::lround(alert.rule.cooldown / 60)));
  cooldown_->setToolTip(tr("After the actions ran, wait this long before running them again for this alert"));
  addRow(tr("Quiet time"), cooldown_, expert);
  v->addLayout(g);

  auto* actions = new QLabel(tr("Then"));
  QFont bold = actions->font();
  bold.setBold(true);
  actions->setFont(bold);
  v->addWidget(actions);
  notify_ = new QCheckBox(tr("Show a desktop notification"));
  notify_->setChecked(alert.notify);
  sound_ = new QCheckBox(tr("Play the warning sound"));
  sound_->setChecked(alert.sound);
  runCommand_ = new QCheckBox(tr("Run a command"));
  runCommand_->setChecked(!alert.command.isEmpty());
  command_ = new QLineEdit(alert.command);
  command_->setPlaceholderText(QStringLiteral("notify-send \"$LHWMON_ALERT\" \"$LHWMON_VALUE $LHWMON_UNIT\""));
  command_->setToolTip(
      tr("Run through /bin/sh as your user. It gets LHWMON_EVENT (raised or cleared), LHWMON_ALERT, LHWMON_SENSOR, "
         "LHWMON_SENSOR_ID, LHWMON_VALUE, LHWMON_THRESHOLD and LHWMON_UNIT in its environment."));
  command_->setEnabled(runCommand_->isChecked());
  cleared_ = new QCheckBox(tr("Also when the alert ends"));
  cleared_->setChecked(alert.whenCleared);
  cleared_->setToolTip(tr("Notify, and run the command, when the reading is back to normal too"));
  for (QWidget* w : {static_cast<QWidget*>(notify_), static_cast<QWidget*>(sound_), static_cast<QWidget*>(runCommand_),
                     static_cast<QWidget*>(command_), static_cast<QWidget*>(cleared_)})
    v->addWidget(w);

  summary_ = new QLabel;
  summary_->setWordWrap(true);
  summary_->setStyleSheet(QStringLiteral("color: %1; padding: 8px 10px; background: %2; border-radius: 8px;")
                              .arg(c.text.name(), c.surface.name()));
  v->addWidget(summary_);

  auto* buttons = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel);
  auto* test = buttons->addButton(tr("Try it"), QDialogButtonBox::ActionRole);
  test->setToolTip(tr("Run the actions now, as if the alert went off"));
  v->addWidget(buttons);

  connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
  connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
  connect(test, &QPushButton::clicked, this, [this] { manager_->test(this->alert()); });
  connect(runCommand_, &QCheckBox::toggled, command_, &QWidget::setEnabled);
  connect(channel_, qOverload<int>(&QComboBox::currentIndexChanged), this, &AlertDialog::channelChanged);
  connect(condition_, qOverload<int>(&QComboBox::currentIndexChanged), this, &AlertDialog::updateSummary);
  for (auto* spin : {threshold_, hysteresis_})
    connect(spin, qOverload<double>(&QDoubleSpinBox::valueChanged), this, &AlertDialog::updateSummary);
  for (auto* spin : {duration_, cooldown_})
    connect(spin, qOverload<int>(&QSpinBox::valueChanged), this, &AlertDialog::updateSummary);
  for (auto* box : {notify_, sound_, runCommand_, cleared_})
    connect(box, &QCheckBox::toggled, this, &AlertDialog::updateSummary);
  connect(command_, &QLineEdit::textChanged, this, &AlertDialog::updateSummary);

  channelChanged();
  buttons->button(QDialogButtonBox::Save)->setEnabled(channel_->count() > 0);
  nameFields(this);
  keepWhole(this);
}

const Channel& AlertDialog::shown(int index) const {
  static const Channel kNone{};
  return index < 0 ? kNone : catalog_->channels()[static_cast<size_t>(index)];
}

void AlertDialog::channelChanged() {
  const int index = channel_->currentData().toInt();
  if (channel_->count() == 0) return;
  const Channel& ch = shown(index);
  const Entry e = entryFor(ch);
  // Typed values are kept in the channel's own unit; a new channel keeps
  // the numbers only when its unit is the same.
  double threshold = alert_.rule.threshold, hysteresis = alert_.rule.hysteresis;
  const double now = index < 0 ? qQNaN() : catalog_->values()[static_cast<size_t>(index)];
  if (shownUnit_ && index != kNotThere) {
    const Channel& before = shown(*shownUnit_);
    const Entry old = entryFor(before);
    threshold = (threshold_->value() - old.offset) / old.scale;
    hysteresis = hysteresis_->value() / old.scale;
    if (before.unit != ch.unit) {
      threshold = usual(ch, now);
      hysteresis = 0;
    }
  } else if (alert_.rule.channel.empty()) {
    threshold = usual(ch, now);
  }
  shownUnit_ = index;
  for (auto* spin : {threshold_, hysteresis_}) {
    const QSignalBlocker block(spin);
    spin->setDecimals(e.decimals);
    spin->setSuffix(e.suffix);
    spin->setSingleStep(e.decimals > 0 ? 1.0 : 10.0);
    spin->setEnabled(index != kNotThere);
  }
  {
    const QSignalBlocker block(threshold_);
    threshold_->setRange(-e.max, e.max);
    threshold_->setValue(threshold * e.scale + e.offset);
  }
  {
    const QSignalBlocker block(hysteresis_);
    hysteresis_->setRange(0, e.max);
    hysteresis_->setValue(hysteresis * e.scale);
  }
  // How something stands has no number to go past: it gets worse, or a lot.
  if (condition_->count() == 0 || state_ != ch.state) {
    state_ = ch.state;
    const QSignalBlocker block(condition_);
    condition_->clear();
    condition_->addItems(state_ ? QStringList{tr("is no longer good"), tr("is failing")}
                                : QStringList{tr("goes above"), tr("goes below")});
    const bool second = !state_ ? alert_.rule.condition == lhw::AlertCondition::Below
                                : ch.id.toStdString() == alert_.rule.channel && alert_.rule.threshold > kWarned;
    condition_->setCurrentIndex(second ? 1 : 0);
  }
  threshold_->setVisible(!state_);
  hysteresis_->setEnabled(index != kNotThere && !state_);
  now_->setText(index == kNotThere
                    ? tr("This sensor is not on this machine at the moment: its threshold stays as it is.")
                    : tr("Now: %1").arg(channelValueText(ch, now)));
  updateSummary();
}

Alert AlertDialog::alert() const {
  Alert a = alert_;
  if (channel_->count() == 0) return a;
  if (const int index = channel_->currentData().toInt(); index != kNotThere) {
    const Channel& ch = shown(index);
    const Entry e = entryFor(ch);
    a.rule.channel = ch.id.toStdString();
    a.rule.threshold = (threshold_->value() - e.offset) / e.scale;
    a.rule.hysteresis = hysteresis_->value() / e.scale;
  }
  if (state_) {
    a.rule.condition = lhw::AlertCondition::Above;
    a.rule.threshold = condition_->currentIndex() == 0 ? kWarned - 0.5 : kWarned + 0.5;
    a.rule.hysteresis = 0;
  } else {
    a.rule.condition = condition_->currentIndex() == 0 ? lhw::AlertCondition::Above : lhw::AlertCondition::Below;
  }
  a.rule.duration = duration_->value();
  a.rule.cooldown = cooldown_->value() * 60.0;
  a.notify = notify_->isChecked();
  a.sound = sound_->isChecked();
  a.whenCleared = cleared_->isChecked();
  a.command = runCommand_->isChecked() ? command_->text().trimmed() : QString();
  return a;
}

void AlertDialog::updateSummary() {
  if (channel_->count() == 0) {
    summary_->setText(tr("No sensor has a reading yet."));
    return;
  }
  const Alert a = alert();
  QStringList what;
  if (a.notify) what << tr("a notification");
  if (a.sound) what << tr("a sound");
  if (!a.command.isEmpty()) what << tr("the command");
  summary_->setText(what.isEmpty() ? tr("%1: recorded in the list below, nothing else.").arg(manager_->describe(a))
                                   : tr("%1: %2.").arg(manager_->describe(a), what.join(QStringLiteral(", "))));
}

// ---- AlertsPage -------------------------------------------------------------

AlertsPage::AlertsPage(AlertManager* manager, ChannelCatalog* catalog, QWidget* parent)
    : QWidget(parent), manager_(manager), catalog_(catalog) {
  auto* v = new QVBoxLayout(this);
  v->setContentsMargins(0, 0, 0, 0);
  v->setSpacing(16);

  auto* rules = new SectionCard(QStringLiteral("bell"), tr("Alerts"));
  rules->setNote(tr("tick to switch on or off · double-click to edit"));
  list_ = new QTreeWidget;
  list_->setRootIsDecorated(false);
  list_->setHeaderLabels({tr("Alert"), tr("Now"), tr("State"), tr("Then")});
  list_->header()->setStretchLastSection(false);
  list_->header()->setSectionResizeMode(0, QHeaderView::Stretch);
  for (int col = 1; col < 4; col++) list_->header()->setSectionResizeMode(col, QHeaderView::ResizeToContents);
  list_->setMinimumHeight(110);  // in a low window; it grows with it
  rules->body()->addWidget(list_, 1);
  auto* buttons = new QHBoxLayout;
  auto* add = new QPushButton(tr("Add alert…"));
  add->setObjectName(QStringLiteral("Primary"));
  edit_ = new QPushButton(tr("Edit…"));
  remove_ = new QPushButton(tr("Remove"));
  buttons->addWidget(add);
  buttons->addWidget(edit_);
  buttons->addWidget(remove_);
  drives_ = new QPushButton(tr("Watch the drives"));
  drives_->setToolTip(
      tr("Adds an alert for each file system over 90 % and one for each drive whose health gets worse, "
         "which is read with administrator access"));
  buttons->addWidget(drives_);
  buttons->addStretch(1);
  rules->body()->addLayout(buttons);
  auto* open = new WrapLabel(tr("Alerts work while lhwmon is open."));
  open->setStyleSheet(QStringLiteral("color: %1;").arg(theme::colors().faint.name()));
  rules->body()->addWidget(open);
  v->addWidget(rules, 3);

  auto* recent = new SectionCard(QStringLiteral("clock"), tr("Recently"));
  history_ = new QTreeWidget;
  history_->setRootIsDecorated(false);
  history_->setHeaderLabels({tr("Time"), tr("Alert"), tr("Reading")});
  history_->header()->setStretchLastSection(false);
  history_->header()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
  history_->header()->setSectionResizeMode(1, QHeaderView::Stretch);
  history_->header()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
  history_->setSelectionMode(QAbstractItemView::NoSelection);
  history_->setMinimumHeight(80);
  recent->body()->addWidget(history_, 1);
  auto* hb = new QHBoxLayout;
  hb->addStretch(1);
  clearHistory_ = new QPushButton(tr("Clear"));
  hb->addWidget(clearHistory_);
  recent->body()->addLayout(hb);
  v->addWidget(recent, 2);

  for (auto* b : {add, edit_, remove_, drives_, clearHistory_}) b->setCursor(Qt::PointingHandCursor);
  connect(drives_, &QPushButton::clicked, this, [this] {
    for (const Alert& a : manager_->missingForDrives()) manager_->add(a);
  });
  connect(add, &QPushButton::clicked, this, [this] { edit(-1); });
  connect(edit_, &QPushButton::clicked, this, [this] { edit(selected()); });
  connect(remove_, &QPushButton::clicked, this, [this] {
    const int i = selected();
    if (i < 0) return;
    if (QMessageBox::question(this, tr("Remove alert"),
                              tr("Remove the alert \"%1\"?").arg(manager_->describe(manager_->alerts()[i]))) ==
        QMessageBox::Yes)
      manager_->remove(i);
  });
  connect(clearHistory_, &QPushButton::clicked, manager_, &AlertManager::clearHistory);
  connect(list_, &QTreeWidget::itemDoubleClicked, this, [this] { edit(selected()); });
  connect(list_, &QTreeWidget::itemSelectionChanged, this, [this] {
    edit_->setEnabled(selected() >= 0);
    remove_->setEnabled(selected() >= 0);
  });
  connect(list_, &QTreeWidget::itemChanged, this, [this](QTreeWidgetItem* item, int column) {
    if (filling_ || column != 0) return;
    const int i = item->data(0, Qt::UserRole).toInt();
    const bool on = item->checkState(0) == Qt::Checked;
    // The list is filled again: not while it is still busy with this item.
    if (i >= 0) QTimer::singleShot(0, this, [this, i, on] { manager_->setEnabled(i, on); });
  });
  connect(manager_, &AlertManager::alertsChanged, this, &AlertsPage::fillAlerts);
  connect(manager_, &AlertManager::stateChanged, this, [this] {
    updateStates();
    fillHistory();
  });
  connect(catalog_, &ChannelCatalog::namesChanged, this, &AlertsPage::fillAlerts);
  connect(catalog_, &ChannelCatalog::grew, this, &AlertsPage::fillAlerts);  // one may watch what has just come
  connect(catalog_, &ChannelCatalog::appeared, this,
          [this] { drives_->setVisible(!manager_->missingForDrives().isEmpty()); });

  fillAlerts();
  fillHistory();
}

int AlertsPage::selected() const {
  const auto items = list_->selectedItems();
  return items.isEmpty() ? -1 : items.front()->data(0, Qt::UserRole).toInt();
}

void AlertsPage::edit(int index) {
  Alert alert;
  if (index >= 0) {
    alert = manager_->alerts()[index];
  } else {
    // A sensible start: the processor above 90 °C for 10 s.
    if (const int cpu = catalog_->cpuTemperature(); cpu >= 0) {
      alert.rule.channel = catalog_->channels()[static_cast<size_t>(cpu)].id.toStdString();
      alert.rule.threshold = 90;
      alert.rule.hysteresis = 5;
    }
    alert.rule.duration = 10;
    alert.rule.cooldown = 600;
  }
  AlertDialog dialog(manager_, catalog_, alert, expert_, this);
  if (dialog.exec() != QDialog::Accepted) return;
  if (index >= 0)
    manager_->replace(index, dialog.alert());
  else
    manager_->add(dialog.alert());
}

void AlertsPage::fillAlerts() {
  const auto& c = theme::colors();
  const int keep = selected();
  const KeepScroll scroll(list_);
  filling_ = true;
  list_->clear();
  const auto& alerts = manager_->alerts();
  for (int i = 0; i < alerts.size(); i++) {
    const Alert& a = alerts[i];
    auto* item = new QTreeWidgetItem(list_);
    item->setData(0, Qt::UserRole, i);
    item->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsUserCheckable);
    item->setCheckState(0, a.rule.enabled ? Qt::Checked : Qt::Unchecked);
    const Channel* ch = manager_->channel(a);
    item->setText(0, manager_->describe(a));
    item->setToolTip(0, ch ? QStringLiteral("%1 · %2").arg(ch->group, ch->name)
                           : tr("This sensor is not on this machine at the moment."));
    if (ch) item->setIcon(0, icons::icon(ch->icon, c.muted));
    QStringList then;
    if (a.notify) then << tr("notification");
    if (a.sound) then << tr("sound");
    if (!a.command.isEmpty()) then << tr("command");
    item->setText(3, then.isEmpty() ? tr("list only") : then.join(QStringLiteral(", ")));
    if (!a.command.isEmpty()) item->setToolTip(3, a.command);
    if (i == keep) list_->setCurrentItem(item);
  }
  if (alerts.isEmpty()) {
    auto* none = new QTreeWidgetItem(list_, {tr("No alerts yet. Add one, for example the processor above 90 °C.")});
    none->setData(0, Qt::UserRole, -1);
    none->setFlags(Qt::NoItemFlags);
    none->setForeground(0, c.faint);
  }
  filling_ = false;
  edit_->setEnabled(selected() >= 0);
  remove_->setEnabled(selected() >= 0);
  drives_->setVisible(!manager_->missingForDrives().isEmpty());
  updateStates();
}

void AlertsPage::updateStates() {
  const auto& c = theme::colors();
  const double now = catalog_->time();
  for (int r = 0; r < list_->topLevelItemCount(); r++) {
    auto* item = list_->topLevelItem(r);
    const int i = item->data(0, Qt::UserRole).toInt();
    if (i < 0 || i >= manager_->alerts().size()) continue;
    const Alert& a = manager_->alerts()[i];
    const Channel* ch = manager_->channel(a);
    const double v = manager_->value(a);
    item->setText(1, ch ? channelValueText(*ch, v) : QStringLiteral("—"));
    const auto& t = manager_->tracker(i);
    QString state;
    QColor color = c.muted;
    if (!a.rule.enabled) {
      state = tr("Off");
      color = c.faint;
    } else if (!ch || !std::isfinite(v)) {
      state = tr("No reading");
      color = c.faint;
    } else if (t.phase() == lhw::AlertTracker::Phase::Raised) {
      state = tr("ALERT since %1")
                  .arg(QDateTime::fromMSecsSinceEpoch(static_cast<qint64>(t.since() * 1000))
                           .toString(QStringLiteral("HH:mm:ss")));
      color = c.danger;
    } else if (t.phase() == lhw::AlertTracker::Phase::Pending) {
      state = tr("Past the threshold for %1 s").arg(std::max(0.0, now - t.since()), 0, 'f', 0);
      color = c.warn;
    } else {
      state = tr("OK");
      color = c.ok;
    }
    item->setText(2, state);
    item->setToolTip(2, ch && ch->state && !std::isfinite(v)
                            ? tr("The health of a drive is read with administrator access. Some drives do not tell it, "
                                 "like those in many USB enclosures.")
                            : QString());
    item->setForeground(2, color);
    item->setForeground(1, t.phase() == lhw::AlertTracker::Phase::Raised ? c.danger : c.text);
  }
}

void AlertsPage::fillHistory() {
  const auto& c = theme::colors();
  const KeepScroll scroll(history_);
  history_->clear();
  for (const AlertRecord& r : manager_->history()) {
    const QDateTime when = QDateTime::fromMSecsSinceEpoch(r.msecs);
    auto* item = new QTreeWidgetItem(history_);
    item->setText(0, when.date() == QDate::currentDate() ? when.toString(QStringLiteral("HH:mm:ss"))
                                                         : QLocale().toString(when, QLocale::ShortFormat));
    item->setText(1, r.raised ? (r.quiet ? tr("%1 (again within the quiet time: no actions)").arg(r.text) : r.text)
                              : tr("Back to normal: %1").arg(r.text));
    item->setText(2, r.value);
    item->setForeground(1, r.raised ? c.danger : c.ok);
    item->setIcon(1,
                  icons::icon(r.raised ? QStringLiteral("bell") : QStringLiteral("check"), r.raised ? c.danger : c.ok));
  }
  if (manager_->history().isEmpty()) {
    auto* none = new QTreeWidgetItem(history_, {QString(), tr("Nothing yet.")});
    none->setFlags(Qt::NoItemFlags);
    none->setForeground(1, c.faint);
  }
  clearHistory_->setEnabled(!manager_->history().isEmpty());
}

void AlertsPage::onSnapshot() {
  if (isVisible()) updateStates();
}
