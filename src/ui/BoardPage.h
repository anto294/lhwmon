#pragma once

#include <QString>
#include <vector>

#include "Hwmon.h"
#include "SystemProfile.h"
#include "Widgets.h"

// Motherboard & firmware page, in tabs: Overview (board, firmware version
// and age, Secure Boot, TPM, startup time, system and chassis), and in
// Expert mode Boot (UEFI boot entries, boot loader, firmware boot times,
// Secure Boot mode) and Platform (sensor chip, TPM, ACPI, every SMBIOS
// field). Everything here is read once: none of it changes while running.
class BoardPage : public TabbedPage {
  Q_OBJECT
 public:
  BoardPage(const SystemProfile& profile, const std::vector<lhw::Chip>& chips, QWidget* parent = nullptr);
  void setExpert(bool expert);

  // Translated SMBIOS chassis type ("Desktop", "Notebook", ...), "" if unknown.
  static QString chassisName(int type);

 private:
  QWidget* buildOverview();
  QWidget* buildBoot();
  QWidget* buildPlatform(const std::vector<lhw::Chip>& chips);

  const SystemProfile& profile_;
  int bootTab_ = -1, platformTab_ = -1;
};
