#pragma once

#include <QWidget>
#include <vector>

#include "Diagnostics.h"

class Privileges;
class QLabel;
class QPushButton;
class QVBoxLayout;

// "Why is this sensor missing?": the checks of lhw::diagnose(), one card
// per area, each with what was found and the commands that fix it.
class DiagnosticsPage : public QWidget {
  Q_OBJECT
 public:
  DiagnosticsPage(lhw::SysFs fs, lhw::Nvml::Status nvml, Privileges* privileges, QWidget* parent = nullptr);
  void setExpert(bool expert);
  // Runs the checks again (after loading a driver, say).
  void refresh();
  // Problems with a known fix, for the hint on the Sensors page.
  int problemCount() const;

  // Texts of a diagnosis.
  static QString areaTitle(lhw::DiagArea area);
  static QString explanation(const lhw::Diagnosis& d);

 signals:
  void problemsChanged(int count);

 private:
  void rebuild();
  QWidget* card(const lhw::Diagnosis& d);

  lhw::SysFs fs_;
  lhw::Nvml::Status nvml_;
  Privileges* privileges_;
  bool expert_ = false;
  std::vector<lhw::Diagnosis> results_;
  QLabel* headline_;
  QLabel* summary_;
  QPushButton* again_;
  QVBoxLayout* cards_;
};
