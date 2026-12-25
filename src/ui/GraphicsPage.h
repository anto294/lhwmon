#pragma once

#include <QList>
#include <QString>
#include <memory>
#include <vector>

#include "Gpu.h"
#include "Series.h"
#include "SystemProfile.h"
#include "Widgets.h"

struct Snapshot;
class QLabel;

// Graphics page, in tabs: Overview (per GPU: load, temperature, power,
// video memory, clocks and fan, with history; the connected monitors),
// and in Expert mode Details (identification, driver and firmware, PCIe
// link, limits, performance state and what limits the clocks) and
// Monitors (everything each display's EDID says).
class GraphicsPage : public TabbedPage {
  Q_OBJECT
 public:
  explicit GraphicsPage(const SystemProfile& profile, QWidget* parent = nullptr);
  ~GraphicsPage() override;
  void onSnapshot(const Snapshot& s);
  void setExpert(bool expert);
  // The profile has other monitors than before.
  void monitorsChanged();

  // "NVIDIA GeForce RTX 3060" plus what tells two cards apart, for headings.
  static QString gpuTitle(const lhw::GpuInfo& gpu);
  // "PCIe 4.0 ×16".
  static QString linkText(const lhw::PcieLink& link);
  // Why live readings of an NVIDIA card are missing, "" when NVML works.
  static QString nvmlProblem(lhw::Nvml::Status status);

 private:
  struct GpuView;
  QWidget* buildOverview();
  QWidget* buildDetails();
  QWidget* buildMonitorsCard() const;
  QWidget* buildMonitors();

  const SystemProfile& profile_;
  std::vector<std::unique_ptr<GpuView>> views_;
  QWidget* monitorsCard_ = nullptr;  // on the overview
  int detailsTab_ = -1, monitorsTab_ = -1;
};
