#include "PowerPage.h"

#include <QLabel>
#include <QPushButton>
#include <QSet>
#include <QTimer>
#include <QVBoxLayout>
#include <algorithm>
#include <cmath>

#include "ChargeDialog.h"
#include "Format.h"
#include "GraphicsPage.h"
#include "Privileged.h"
#include "Privileges.h"
#include "Sampler.h"
#include "Theme.h"

namespace {

QString q(const std::string& s) { return QString::fromStdString(s); }
bool has(double v) { return std::isfinite(v); }

QLabel* label(const QString& text, const QColor& color) {
  auto* l = new QLabel(text);
  l->setWordWrap(true);
  l->setStyleSheet(QStringLiteral("color: %1;").arg(color.name()));
  return l;
}

QWidget* tabPage(QVBoxLayout** layout) {
  auto* page = new QWidget;
  auto* v = new QVBoxLayout(page);
  v->setContentsMargins(0, 0, 0, 0);
  v->setSpacing(16);
  *layout = v;
  return page;
}

QString watts(double w) { return QStringLiteral("%1 W").arg(fmt::number(w, w < 10 ? 2 : 1)); }
QString wh(double v) { return QStringLiteral("%1 Wh").arg(fmt::number(v, 1)); }
QString volts(double v) { return QStringLiteral("%1 V").arg(fmt::number(v, 2)); }

QColor chargeColor(double percent) {
  const auto& c = theme::colors();
  if (percent < 15) return c.danger;
  if (percent < 30) return c.warn;
  return c.ok;
}

QString joined(const QStringList& list) { return list.join(QStringLiteral(", ")); }

QString seconds(int s) {
  if (s < 0) return PowerPage::tr("Off");
  if (s == 0) return PowerPage::tr("Right away");
  return PowerPage::tr("After %1 s idle").arg(s);
}

QString sleepStateName(const std::string& s) {
  if (s == "freeze") return PowerPage::tr("suspend to idle");
  if (s == "standby") return PowerPage::tr("standby");
  if (s == "mem") return PowerPage::tr("suspend");
  if (s == "disk") return PowerPage::tr("hibernate");
  return q(s);
}

QString aspmName(const std::string& p) {
  if (p == "default") return PowerPage::tr("As the firmware set it");
  if (p == "performance") return PowerPage::tr("Off (performance)");
  if (p == "powersave") return PowerPage::tr("Power saving");
  if (p == "powersupersave") return PowerPage::tr("Maximum power saving");
  return q(p);
}

QString usbTypeName(const std::string& t) {
  if (t == "PD") return QStringLiteral("USB-C Power Delivery");
  if (t == "PD_PPS") return QStringLiteral("USB-C Power Delivery (PPS)");
  if (t == "PD_DRP") return QStringLiteral("USB-C Power Delivery (dual role)");
  if (t == "C") return QStringLiteral("USB-C");
  if (t == "SDP") return PowerPage::tr("USB port");
  if (t == "DCP" || t == "CDP") return PowerPage::tr("USB charger");
  return q(t);
}

QString supplyIcon(const lhw::PowerSupply& p) {
  if (p.isAdapter()) return QStringLiteral("plug");
  return QStringLiteral("battery");
}

}  // namespace

PowerPage::PowerPage(const SystemProfile& profile, Privileges* privileges, QWidget* parent)
    : TabbedPage(parent), profile_(profile), privileges_(privileges), poll_(new QTimer(this)) {
  poll_->setInterval(100);
  connect(poll_, &QTimer::timeout, this, &PowerPage::pollCharge);
  if (privileges_)
    connect(privileges_, &Privileges::stateChanged, this, [this](Privileges::State state) {
      if (!change_) return;
      if (state == Privileges::State::Elevated)
        sendCharge();
      else if (state == Privileges::State::Standard)
        endCharge({});  // not granted, or gone: the window says which
    });
  addTab(QStringLiteral("overview"), tr("Overview"), buildOverview());
  batteriesTab_ = addTab(QStringLiteral("batteries"), tr("Batteries"), buildBatteries());
  settingsTab_ = addTab(QStringLiteral("settings"), tr("Settings"), buildSettings());
  setExpert(false);
}

void PowerPage::setExpert(bool expert) {
  setTabVisible(batteriesTab_, expert);
  setTabVisible(settingsTab_, expert);
}

QString PowerPage::statusText(const std::string& status) {
  if (status == "Charging") return tr("Charging");
  if (status == "Discharging") return tr("Discharging");
  if (status == "Full") return tr("Full");
  if (status == "Not charging") return tr("Plugged in, not charging");
  return {};
}

