#pragma once

#include <QHash>
#include <QString>

#include "Power.h"
#include "Series.h"
#include "SystemProfile.h"
#include "Widgets.h"

struct Snapshot;
class QLabel;

// Power page, in tabs: Overview (where the power comes from, the battery,
// what the processor and graphics card draw, peripheral batteries and the
// power-saving mode), and in Expert mode Batteries (every figure of each
// battery, adapter and UPS) and Settings (every power-saving setting).
class PowerPage : public TabbedPage {
  Q_OBJECT
 public:
  explicit PowerPage(const SystemProfile& profile, QWidget* parent = nullptr);
  void onSnapshot(const Snapshot& s);
  void setExpert(bool expert);

  // "Charging", "On battery", ... for a power_supply status.
  static QString statusText(const std::string& status);
  // "Power saver", "Balanced", "Performance" for a platform profile.
  static QString profileName(const std::string& profile);
  // "Balanced, favour performance", ... for an energy performance preference.
  static QString energyPreferenceName(const std::string& epp);
  // "Suspend to RAM (S3)", "Modern standby (s2idle)".
  static QString sleepModeName(const std::string& mode);
  // The model, or what it is when it has no name: "Battery", "Power adapter".
  static QString supplyTitle(const lhw::PowerSupply& p);
  // "80 %", or the coarse level of devices without a percentage.
  static QString chargeText(const lhw::PowerSupply& p);

 private:
  QWidget* buildOverview();
  QWidget* buildBatteries();
  QWidget* buildSettings();
  void updateTiles(const Snapshot& s);
  void updateSupplyCards(const Snapshot& s);
  void updateSettings(const lhw::PowerSettings& p);
  void fillSummary(LiveInfoCard* card, const lhw::PowerSupply& p);
  void fillDetails(LiveInfoCard* card, const lhw::PowerSupply& p);

  const SystemProfile& profile_;

  StatCard* source_ = nullptr;
  StatCard* battery_ = nullptr;
  Meter* batteryMeter_ = nullptr;
  StatCard* cpu_ = nullptr;
  StatCard* gpu_ = nullptr;
  ResponsiveGrid* tiles_ = nullptr;
  SectionCard* chartCard_ = nullptr;
  LiveChart* chart_ = nullptr;
  QLabel* chartNote_ = nullptr;
  lhw::Series cpuW_{120}, gpuW_{120}, batteryW_{120};
  bool gpuPower_ = false, batteryPower_ = false;

  ResponsiveGrid* supplyGrid_ = nullptr;       // overview: system batteries, adapters, UPS
  QHash<QString, LiveInfoCard*> supplyCards_;  // by supply name
  LiveInfoCard* peripherals_ = nullptr;        // overview: mouse, keyboard, headset batteries
  LiveInfoCard* mode_ = nullptr;               // overview: power-saving summary
  ResponsiveGrid* detailGrid_ = nullptr;       // Batteries tab
  QHash<QString, LiveInfoCard*> detailCards_;
  QLabel* noSupplies_ = nullptr;

  LiveInfoCard* processor_ = nullptr;
  LiveInfoCard* firmware_ = nullptr;
  LiveInfoCard* sleep_ = nullptr;
  LiveInfoCard* devices_ = nullptr;

  int batteriesTab_ = -1, settingsTab_ = -1;
};
