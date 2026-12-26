#include "DiagnosticsPage.h"

#include <QApplication>
#include <QClipboard>
#include <QFontDatabase>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QStringList>
#include <QTimer>
#include <QVBoxLayout>

#include "Icons.h"
#include "Privileges.h"
#include "Theme.h"
#include "Widgets.h"

namespace {

QString q(const std::string& s) { return QString::fromStdString(s); }

QLabel* wrapped(const QString& text, const QColor& color) {
  auto* l = new QLabel(text);
  l->setWordWrap(true);
  l->setTextFormat(Qt::PlainText);
  l->setStyleSheet(QStringLiteral("color: %1;").arg(color.name()));
  return l;
}

QString iconOf(lhw::DiagArea area) {
  switch (area) {
    case lhw::DiagArea::CpuTemperature:
      return QStringLiteral("cpu");
    case lhw::DiagArea::Motherboard:
      return QStringLiteral("board");
    case lhw::DiagArea::Drives:
      return QStringLiteral("disk");
    case lhw::DiagArea::CpuPower:
      return QStringLiteral("bolt");
    case lhw::DiagArea::AmdFan:
      return QStringLiteral("fan");
    case lhw::DiagArea::Nvidia:
      break;
  }
  return QStringLiteral("gpu");
}

// A shell line to copy: monospace, selectable, with a Copy button.
QWidget* commandRow(const QString& command) {
  const auto& c = theme::colors();
  auto* row = new QFrame;
  row->setObjectName(QStringLiteral("CommandRow"));
  row->setStyleSheet(QStringLiteral("#CommandRow { background: %1; border: 1px solid %2; border-radius: 8px; }")
                         .arg(c.window.name(), c.border.name()));
  auto* h = new QHBoxLayout(row);
  h->setContentsMargins(12, 6, 6, 6);
  h->setSpacing(8);
  auto* text = new QLabel(command);
  text->setTextFormat(Qt::PlainText);
  text->setTextInteractionFlags(Qt::TextSelectableByMouse);
  text->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
  text->setStyleSheet(QStringLiteral("color: %1;").arg(c.text.name()));
  h->addWidget(text, 1);
  auto* copy = new QPushButton(DiagnosticsPage::tr("Copy"));
  copy->setCursor(Qt::PointingHandCursor);
  QObject::connect(copy, &QPushButton::clicked, copy, [copy, command] {
    QApplication::clipboard()->setText(command);
    copy->setText(DiagnosticsPage::tr("Copied"));
    QTimer::singleShot(1500, copy, [copy] { copy->setText(DiagnosticsPage::tr("Copy")); });
  });
  h->addWidget(copy);
  return row;
}

}  // namespace

DiagnosticsPage::DiagnosticsPage(lhw::SysFs fs, lhw::Nvml::Status nvml, Privileges* privileges, QWidget* parent)
    : QWidget(parent), fs_(std::move(fs)), nvml_(nvml), privileges_(privileges) {
  const auto& c = theme::colors();
  auto* v = new QVBoxLayout(this);
  v->setContentsMargins(0, 0, 0, 0);
  v->setSpacing(16);

  auto* top = new Card;
  auto* th = new QHBoxLayout(top);
  th->setContentsMargins(18, 16, 18, 16);
  th->setSpacing(14);
  auto* texts = new QVBoxLayout;
  texts->setSpacing(4);
  headline_ = new QLabel;
  headline_->setStyleSheet(QStringLiteral("font-weight: 700; font-size: 13pt;"));
  summary_ = wrapped({}, c.muted);
  texts->addWidget(headline_);
  texts->addWidget(summary_);
  th->addLayout(texts, 1);
  again_ = new QPushButton(tr("Check again"));
  again_->setCursor(Qt::PointingHandCursor);
  again_->setToolTip(tr("Runs every check again, for example after loading a driver"));
  connect(again_, &QPushButton::clicked, this, &DiagnosticsPage::refresh);
  th->addWidget(again_, 0, Qt::AlignVCenter);
  v->addWidget(top);

  cards_ = new QVBoxLayout;
  cards_->setSpacing(16);
  v->addLayout(cards_);
  v->addStretch(1);

  // Administrator access changes what the energy counters need.
  if (privileges_) connect(privileges_, &Privileges::stateChanged, this, &DiagnosticsPage::refresh);
  refresh();
}

void DiagnosticsPage::setExpert(bool expert) {
  expert_ = expert;
  rebuild();
}

void DiagnosticsPage::refresh() {
  lhw::DiagnosticsInput in;
  in.nvml = nvml_;
  in.elevated = privileges_ && privileges_->state() == Privileges::State::Elevated;
  const int before = results_.empty() ? -1 : problemCount();
  results_ = lhw::diagnose(fs_, in);
  rebuild();
  if (problemCount() != before) emit problemsChanged(problemCount());
}

int DiagnosticsPage::problemCount() const {
  int n = 0;
  for (const auto& d : results_) n += d.state == lhw::DiagState::Problem ? 1 : 0;
  return n;
}