QString PowerPage::profileName(const std::string& profile) {
  if (profile == "low-power") return tr("Power saver");
  if (profile == "cool") return tr("Cool");
  if (profile == "quiet") return tr("Quiet");
  if (profile == "balanced") return tr("Balanced");
  if (profile == "balanced-performance") return tr("Balanced, favour performance");
  if (profile == "performance") return tr("Performance");
  if (profile == "max-power") return tr("Maximum power");
  if (profile == "custom") return tr("Custom");
  return q(profile);
}

QString PowerPage::energyPreferenceText(const std::string& epp) {
  const QString name = energyPreferenceName(epp);  // some processors have a number
  return name == q(epp) ? name : QStringLiteral("%1 (%2)").arg(name, q(epp));
}

QString PowerPage::energyPreferenceName(const std::string& epp) {
  if (epp == "performance") return tr("Performance");
  if (epp == "balance_performance") return tr("Balanced, favour performance");
  if (epp == "default") return tr("Default");
  if (epp == "balance_power") return tr("Balanced, favour battery");
  if (epp == "power") return tr("Power saving");
  if (epp == "custom") return tr("Custom");
  if (epp == "dynamic") return tr("Dynamic");
  return q(epp);
}

QString PowerPage::sleepModeName(const std::string& mode) {
  if (mode == "s2idle") return tr("Modern standby (s2idle)");
  if (mode == "shallow") return tr("Standby (S1)");
  if (mode == "deep") return tr("Suspend to RAM (S3)");
  return q(mode);
}

QString PowerPage::supplyTitle(const lhw::PowerSupply& p) {
  QString model = q(p.model).simplified();
  if (!model.isEmpty()) {
    const QString maker = q(p.manufacturer).simplified();
    if (p.isPeripheral() && !maker.isEmpty() && !model.startsWith(maker, Qt::CaseInsensitive))
      return maker + QLatin1Char(' ') + model;
    return model;
  }
  if (p.isUps()) return tr("UPS");
  if (p.isAdapter()) return p.type == "USB" ? tr("USB power") : tr("Power adapter");
  return p.isPeripheral() ? tr("Wireless device") : tr("Battery");
}

QString PowerPage::chargeText(const lhw::PowerSupply& p) {
  if (has(p.capacity)) return QStringLiteral("%1 %").arg(fmt::number(p.capacity, 0));
  if (p.capacityLevel == "Full") return tr("Full");
  if (p.capacityLevel == "High") return tr("High");
  if (p.capacityLevel == "Normal") return tr("Normal");
  if (p.capacityLevel == "Low") return tr("Low");
  if (p.capacityLevel == "Critical") return tr("Critical");
  return {};
}

// ---- Overview ------------------------------------------------------------------

QWidget* PowerPage::buildOverview() {
  const auto& c = theme::colors();
  QVBoxLayout* v = nullptr;
  QWidget* page = tabPage(&v);

  tiles_ = new ResponsiveGrid(210, 4);
  source_ = new StatCard(QStringLiteral("plug"), c.accent, tr("Power source"));
  tiles_->addWidget(source_);
  battery_ = new StatCard(QStringLiteral("battery"), c.ok, tr("Battery"));
  batteryMeter_ = new Meter;
  battery_->body()->addWidget(batteryMeter_);
  tiles_->addWidget(battery_);
  cpu_ = new StatCard(QStringLiteral("cpu"), c.blue, tr("Processor"));
  cpu_->setDetail(tr("Package power"));
  tiles_->addWidget(cpu_);
  gpu_ = new StatCard(QStringLiteral("gpu"), c.violet, tr("Graphics"));
  tiles_->addWidget(gpu_);
  tiles_->setItemVisible(battery_, false);
  tiles_->setItemVisible(cpu_, profile_.cpuEnergyMeter);
  tiles_->setItemVisible(gpu_, false);
  v->addWidget(tiles_);

  chartCard_ = new SectionCard(QStringLiteral("pulse"), tr("Power draw"));
  chart_ = new LiveChart;
  chart_->setAutoTop(10);
  chart_->setUnit(QStringLiteral("W"));
  chart_->setFixedHeight(130);
  chart_->addSeries(&cpuW_, c.blue);
  chart_->addSeries(&gpuW_, c.violet);
  chart_->addSeries(&batteryW_, c.ok);
  chartCard_->body()->addWidget(chart_);
  chartNote_ = label({}, c.faint);
  chartCard_->body()->addWidget(chartNote_);
  chartCard_->setVisible(profile_.cpuEnergyMeter);
  v->addWidget(chartCard_);

  supplyGrid_ = new ResponsiveGrid(380, 2);
  supplyGrid_->setVisible(false);
  v->addWidget(supplyGrid_);
  peripherals_ = new LiveInfoCard(QStringLiteral("battery"), tr("Wireless devices"));
  peripherals_->setVisible(false);
  v->addWidget(peripherals_);

  mode_ = new LiveInfoCard(QStringLiteral("gauge"), tr("Power saving"));
  v->addWidget(mode_);
  v->addStretch(1);
  return page;
}

