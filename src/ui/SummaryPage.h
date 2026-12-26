#pragma once

#include <QList>
#include <QWidget>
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

// Dashboard: four live tiles (CPU load, CPU temperature, memory, system)
// above the machine's identity cards (computer, board, CPU, graphics,
// storage, network).
class SummaryPage : public QWidget {
  Q_OBJECT
 public:
  SummaryPage(const SystemProfile& profile, const std::vector<lhw::Chip>& chips, QWidget* parent = nullptr);
  void onSnapshot(const Snapshot& s);
  // The profile or the chips are not the ones of before.
  void devicesChanged(const std::vector<lhw::Chip>& chips);

 private:
  // What does not change by itself while the page is open.
  static QList<InfoSection> sections(const SystemProfile& p);
  // `live`: the readings of the interfaces; null before the first.
  static InfoSection networkSection(const SystemProfile& p, const std::vector<NetSample>* live);
  QWidget* buildCards();
  void showNetwork(const InfoSection& network);

  const SystemProfile& profile_;
  std::optional<int> cpuTempIndex_;  // flat sensor index
  lhw::Series cpuLoad_{90}, cpuTemp_{90}, memUsed_{90};
  StatCard* cpuCard_;
  StatCard* tempCard_;
  StatCard* memCard_;
  StatCard* sysCard_;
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