void DiagnosticsPage::rebuild() {
  const auto& c = theme::colors();
  while (QLayoutItem* item = cards_->takeAt(0)) {
    // Later: Unlock, inside a card, gets here from its own click.
    if (QWidget* w = item->widget()) {
      w->hide();
      w->deleteLater();
    }
    delete item;
  }
  const int problems = problemCount();
  if (problems == 0) {
    headline_->setText(tr("Nothing is missing"));
    headline_->setStyleSheet(QStringLiteral("color: %1; font-weight: 700; font-size: 13pt;").arg(c.ok.name()));
    summary_->setText(tr("lhwmon found a driver for every sensor it knows how to look for."));
  } else {
    headline_->setText(problems == 1 ? tr("One way to see more sensors")
                                     : tr("%1 ways to see more sensors").arg(problems));
    headline_->setStyleSheet(QStringLiteral("color: %1; font-weight: 700; font-size: 13pt;").arg(c.warn.name()));
    summary_->setText(
        tr("Each card says what is missing and how to fix it. The commands need administrator rights: run them in a "
           "terminal, then press Check again."));
  }
  for (const auto& d : results_) {
    // Basic mode leaves out what this machine does not have.
    if (d.state == lhw::DiagState::NotApplicable && !expert_) continue;
    cards_->addWidget(card(d));
  }
}

QWidget* DiagnosticsPage::card(const lhw::Diagnosis& d) {
  const auto& c = theme::colors();
  auto* card = new SectionCard(iconOf(d.area), areaTitle(d.area));
  QString state;
  QColor color;
  switch (d.state) {
    case lhw::DiagState::Ok:
      state = tr("Working");
      color = c.ok;
      break;
    case lhw::DiagState::Info:
      state = tr("Note");
      color = c.blue;
      break;
    case lhw::DiagState::Problem:
      state = tr("Fix available");
      color = c.warn;
      break;
    case lhw::DiagState::NotApplicable:
      state = tr("Not present");
      color = c.faint;
      break;
  }
  card->setNote(
      QStringLiteral("<span style='color:%1; font-weight:600;'>● %2</span>").arg(color.name(), state.toHtmlEscaped()));
  card->body()->addWidget(wrapped(explanation(d), d.state == lhw::DiagState::NotApplicable ? c.faint : c.muted));
  if (!d.subjects.empty() && d.area == lhw::DiagArea::Drives) {
    QStringList drives;
    for (const auto& s : d.subjects) drives << q(s);
    card->body()->addWidget(wrapped(drives.join(QStringLiteral("  ·  ")), c.faint));
  }
  for (const auto& cmd : d.commands) card->body()->addWidget(commandRow(q(cmd)));
  if (d.code == "rapl-root-only" && privileges_ && Privileges::available() &&
      privileges_->state() == Privileges::State::Standard) {
    auto* unlock =
        new QPushButton(icons::icon(QStringLiteral("unlock"), c.window, c.window), tr("Unlock administrator access"));
    unlock->setObjectName(QStringLiteral("Primary"));
    unlock->setCursor(Qt::PointingHandCursor);
    connect(unlock, &QPushButton::clicked, privileges_, &Privileges::unlock);
    auto* row = new QHBoxLayout;
    row->addWidget(unlock);
    row->addStretch(1);
    card->body()->addLayout(row);
  }
  return card;
}

QString DiagnosticsPage::areaTitle(lhw::DiagArea area) {
  switch (area) {
    case lhw::DiagArea::CpuTemperature:
      return tr("Processor temperature");
    case lhw::DiagArea::Motherboard:
      return tr("Motherboard sensors");
    case lhw::DiagArea::Drives:
      return tr("Drive temperatures");
    case lhw::DiagArea::CpuPower:
      return tr("Processor power");
    case lhw::DiagArea::AmdFan:
      return tr("Fan of the AMD graphics card");
    case lhw::DiagArea::Nvidia:
      break;
  }
  return tr("NVIDIA graphics");
}

