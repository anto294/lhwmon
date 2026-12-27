#pragma once

#include <QElapsedTimer>
#include <QList>
#include <array>
#include <memory>
#include <optional>
#include <vector>

#include "HardwareErrors.h"
#include "Motion.h"
#include "Series.h"
#include "Stress.h"
#include "SysFs.h"
#include "SystemProfile.h"
#include "Widgets.h"

class ChannelCatalog;
class GpuStress;
class QCheckBox;
class QComboBox;
class QLabel;
class QPushButton;
class QSpinBox;
class QTimer;
class QTreeWidget;
struct Snapshot;

// Tools → Stability test: full load on the processor (integer, floating
// point, caches), the memory and the graphics card, every result checked,
// with live charts, throttling detection, a safety stop at a temperature
// limit and, at the end, a verdict with the peaks of every sensor.
//
// The test is one of a list: a custom choice of parts, or a test made for
// one purpose (most heat, memory controller, most power, core by core,
// variable load, memory, graphics card, whole system), as overclockers
// use them one after the other.
//
// Tabs: "Test" (choose, start, watch) and "Results" (verdict, events, the
// cores one by one, minimum / average / maximum of the sensors).
class StabilityPage : public TabbedPage {
  Q_OBJECT
 public:
  StabilityPage(ChannelCatalog* catalog, const SystemProfile& profile, lhw::SysFs fs, QWidget* parent = nullptr);
  ~StabilityPage() override;
  void setExpert(bool expert);
  void onSnapshot(const Snapshot& s);
  // The profile has more processors than before.
  void coresChanged();
  bool running() const { return running_; }
  // Starts a test of `seconds` with the loads chosen on the page (the
  // command line's --stability-test).
  void startTest(double seconds);
  // Chooses the test by its id ("custom", "heat", "large", "blend",
  // "power", "cores", "variable", "memory", "gpu", "gpu-memory", "system"); false when
  // there is no such test.
  bool setPreset(const QString& id);
  static QStringList presetIds();
  // How long the readings may be silent (the tests are in a hurry).
  void setSilenceLimit(int ms) { silenceLimitMs_ = ms; }

 signals:
  // A test ended: 0 no errors, 1 errors, 2 it could not run, or not all of
  // it, 3 stopped for safety (the temperature limit, or no more readings).
  void finished(int result);

 private:
  enum class End { None, Finished, User, Errors, Temperature, Failed };

  QWidget* buildTest();
  QWidget* buildResults();
  void applyPreset();
  // The loads of the chosen test.
  std::array<bool, lhw::kStressKinds> chosenKinds(bool* gpu, bool* gpuMemory) const;
  QString presetName(int index) const;
  QString presetDescription(int index) const;
  void listCores();
  QString coreName(int cpu) const;
  void updateCores();
  void start();
  void stop(End why, const QString& detail = {});
  void tick();
  // Logs new errors and refreshes the counters table.
  void refreshCounters();
  void logEvent(const QString& text, const QColor& color);
  // Logs what the hardware's own error counters gained since last asked.
  void checkHardware();
  // Every error of the test: wrong results, wrong pictures and memory, and
  // the serious ones the hardware reported.
  uint64_t errorTotal() const;
  void updateControls();
  void updatePeaks();
  void showVerdict();
  void saveSettings() const;
  double elapsed() const;
  QString kindName(lhw::StressKind kind) const;
  QString errorText(const lhw::StressError& e) const;

  ChannelCatalog* catalog_;
  const SystemProfile& profile_;
  lhw::SysFs fs_;
  bool expert_ = false;
  int gpuIndex_ = -1;  // the GPU charted and watched: the one the screen boots on
  uint64_t lastMemAvailable_ = 0;
  uint64_t lastVramFree_ = 0;  // 0: unknown

  lhw::StressEngine engine_;
  GpuStress* gpu_;
  bool running_ = false;
  std::optional<motion::Hold> still_;  // while running: nothing moves for its looks
  bool gpuRunning_ = false;
  bool gpuTested_ = false;  // the last test loaded the graphics card
  QElapsedTimer clock_;
  double durationSec_ = 0;        // seconds; 0 = until stopped
  double durationOverride_ = -1;  // startTest()
  End end_ = End::None;
  QString endDetail_;
  lhw::ThrottleDetector throttle_;
  bool hasThrottleCounters_ = false;
  uint64_t gpuThrottleSeen_ = 0;  // reasons seen during the test
  uint64_t gpuThrottleLast_ = 0;
  size_t errorsLogged_ = 0;
  quint64 gpuErrorsLogged_ = 0, gpuMemoryErrorsLogged_ = 0;
  lhw::HardwareErrors hardwareLast_;
  uint64_t hardwareSerious_ = 0, hardwareCorrected_ = 0;  // during the test
  int hardwareEvents_ = 0;
  QElapsedTimer hardwareClock_;
  QStringList missing_;  // parts asked for that did not run, or not to the end
  double peakCpuTemp_ = qQNaN(), peakGpuTemp_ = qQNaN();
  int cpuTempLost_ = 0, gpuTempLost_ = 0;  // samples in a row without the temperature
  // The last snapshot: they come at most 5 s apart, and the safety stop is
  // blind without them.
  QElapsedTimer sinceSample_;
  int silenceLimitMs_ = 20000;

  // Charts (always live) and peaks (only while a test runs).
  lhw::Series cpuTemp_{600}, gpuTemp_{600}, cpuClock_{600}, gpuClock_{600};
  lhw::Series cpuPower_{600}, gpuPower_{600}, cpuLoad_{600}, gpuLoad_{600};
  std::vector<lhw::Series> peaks_;

  // The last run: its loads, and the cores when it went core by core.
  std::array<bool, lhw::kStressKinds> runKinds_{};
  bool runGpu_ = false;
  bool runGpuMemory_ = false;
  bool runVariable_ = false;
  bool runCores_ = false;
  int lastCpu_ = -1;
  std::vector<int> coreCpus_;  // one logical CPU per physical core
  QStringList coreLabels_;     // "Core 3", "Core 3 (P)"

  // Test tab.
  QComboBox* presetBox_;
  QLabel* presetInfo_;
  QWidget* customLoads_;
  QList<QCheckBox*> loads_;  // CPU, FPU, cache, memory, GPU, GPU memory
  QComboBox* durationBox_;
  QPushButton* startStop_;
  QLabel* status_;
  QLabel* detail_;
  QWidget* settings_;
  QSpinBox* threads_;
  QSpinBox* memoryPct_;
  QSpinBox* limit_;
  int standardLimit_ = 95;  // for this processor, unless the user chooses
  QSpinBox* gpuLimit_;
  QCheckBox* stopOnError_;
  QCheckBox* responsive_;
  QLabel* patternLabel_;
  QComboBox* patternBox_;  // steady or variable load
  QComboBox* isaBox_;
  QLabel* coreSecondsLabel_;
  QSpinBox* coreSeconds_;
  QWidget* countersCard_;
  QTreeWidget* counters_;
  QList<LiveChart*> charts_;
  QTimer* timer_;

  // Results tab.
  QLabel* verdict_;
  QLabel* verdictDetail_;
  QTreeWidget* events_;
  QWidget* coresCard_;
  QTreeWidget* coresTree_;
  QTreeWidget* peaksTree_;
};
