#include "ChargeDialog.h"

#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QSpinBox>
#include <QVBoxLayout>
#include <algorithm>

#include "Theme.h"
#include "Widgets.h"

namespace {

// The gap between the two limits some laptops need, and all of them take.
constexpr int kGap = 5;
constexpr int kUsual = 80;

QString typeNote(const std::string& type) {
  if (type == "Standard") return ChargeDialog::tr("Charges to full, at a normal speed.");
  if (type == "Fast") return ChargeDialog::tr("Charges to full as fast as it can, which wears the battery more.");
  if (type == "Trickle") return ChargeDialog::tr("For a laptop that is nearly always plugged in.");
  if (type == "Adaptive") return ChargeDialog::tr("The laptop decides, from how it is used.");
  if (type == "Long_Life")
    return ChargeDialog::tr("Stops below full or charges more slowly, as the maker decided, to slow the wear.");
  if (type == "Custom") return ChargeDialog::tr("Within the limits set here.");
  return {};
}

QLabel* note(const QString& text, const QColor& color) {
  auto* l = new QLabel(text);
  l->setWordWrap(true);
  l->setStyleSheet(QStringLiteral("color: %1;").arg(color.name()));
  return l;
}

}  // namespace

QString ChargeDialog::typeName(const std::string& type) {
  if (type == "Standard") return tr("Standard");
  if (type == "Fast") return tr("Fast");
  if (type == "Trickle") return tr("Mostly plugged in");
  if (type == "Adaptive") return tr("Adaptive");
  if (type == "Long_Life") return tr("Long life");
  if (type == "Custom") return tr("Custom limits");
  return QString::fromStdString(type);
}

ChargeDialog::ChargeDialog(const lhw::PowerSupply& battery, bool elevated, QWidget* parent) : QDialog(parent) {
  const auto& c = theme::colors();
  setWindowTitle(tr("Battery charge"));
  setMinimumWidth(420);
  auto* v = new QVBoxLayout(this);
  v->setContentsMargins(20, 18, 20, 16);
  v->setSpacing(14);
  v->addWidget(note(tr("A battery that is kept below full wears more slowly: worth it for a laptop that is plugged in "
                       "most of the time."),
                    c.muted));

  auto* form = new QFormLayout;
  form->setHorizontalSpacing(14);
  form->setVerticalSpacing(10);
  form->setLabelAlignment(Qt::AlignLeft);
  const auto& types = battery.chargeTypes;
  if (types.options.size() > 1) {
    type_ = new QComboBox;
    for (const auto& t : types.options) type_->addItem(typeName(t), QString::fromStdString(t));
    type_->setCurrentIndex(std::max(0, type_->findData(QString::fromStdString(types.selected))));
    form->addRow(tr("Charging profile"), type_);
    typeNote_ = note({}, c.faint);
    form->addRow(QString(), typeNote_);
    connect(type_, qOverload<int>(&QComboBox::currentIndexChanged), this, &ChargeDialog::choose);
  }
  if (battery.chargeEnd >= 0) {
    if (!battery.offersChargeType("Custom")) {
      limit_ = new WrapCheckBox(tr("Stop charging before it is full"));
      limit_->setChecked(battery.chargeLimited());
      form->addRow(limit_);
      connect(limit_, &QCheckBox::toggled, this, &ChargeDialog::choose);
    }
    const auto percent = [](int low, int high) {
      auto* box = new QSpinBox;
      box->setRange(low, high);
      box->setSingleStep(5);
      box->setSuffix(QStringLiteral(" %"));
      return box;
    };
    end_ = percent(40, 100);
    end_->setValue(battery.chargeEnd > 0 && battery.chargeEnd < 100 ? battery.chargeEnd : kUsual);
    form->addRow(tr("Stop at"), end_);
    if (battery.chargeStart >= 0) {
      start_ = percent(0, end_->value() - kGap);
      start_->setValue(battery.chargeStart > 0 ? battery.chargeStart : end_->value() - kGap);
      start_->setToolTip(tr("Plugged in above this level, the battery rests instead of being topped up"));
      form->addRow(tr("Start again below"), start_);
      // Moved together: the limit is what one thinks of.
      connect(end_, qOverload<int>(&QSpinBox::valueChanged), this, [this, last = end_->value()](int end) mutable {
        const int gap = std::max(kGap, last - start_->value());
        start_->setMaximum(end - kGap);
        start_->setValue(end - gap);
        last = end;
      });
    }
  }
  v->addLayout(form);

  QStringList notes;
  if (end_)
    notes << tr(
        "Some laptops take only certain limits, such as 80 or 100\u00a0%, and some forget them when they are "
        "turned off.");
  if (!elevated) notes << tr("Saving asks for administrator access.");
  if (!notes.isEmpty()) v->addWidget(note(notes.join(QLatin1Char(' ')), c.faint));

  auto* buttons = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel);
  connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
  connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
  v->addStretch(1);
  v->addWidget(buttons);
  choose();
  nameFields(this);
  keepWhole(this);
}

bool ChargeDialog::limited() const {
  return limit_ ? limit_->isChecked() : type_ && type_->currentData().toString() == QLatin1String("Custom");
}

void ChargeDialog::choose() {
  if (typeNote_) {
    typeNote_->setText(typeNote(type_->currentData().toString().toStdString()));
    typeNote_->setVisible(!typeNote_->text().isEmpty());
  }
  if (end_) end_->setEnabled(limited());
  if (start_) start_->setEnabled(limited());
}

lhw::ChargePlan ChargeDialog::plan() const {
  lhw::ChargePlan p;
  if (type_) p.type = type_->currentData().toString().toStdString();
  if (limited()) {
    if (end_) p.end = end_->value();
    if (start_) p.start = start_->value();
  } else if (limit_) {
    p.end = 100;
    if (start_) p.start = 0;  // how every one of them says "no limit"
  }
  return p;
}