QString DiagnosticsPage::explanation(const lhw::Diagnosis& d) {
  const QString module = q(d.module);
  const std::string& code = d.code;
  if (d.state == lhw::DiagState::NotApplicable) {
    switch (d.area) {
      case lhw::DiagArea::CpuTemperature:
        return tr("Not an x86 processor: its temperatures come from the kernel's thermal zones.");
      case lhw::DiagArea::Motherboard:
        return tr(
            "No Super I/O chip is expected here: laptops and mini PCs read fans and temperatures through their "
            "embedded controller.");
      case lhw::DiagArea::Drives:
        return tr("No SATA drives. NVMe drives report their temperature without an extra driver.");
      case lhw::DiagArea::CpuPower:
        return tr("This processor has no energy counters the kernel exposes.");
      case lhw::DiagArea::AmdFan:
        return tr("No AMD graphics card with a fan.");
      case lhw::DiagArea::Nvidia:
        break;
    }
    return tr("No NVIDIA graphics card.");
  }
  switch (d.area) {
    case lhw::DiagArea::CpuTemperature:
      if (code == "cpu-no-driver")
        return tr("No temperature driver is loaded for the processor. %1 reads it; load it now and at every start:")
            .arg(module);
      if (code == "cpu-unsupported")
        return tr("%1 is loaded but does not recognise this processor, which is newer than the running kernel. "
                  "A kernel update usually adds it.")
            .arg(module);
      return tr("The processor's temperature is read through %1.").arg(module);

    case lhw::DiagArea::Motherboard:
      if (code == "superio-no-driver")
        return tr("This desktop board shows no fan, voltage or board temperature sensors: the driver of its "
                  "Super I/O chip is not loaded. On boards of this maker it is usually %1:")
            .arg(module);
      if (code == "superio-not-found") {
        if (d.module == "it87")
          return tr(
              "The it87 driver is loaded but did not take the chip: the firmware's ACPI tables reserve its ports "
              "(an ACPI resource conflict). The driver can share them, which is safe on most boards:");
        if (d.acpiLax)
          return tr("The %1 driver is loaded and ACPI conflicts are already allowed, but it found no chip: the "
                    "chip may be newer than the driver. sensors-detect, from lm_sensors, can name it:")
              .arg(module);
        return tr("The %1 driver is loaded but did not find the chip. Usually the firmware's ACPI tables reserve "
                  "its ports (an ACPI resource conflict). A newer kernel often reads ASUS boards through the "
                  "firmware instead; otherwise add acpi_enforce_resources=lax to the kernel command line in your "
                  "boot loader, which lets the driver share the ports and is safe on most boards.")
            .arg(module);
      }
      if (code == "superio-unknown")
        return tr(
            "This desktop board shows no fan, voltage or board temperature sensors, and lhwmon cannot tell which "
            "driver its chip needs. sensors-detect, from the lm_sensors package, probes the chip and names it:");
      {
        QStringList chips;
        for (const auto& s : d.subjects) chips << q(s);
        return tr("Fans, voltages and board temperatures are read from %1.").arg(chips.join(QStringLiteral(", ")));
      }

    case lhw::DiagArea::Drives:
      if (code == "drivetemp-not-loaded")
        return tr(
            "SATA drives report their temperature through the drivetemp driver, which is not loaded. Load it now "
            "and at every start:");
      if (code == "drivetemp-no-sensor")
        return tr("drivetemp is loaded, but these drives do not report a temperature.");
      if (code == "drivetemp-unavailable")
        return tr(
            "SATA drives report their temperature through the drivetemp driver, which this kernel does not "
            "include.");
      return tr("Drive temperatures are read through drivetemp.");

    case lhw::DiagArea::CpuPower:
      if (code == "rapl-root-only")
        return tr(
            "The processor's energy counters, which give its power draw, can be read only by the administrator: "
            "a security measure of the kernel. Unlock administrator access to see the power draw; the lhwmon "
            "window itself never runs as root.");
      if (code == "rapl-helper") return tr("The energy counters are read through administrator access.");
      if (code == "rapl-graphics")
        return tr(
            "The processor's energy counters can be read only by the administrator, but the graphics built into it "
            "measure the whole chip: that is the power shown.");
      return tr("The processor's energy counters are readable, so its power draw is shown.");

    case lhw::DiagArea::AmdFan:
      if (code == "amd-overdrive-off")
        return tr("The fan of this card can only be set along a curve, which its driver takes with overdrive switched "
                  "on: add %1 to the kernel command line in your boot loader, and restart. The kernel then notes that "
                  "the card may run out of its specifications, and who looks into a problem of the driver may ask you "
                  "to take the option off first. The readings do not need it.")
            .arg(q(d.option));
      if (code == "amd-no-curve")
        return tr("Overdrive is on, but the driver offers no fan curve for this card: its fan cannot be set.");
      return tr("The fan of the card can be set on the Fans page.");

    case lhw::DiagArea::Nvidia:
      break;
  }
  if (code == "nvidia-no-library")
    return d.commands.empty()
               ? tr("Live readings of NVIDIA cards need the NVIDIA management library (libnvidia-ml), part of the "
                    "NVIDIA utilities package of your distribution.")
               : tr("Live readings of NVIDIA cards need the NVIDIA management library (libnvidia-ml). On this "
                    "distribution it is installed with:");
  if (code == "nvidia-reboot")
    return tr(
        "The NVIDIA driver was updated, but the previous version is still running. Restart the computer to see "
        "live readings:");
  if (code == "nvidia-no-driver")
    return tr("No driver is loaded for the NVIDIA card. Install the NVIDIA driver of your distribution.");
  if (code == "nvidia-permission")
    return tr("The NVIDIA management library refused access to the card: your user cannot open /dev/nvidia*.");
  if (code == "nvidia-failed") return tr("The NVIDIA management library could not start.");
  if (code == "nvidia-nouveau")
    return tr(
        "The card runs on nouveau, the open driver, which reports few readings and keeps many cards at low "
        "clocks. The NVIDIA driver adds load, clocks, memory, power and fan.");
  return tr("Live readings come from the NVIDIA management library.");
}