void PowerPage::updateTiles(const Snapshot& s) {
  const auto& c = theme::colors();
  const std::optional<lhw::PowerSupply> battery = lhw::computerBattery(s.supplies);
  const lhw::PowerSupply* ups = nullptr;
  const lhw::PowerSupply* adapter = nullptr;
  bool adapterOnline = false, adapterOut = false;
  for (const auto& p : s.supplies) {
    if (p.isPeripheral()) continue;
    if (p.isUps() && !ups) ups = &p;
    if (p.isAdapter() && p.online == 0) adapterOut = true;
    if (p.isAdapter() && p.online == 1) {
      adapterOnline = true;
      if (!adapter || (!has(adapter->maxPowerW) && has(p.maxPowerW))) adapter = &p;
    }
  }

  // Where the power comes from.
  // Unplugged a moment ago, a battery may not say yet that it discharges.
  const bool onBattery = battery && !adapterOnline && (battery->discharging() || (adapterOut && !battery->charging()));
  const bool onUps = ups && ups->discharging();
  if (onUps) {
    source_->setValue(tr("UPS"));
    source_->setValueColor(c.warn);
    const double left = ups->remainingSeconds();
    source_->setDetail(has(left) ? tr("Mains is out · %1 left").arg(fmt::duration(left)) : tr("Mains is out"));
  } else if (onBattery) {
    source_->setValue(tr("Battery"));
    source_->setValueColor(c.text);
    const double left = battery->remainingSeconds();
    source_->setDetail(has(left) ? tr("%1 left").arg(fmt::duration(left)) : tr("Working out the time left…"));
  } else {
    source_->setValue(tr("Mains"));
    source_->setValueColor(c.text);
    QString detail;
    if (adapter && has(adapter->maxPowerW))
      detail = tr("%1, up to %2")
                   .arg(usbTypeName(adapter->usbType).isEmpty() ? supplyTitle(*adapter) : usbTypeName(adapter->usbType),
                        watts(adapter->maxPowerW));
    else if (ups)
      detail = tr("Through the UPS");
    else if (!battery)
      detail = tr("No battery");
    else
      detail = tr("Power adapter plugged in");
    source_->setDetail(detail);
  }

  // The computer's own battery.
  tiles_->setItemVisible(battery_, battery.has_value());
  if (battery) {
    const double pct = battery->capacity;
    battery_->setValue(has(pct) ? fmt::number(pct, 0) : QStringLiteral("—"),
                       has(pct) ? QStringLiteral("%") : QString());
    battery_->setValueColor(has(pct) && pct < 15 ? c.danger : c.text);
    batteryMeter_->setValue(has(pct) ? pct / 100.0 : 0, chargeColor(has(pct) ? pct : 100));
    // Not every battery says how it is.
    QStringList detail{statusText(battery->status)};
    detail.removeAll(QString());
    if (has(battery->powerW)) detail << watts(battery->powerW);
    if (battery->charging() && has(battery->remainingSeconds()))
      detail << tr("full in %1").arg(fmt::duration(battery->remainingSeconds()));
    battery_->setDetail(detail.join(QStringLiteral(" · ")));
  }

  // Processor package.
  cpuW_.push(s.cpuPowerW);
  if (has(s.cpuPowerW)) {
    cpu_->setValue(fmt::number(s.cpuPowerW, 1), QStringLiteral("W"));
    cpu_->setDetail(tr("Package · max %1").arg(watts(cpuW_.max())));
  } else if (s.cpuPowerLocked) {
    cpu_->setValue(QStringLiteral("—"));
    cpu_->setDetail(tr("Needs administrator access"));
  }

  // Graphics cards that measure their own power.
  double gpuTotal = 0;
  int measured = 0;
  QStringList parts;
  for (size_t i = 0; i < s.gpus.size(); i++) {
    const auto& g = s.gpus[i];
    if (!has(g.power)) continue;
    // Built into an AMD processor: the whole chip's, which is the tile before.
    if (i < profile_.gpuDetails.size() && profile_.gpuDetails[i].chipPower) continue;
    gpuTotal += g.power;
    measured++;
    if (has(g.powerLimit) && g.powerLimit > 0)
      parts << tr("of %1 W limit").arg(fmt::number(g.powerLimit, 0));
    else if (i < profile_.gpus.size())
      parts << GraphicsPage::gpuTitle(profile_.gpus[i]);
  }
  if (measured > 0) gpuPower_ = true;
  tiles_->setItemVisible(gpu_, gpuPower_);
  gpuW_.push(measured > 0 ? gpuTotal : qQNaN());
  if (measured > 0) {
    gpu_->setValue(fmt::number(gpuTotal, 1), QStringLiteral("W"));
    gpu_->setDetail(measured > 1 ? tr("%1 cards").arg(measured) : parts.value(0));
  }

  const double draw = battery && battery->discharging() ? battery->powerW : qQNaN();
  if (has(draw)) batteryPower_ = true;
  batteryW_.push(draw);
  chartCard_->setVisible(profile_.cpuEnergyMeter || gpuPower_ || batteryPower_);
  QStringList legend;
  const auto dot = [](const QColor& color, const QString& text) { return legendText({{text, color}}); };
  if (profile_.cpuEnergyMeter) legend << dot(c.blue, tr("processor"));
  if (gpuPower_) legend << dot(c.violet, tr("graphics"));
  if (batteryPower_) legend << dot(c.ok, tr("battery"));
  chartCard_->setNote(legend.join(QStringLiteral(" &nbsp; ")));
  QStringList notes;
  if (profile_.cpuEnergyMeter || gpuPower_)
    notes << tr(
        "The processor and graphics card measure themselves; the rest of the computer (board, memory, "
        "drives, fans) has no meter, so the total at the wall is higher.");
  if (batteryPower_) notes << tr("The battery line is what the whole computer draws from it.");
  chartNote_->setText(notes.join(QLatin1Char(' ')));
  chart_->update();
}

