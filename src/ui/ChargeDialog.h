#pragma once

#include <QDialog>

#include "Power.h"

class QComboBox;
class QLabel;
class QSpinBox;
class WrapCheckBox;

// How a laptop's battery is charged: the level it stops at, and, where its
// maker offers more than one, the way it is charged.
class ChargeDialog : public QDialog {
  Q_OBJECT
 public:
  // `elevated`: there is administrator access already.
  ChargeDialog(const lhw::PowerSupply& battery, bool elevated, QWidget* parent = nullptr);
  // What was chosen, only as far as this battery has it.
  lhw::ChargePlan plan() const;

  // "Standard", "Long life", ... for one of the kernel's charge types.
  static QString typeName(const std::string& type);

 private:
  void choose();
  bool limited() const;

  QComboBox* type_ = nullptr;      // where there are types
  QLabel* typeNote_ = nullptr;     // what the one chosen does
  WrapCheckBox* limit_ = nullptr;  // where no type turns the limits on
  QSpinBox* end_ = nullptr;        // where there are limits
  QSpinBox* start_ = nullptr;      // where there is one to start again from
};
