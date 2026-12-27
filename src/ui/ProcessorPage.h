#pragma once

#include <QList>
#include <QVector>
#include <QWidget>
#include <optional>
#include <vector>

#include "CpuDetails.h"
#include "Hwmon.h"
#include "Motion.h"
#include "Series.h"
#include "SystemProfile.h"
#include "Widgets.h"

struct Snapshot;
class StatCard;
class LiveChart;

// Live per-core view: one tile per physical core with its threads' load
// bars and the core clock; the firmware's preferred cores get a star.
class CoreGrid : public QWidget {
  Q_OBJECT
 public:
  CoreGrid(std::vector<lhw::LogicalCpu> cpus, QWidget* parent = nullptr);
  void setCpus(std::vector<lhw::LogicalCpu> cpus);
  // Per-CPU arrays in readLogicalCpus() order (Snapshot::cpuCores / cpuMhz).
  void setValues(const QVector<double>& load, const QVector<double>& mhz);

  bool hasHeightForWidth() const override { return true; }
  int heightForWidth(int width) const override;
  QSize sizeHint() const override { return {800, heightForWidth(800)}; }
  QSize minimumSizeHint() const override { return {220, heightForWidth(220)}; }

 protected:
  void paintEvent(QPaintEvent*) override;
  bool event(QEvent* e) override;

 private:
  int columnsFor(int width) const;
  int tileHeight() const;
  QRectF tileRect(int i, int width) const;
  QString coreLabel(int i) const;
  // Of core `i`, in its tile: the bar of its thread number `row` (from the
  // top), and that of its clock.
  QRectF loadBar(const QRectF& tile, int row) const;
  QRectF clockBar(const QRectF& tile) const;
  // The clock of a core: the highest of its threads'.
  double coreMhz(const QVector<double>& mhz, size_t core) const;
  // Between the last readings and these, while the bars slide.
  double shown(const QVector<double>& before, const QVector<double>& now, int i) const;

  std::vector<lhw::LogicalCpu> cpus_;
  std::vector<lhw::PhysicalCore> cores_;
  int maxThreads_ = 1;
  double maxMhz_ = 0;
  QVector<double> load_, mhz_;
  QVector<double> loadBefore_, mhzBefore_;
  motion::Run slide_;
};

// Processor page, in tabs: Overview (live tiles and the per-core grid),
// Details (identification, clocks & power, caches, instruction sets) and
// Security (the kernel's vulnerability report). Basic mode keeps Overview.
class ProcessorPage : public TabbedPage {
  Q_OBJECT
 public:
  ProcessorPage(const SystemProfile& profile, const std::vector<lhw::Chip>& chips, QWidget* parent = nullptr);
  // There are more chips than before: its sensor may be among them.
  void chipsAdded(const std::vector<lhw::Chip>& chips);
  // The profile has other processors than before, or other settings of theirs.
  void processorChanged();
  void onSnapshot(const Snapshot& s);
  void setExpert(bool expert);

  // Static parts (identification, clocks & power, caches), for the report too.
  static QList<InfoSection> sections(const SystemProfile& p);

 private:
  QWidget* buildDetails();
  QWidget* buildIsaCard();
  QWidget* buildVulnerabilityCard();

  const SystemProfile& profile_;
  int detailsTab_ = -1, securityTab_ = -1;
  std::optional<int> cpuTempIndex_;
  lhw::Series load_{90}, clock_{90}, temp_{90}, power_{90};
  StatCard* loadCard_;
  StatCard* clockCard_;
  StatCard* tempCard_;
  StatCard* powerCard_;
  LiveChart* powerChart_;
  LiveChart* loadChart_;
  LiveChart* clockChart_;
  LiveChart* tempChart_;
  class ProgramsCard* programs_;
  CoreGrid* cores_;
};