void PowerPage::fillSummary(LiveInfoCard* card, const lhw::PowerSupply& p) {
  card->clearMarks();
  if (p.isAdapter()) {
    card->setRow(QStringLiteral("online"), tr("State"),
                 p.online == 1 ? tr("Plugged in") : (p.online == 0 ? tr("Not plugged in") : tr("Unknown")));
    if (!p.usbType.empty()) card->setRow(QStringLiteral("type"), tr("Type"), usbTypeName(p.usbType));
    if (has(p.maxPowerW)) card->setRow(QStringLiteral("max"), tr("Can supply"), tr("up to %1").arg(watts(p.maxPowerW)));
    card->hideUnmarked();
    return;
  }
  QStringList charge{chargeText(p)};
  charge.removeAll(QString());
  if (has(p.energyNow) && has(p.energyFull)) charge << tr("%1 of %2").arg(wh(p.energyNow), wh(p.energyFull));
  if (!charge.isEmpty()) card->setRow(QStringLiteral("charge"), tr("Charge"), charge.join(QStringLiteral(" · ")));
  QString status = statusText(p.status);
  if (has(p.powerW) && !status.isEmpty()) status += QStringLiteral(" · ") + watts(p.powerW);
  if (!status.isEmpty()) card->setRow(QStringLiteral("status"), tr("State"), status);
  const double left = p.remainingSeconds();
  if (has(left))
    card->setRow(QStringLiteral("left"), p.charging() ? tr("Full in") : tr("Time left"), fmt::duration(left));
  const double wear = p.wearPercent();
  if (has(wear))
    card->setRow(QStringLiteral("health"), tr("Health"),
                 tr("%1 % of its original capacity").arg(fmt::number(100 - wear, 0)),
                 tr("Holds %1 when full, %2 when new").arg(wh(p.energyFull), wh(p.energyDesign)));
  if (p.cycles > 0) card->setRow(QStringLiteral("cycles"), tr("Charge cycles"), QString::number(p.cycles));
  if (p.chargeTypes.options.size() > 1 && !p.chargeTypes.selected.empty())
    card->setRow(QStringLiteral("profile"), tr("Charging profile"), ChargeDialog::typeName(p.chargeTypes.selected));
  if (p.chargeLimited()) {
    const QString limit = p.chargeStart > 0 ? tr("charges from %1 % to %2 %").arg(p.chargeStart).arg(p.chargeEnd)
                                            : tr("stops at %1 %").arg(p.chargeEnd);
    card->setRow(QStringLiteral("limit"), tr("Charge limit"), limit,
                 tr("Keeps the battery below full to slow its wear"));
  }
  card->hideUnmarked();
}

