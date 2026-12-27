#pragma once

#include <QString>
#include <string>
#include <vector>

#include "Hwmon.h"
#include "SystemProfile.h"
#include "Widgets.h"

// Motherboard & firmware page, in tabs: Overview (board, firmware version
// and age, Secure Boot, TPM, startup time, system and chassis), and in
// Expert mode Boot (UEFI boot entries, boot loader, firmware boot times,
// Secure Boot mode) and Platform (sensor chip, TPM, ACPI, every SMBIOS
// field). Everything here is read once: of it only the sensor chips change
// while running, when a driver is loaded.
class BoardPage : public TabbedPage {
  Q_OBJECT
 public:
  BoardPage(const SystemProfile& profile, const std::vector<lhw::Chip>& chips, QWidget* parent = nullptr);
  void setExpert(bool expert);
  void chipsAdded(const std::vector<lhw::Chip>& chips);

  // Translated SMBIOS chassis type ("Desktop", "Notebook", ...), "" if unknown.
  static QString chassisName(int type);
  // The day of a firmware as people write it: SMBIOS has "09/11/2026", the
  // month first. What is no date is left as it is.
  static QString firmwareDate(const std::string& smbios);

 private:
  QWidget* buildOverview();
  QWidget* buildBoot();
  QWidget* buildPlatform(const std::vector<lhw::Chip>& chips);

  const SystemProfile& profile_;
  int bootTab_ = -1, platformTab_ = -1;
};
