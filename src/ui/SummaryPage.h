#pragma once

#include <QList>
#include <QWidget>
#include <memory>
#include <optional>
#include <vector>

#include "Hwmon.h"
#include "Series.h"
#include "SystemProfile.h"
#include "Widgets.h"

struct NetSample;
struct Snapshot;
class StatCard;
class Meter;
class LiveChart;
class QLabel;

// Dashboard: live tiles (load and temperature of the processor and of the
// graphics card, memory, system) above the machine's identity cards (computer,
// board, CPU, graphics, storage, network).
class SummaryPage : public QWidget {
  Q_OBJECT
 public:
  SummaryPage(const SystemProfile& profile, const std::vector<lhw::Chip>& chips, QWidget* parent = nullptr);
  void onSnapshot(const Snapshot& s);
  // The profile or the chips are not the ones of before.
  void devicesChanged(const std::vector<lhw::Chip>& chips);
  // "GeForce RTX 3060" from "NVIDIA GeForce RTX 3060 Lite Hash Rate": what
  // fits in a tile.
  static QString shortGpuName(const QString& name);

 private:
  // What does not change by itself while the page is open.
  static QList<InfoSection> sections(const SystemProfile& p);
  // `live`: the readings of the interfaces; null before the first.
  static InfoSection networkSection(const SystemProfile& p, const std::vector<NetSample>* live);
  QWidget* buildCards();
  void showGpu(const Snapshot& s);
  void showNetwork(const InfoSection& network);

  const SystemProfile& profile_;
  std::optional<int> cpuTempIndex_;  // flat sensor index
  lhw::Series cpuLoad_{90}, cpuTemp_{90}, memUsed_{90};
  StatCard* cpuCard_;
  StatCard* tempCard_;
  StatCard* memCard_;
  StatCard* sysCard_;
  // The tiles are about one card: of those awake that tell something, the one
  // with the most memory, which is the one that games and the like run on.
  struct GpuHistory {
    lhw::Series load{90}, temp{90};
  };
  std::vector<std::unique_ptr<GpuHistory>> gpus_;  // in the order of the profile
  std::vector<size_t> gpuOrder_;                   // which to look at first
  int gpuShown_ = -1;
  StatCard* gpuLoadCard_;
  StatCard* gpuTempCard_;
  LiveChart* gpuLoadChart_;
  LiveChart* gpuTempChart_;
  ResponsiveGrid* tiles_;
  LiveChart* cpuChart_;
  LiveChart* tempChart_;
  LiveChart* memChart_;
  Meter* memMeter_;
  Meter* loadMeter_;
  QLabel* loadLabel_;
  QWidget* cards_;
  InfoCard* networkCard_ = nullptr;
  QString networkShown_;
};