void PowerPage::addChargeButton(LiveInfoCard* card, const QString& battery) {
  Settable& s = settable_[battery];
  s.note = label({}, theme::colors().muted);
  s.note->setVisible(false);
  card->body()->addWidget(s.note);
  s.button = new QPushButton(tr("Charge limit…"));
  s.button->setCursor(Qt::PointingHandCursor);
  connect(s.button, &QPushButton::clicked, this, [this, battery] { askForCharge(battery); });
  card->body()->addWidget(s.button, 0, Qt::AlignLeft);
}

void PowerPage::askForCharge(const QString& battery) {
  const lhw::PowerSupply now = settable_[battery].now;  // a copy: readings go on while the dialog is open
  ChargeDialog dialog(now, privileges_->state() == Privileges::State::Elevated, this);
  if (dialog.exec() == QDialog::Accepted) setCharge(battery, dialog.plan());
}

void PowerPage::setCharge(const QString& battery, const lhw::ChargePlan& plan) {
  if (change_ || !privileges_ || !settable_.contains(battery)) return;
  change_ = Change{battery, plan, std::nullopt, {}};
  settable_[battery].button->setEnabled(false);
  settable_[battery].note->setVisible(false);
  if (privileges_->state() == Privileges::State::Elevated) {
    sendCharge();
    return;
  }
  privileges_->unlock();
  // Nothing to ask with (no polkit, no helper): the window says so.
  if (privileges_->state() == Privileges::State::Standard) endCharge({});
}

void PowerPage::sendCharge() {
  if (!change_ || change_->job) return;
  std::string error;
  change_->job = privileges_->client()->submit(
      "charge " + change_->battery.toStdString() + " " + lhw::formatChargePlan(change_->plan), &error);
  if (!change_->job) {
    endCharge(tr("The helper refused: %1").arg(q(error)));
    return;
  }
  change_->since.start();
  poll_->start();
}

void PowerPage::pollCharge() {
  if (!change_ || !change_->job) return;
  const auto answer = privileges_->client()->poll(*change_->job);
  if (!answer.done) {
    if (change_->since.elapsed() > 30000) endCharge(tr("The laptop does not answer."));
    return;
  }
  if (!answer.payload) {
    const bool limits = change_->plan.end >= 0;
    endCharge(
        tr("The laptop did not take it (%1).").arg(q(answer.error)) +
        (limits ? QStringLiteral(" ") + tr("Some take only certain limits, such as 80 or 100\u00a0%.") : QString()));
    return;
  }
  // The limits themselves are among the rows from the next reading on; what
  // needs saying is that they are not those asked for.
  const auto made = lhw::parseChargePlan(*answer.payload);
  const bool other = made && change_->plan.end >= 0 && made->end != change_->plan.end;
  endCharge(other ? tr("The laptop has limits of its own: it now stops at %1 %.").arg(made->end) : QString());
}

void PowerPage::endCharge(const QString& note) {
  poll_->stop();
  if (!change_) return;
  Settable& s = settable_[change_->battery];
  change_.reset();
  s.button->setEnabled(true);
  s.note->setText(note);
  s.note->setVisible(!note.isEmpty());
}

void PowerPage::updateSupplyCards(const Snapshot& s) {
  QSet<QString> seen;
  bool anySystem = false;
  peripherals_->clearMarks();
  bool anyPeripheral = false;
  for (const auto& p : s.supplies) {
    const QString name = q(p.name);
    seen.insert(name);
    LiveInfoCard*& detail = detailCards_[name];
    if (!detail) {
      detail = new LiveInfoCard(supplyIcon(p), p.isBattery() && !p.isPeripheral() ? tr("Battery") : supplyTitle(p));
      detailGrid_->addWidget(detail);
    }
    detailGrid_->setItemVisible(detail, true);
    fillDetails(detail, p);

    if (p.isPeripheral()) {
      anyPeripheral = true;
      QString value = chargeText(p);
      const QString status = p.charging() ? tr("charging") : (p.status == "Full" ? tr("full") : QString());
      if (!status.isEmpty()) value += value.isEmpty() ? status : QStringLiteral(" · ") + status;
      if (has(p.capacity) && p.capacity < 15)
        peripherals_->setRichRow(name, supplyTitle(p),
                                 QStringLiteral("<span style='color:%1'>%2</span>")
                                     .arg(theme::colors().danger.name(), value.toHtmlEscaped()));
      else
        peripherals_->setRow(name, supplyTitle(p), value.isEmpty() ? tr("Connected") : value);
      continue;
    }
    LiveInfoCard*& card = supplyCards_[name];
    if (!card) {
      card = new LiveInfoCard(supplyIcon(p), p.isBattery() ? tr("Battery") : supplyTitle(p));
      if (p.isBattery()) card->setNote(q(p.model).toHtmlEscaped());
      supplyGrid_->addWidget(card);
    }
    // The power source tile already says when no adapter is plugged in.
    const bool shown = !p.isAdapter() || p.online == 1;
    supplyGrid_->setItemVisible(card, shown);
    if (shown) anySystem = true;
    fillSummary(card, p);
    if (p.chargeSettable() && privileges_ && Privileges::available()) {
      if (!settable_.contains(name)) addChargeButton(card, name);
      settable_[name].now = p;
    }
  }
  peripherals_->hideUnmarked();
  peripherals_->setVisible(anyPeripheral);
  for (auto it = supplyCards_.begin(); it != supplyCards_.end(); ++it)
    if (!seen.contains(it.key())) supplyGrid_->setItemVisible(it.value(), false);
  for (auto it = detailCards_.begin(); it != detailCards_.end(); ++it)
    if (!seen.contains(it.key())) detailGrid_->setItemVisible(it.value(), false);
  supplyGrid_->setVisible(anySystem);
  noSupplies_->setVisible(s.supplies.empty());
}

// ---- Batteries -----------------------------------------------------------------

QWidget* PowerPage::buildBatteries() {
  const auto& c = theme::colors();
  QVBoxLayout* v = nullptr;
  QWidget* page = tabPage(&v);
  detailGrid_ = new ResponsiveGrid(380, 2);
  v->addWidget(detailGrid_);
  noSupplies_ = label(tr("The kernel reports no batteries, power adapters or UPS units: this is normal on a desktop "
                         "computer. A UPS connected over USB is usually run by its own service (such as NUT or "
                         "apcupsd) and does not show here."),
                      c.muted);
  v->addWidget(noSupplies_);
  v->addStretch(1);
  return page;
}

void PowerPage::fillDetails(LiveInfoCard* card, const lhw::PowerSupply& p) {
  card->clearMarks();
  const auto row = [card](const char* key, const QString& field, const QString& value, const QString& tip = {}) {
    if (!value.trimmed().isEmpty()) card->setRow(QLatin1String(key), field, value, tip);
  };
  QString type;
  if (p.isBattery())
    type = p.isPeripheral() ? tr("Battery of a wireless device") : tr("Battery");
  else if (p.isUps())
    type = tr("UPS");
  else if (p.type == "Mains")
    type = tr("Power adapter");
  else if (p.type == "USB")
    type = tr("USB power");
  else if (p.type == "Wireless")
    type = tr("Wireless charger");
  else
    type = q(p.type);
  row("type", tr("Type"), type);
  row("name", tr("Kernel name"), q(p.name));
  row("maker", tr("Maker"), q(p.manufacturer));
  row("model", tr("Model"), q(p.model));
  row("serial", tr("Serial number"), q(p.serial));
  row("tech", tr("Chemistry"), q(p.technology));
  if (p.isAdapter()) {
    row("online", tr("State"), p.online == 1 ? tr("Plugged in") : (p.online == 0 ? tr("Not plugged in") : QString()));
    row("usb", tr("Connection"), usbTypeName(p.usbType));
    if (has(p.maxPowerW)) row("max", tr("Can supply"), tr("up to %1").arg(watts(p.maxPowerW)));
    if (has(p.voltage)) row("volt", tr("Voltage"), volts(p.voltage));
    card->hideUnmarked();
    return;
  }
  QString status = statusText(p.status);
  if (status.isEmpty() && !p.status.empty() && p.status != "Unknown") status = q(p.status);
  row("status", tr("State"), status);
  row("charge", tr("Charge"), chargeText(p));
  if (has(p.energyNow)) row("now", tr("Energy now"), wh(p.energyNow));
  if (has(p.energyFull)) row("full", tr("Energy when full"), wh(p.energyFull));
  if (has(p.energyDesign)) row("design", tr("Energy when new"), wh(p.energyDesign));
  const double wear = p.wearPercent();
  if (has(wear)) row("wear", tr("Wear"), QStringLiteral("%1 %").arg(fmt::number(wear, 1)));
  if (p.cycles >= 0) row("cycles", tr("Charge cycles"), QString::number(p.cycles));
  if (has(p.powerW)) row("rate", p.charging() ? tr("Charging at") : tr("Drawing"), watts(p.powerW));
  const double left = p.remainingSeconds();
  if (has(left)) row("left", p.charging() ? tr("Full in") : tr("Time left"), fmt::duration(left));
  if (has(p.voltage)) row("volt", tr("Voltage"), volts(p.voltage));
  if (p.voltageDesign > 0) row("vdesign", tr("Rated voltage"), volts(p.voltageDesign));
  if (has(p.temperature)) row("temp", tr("Temperature"), fmt::temperature(p.temperature, 1));
  if (!p.health.empty() && p.health != "Unknown") row("khealth", tr("Condition"), q(p.health));
  if (p.chargeTypes.options.size() > 1 && !p.chargeTypes.selected.empty())
    row("profile", tr("Charging profile"), ChargeDialog::typeName(p.chargeTypes.selected));
  if (!p.offersChargeType("Custom") || p.chargeTypes.selected == "Custom") {
    if (p.chargeStart > 0) row("start", tr("Starts charging below"), QStringLiteral("%1 %").arg(p.chargeStart));
    if (p.chargeEnd > 0) row("end", tr("Stops charging at"), QStringLiteral("%1 %").arg(p.chargeEnd));
  }
  if (!p.chargeBehaviour.empty()) {
    QString b = q(p.chargeBehaviour);
    if (p.chargeBehaviour == "auto")
      b = tr("Normal");
    else if (p.chargeBehaviour == "inhibit-charge")
      b = tr("Held: not charging");
    else if (p.chargeBehaviour == "force-discharge")
      b = tr("Running from the battery even when plugged in");
    row("behaviour", tr("Charging mode"), b);
  }
  card->hideUnmarked();
}

// ---- Settings ------------------------------------------------------------------

QWidget* PowerPage::buildSettings() {
  const auto& c = theme::colors();
  QVBoxLayout* v = nullptr;
  QWidget* page = tabPage(&v);
  settingsGrid_ = new ResponsiveGrid(380, 2);
  processor_ = new LiveInfoCard(QStringLiteral("cpu"), tr("Processor"));
  firmware_ = new LiveInfoCard(QStringLiteral("board"), tr("Firmware power mode"));
  sleep_ = new LiveInfoCard(QStringLiteral("clock"), tr("Sleep"));
  devices_ = new LiveInfoCard(QStringLiteral("plug"), tr("Device power saving"));
  for (auto* card : {processor_, firmware_, sleep_, devices_}) settingsGrid_->addWidget(card);
  v->addWidget(settingsGrid_);
  v->addWidget(label(tr("These are set by the system (a power profile service, TLP, the kernel command line); "
                        "lhwmon only shows them."),
                     c.faint));
  v->addStretch(1);
  return page;
}

void PowerPage::updateSettings(const lhw::PowerSettings& p) {
  const lhw::CpuPower& cpu = p.cpu;
  const auto list = [](const std::vector<std::string>& items, QString (*name)(const std::string&)) {
    QStringList out;
    for (const auto& i : items) out << (name ? name(i) : q(i));
    return name ? out.join(QStringLiteral(" · ")) : joined(out);  // some names have a comma
  };

  // Overview summary.
  mode_->clearMarks();
  if (!p.platformProfile.selected.empty())
    mode_->setRow(QStringLiteral("profile"), tr("Power mode"), profileName(p.platformProfile.selected));
  if (!cpu.epp.empty())
    mode_->setRow(QStringLiteral("epp"), tr("Processor"), energyPreferenceName(cpu.epp));
  else if (!cpu.governor.empty())
    mode_->setRow(QStringLiteral("epp"), tr("Processor"), tr("%1 governor").arg(q(cpu.governor)));
  if (cpu.boost)
    mode_->setRow(QStringLiteral("boost"), tr("Boost"), *cpu.boost ? tr("On") : tr("Off"),
                  tr("Clocks above the base speed when there is headroom"));
  if (!p.sleepMode.selected.empty())
    mode_->setRow(QStringLiteral("sleep"), tr("Sleep"), sleepModeName(p.sleepMode.selected));
  mode_->hideUnmarked();
  mode_->setVisible(!mode_->isEmpty());

  processor_->clearMarks();
  if (!cpu.driver.empty()) {
    QString drv = q(cpu.driver);
    if (!cpu.driverMode.empty()) drv += QStringLiteral(" (%1)").arg(tr("%1 mode").arg(q(cpu.driverMode)));
    processor_->setRow(QStringLiteral("driver"), tr("Frequency driver"), drv);
  }
  if (!cpu.governor.empty()) {
    QString gov = q(cpu.governor);
    if (cpu.governors.size() > 1) gov += QStringLiteral(" · ") + tr("available: %1").arg(list(cpu.governors, nullptr));
    processor_->setRow(QStringLiteral("gov"), tr("Governor"), gov);
  }
  if (!cpu.epp.empty())
    processor_->setRow(QStringLiteral("epp"), tr("Energy preference"), energyPreferenceText(cpu.epp),
                       tr("What the processor favours when it picks its own clocks"));
  if (cpu.epps.size() > 1)
    processor_->setRow(QStringLiteral("epps"), tr("Choices"), list(cpu.epps, &PowerPage::energyPreferenceName));
  if (cpu.boost) processor_->setRow(QStringLiteral("boost"), tr("Boost"), *cpu.boost ? tr("On") : tr("Off"));
  processor_->hideUnmarked();
  settingsGrid_->setItemVisible(processor_, !processor_->isEmpty());  // a virtual machine has none of it

  firmware_->clearMarks();
  if (!p.platformProfile.selected.empty()) {
    firmware_->setRow(QStringLiteral("now"), tr("Power mode"), profileName(p.platformProfile.selected),
                      tr("The firmware's own fan and power limits for the whole machine"));
    if (!p.platformProfile.options.empty())
      firmware_->setRow(QStringLiteral("choices"), tr("Choices"),
                        list(p.platformProfile.options, &PowerPage::profileName));
  } else {
    firmware_->setRow(QStringLiteral("none"), tr("Power mode"), tr("Not offered by this computer"),
                      tr("Common on laptops; most desktop boards set their limits in the firmware setup"));
  }
  firmware_->hideUnmarked();

  sleep_->clearMarks();
  if (!p.sleepMode.selected.empty()) {
    sleep_->setRow(QStringLiteral("mode"), tr("Sleep mode"), sleepModeName(p.sleepMode.selected),
                   p.sleepMode.selected == "s2idle"
                       ? tr("The processor idles with the screen off; wakes fast, draws more than S3")
                       : tr("Everything but the memory is switched off; draws the least"));
    if (p.sleepMode.options.size() > 1)
      sleep_->setRow(QStringLiteral("modes"), tr("Choices"), list(p.sleepMode.options, &PowerPage::sleepModeName));
  }
  if (!p.sleepStates.empty())
    sleep_->setRow(QStringLiteral("states"), tr("Supported"), list(p.sleepStates, &sleepStateName));
  QString hib;
  if (p.hibernateMode.selected == "disabled" || p.hibernateMode.options.empty())
    hib = tr("Not available");
  else if (!p.hibernateResume)
    hib = tr("No resume device set: the system could not come back from it");
  else
    hib = tr("Ready (%1)").arg(q(p.hibernateMode.selected));
  sleep_->setRow(QStringLiteral("hibernate"), tr("Hibernation"), hib,
                 p.hibernateMode.selected == "disabled"
                     ? tr("Turned off by the kernel, often because Secure Boot locks it down")
                     : QString());
  sleep_->hideUnmarked();

  devices_->clearMarks();
  if (!p.aspmPolicy.selected.empty())
    devices_->setRow(QStringLiteral("aspm"), tr("PCIe links"), aspmName(p.aspmPolicy.selected),
                     tr("Lets idle PCIe links drop into low-power states"));
  if (p.usbAutosuspend) devices_->setRow(QStringLiteral("usb"), tr("USB devices"), seconds(*p.usbAutosuspend));
  if (p.audioPowerSave)
    devices_->setRow(QStringLiteral("audio"), tr("Sound card"),
                     seconds(*p.audioPowerSave > 0 ? *p.audioPowerSave : -1));
  devices_->hideUnmarked();
  settingsGrid_->setItemVisible(devices_, !devices_->isEmpty());
}

void PowerPage::onSnapshot(const Snapshot& s) {
  updateTiles(s);
  updateSupplyCards(s);
  updateSettings(s.power);
}
