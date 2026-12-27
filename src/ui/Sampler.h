#pragma once

#include <QMetaType>
#include <QObject>
#include <QVector>
#include <atomic>
#include <functional>
#include <limits>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <vector>

#include "Clock.h"
#include "DeviceTree.h"
#include "DeviceWatch.h"
#include "DrmUsage.h"
#include "Gpu.h"
#include "GpuSleep.h"
#include "Hwmon.h"
#include "Memory.h"
#include "Network.h"
#include "OsInfo.h"
#include "Power.h"
#include "ProcStats.h"
#include "Programs.h"
#include "Rapl.h"
#include "SensorSettings.h"
#include "Smart.h"
#include "Storage.h"
#include "SysFs.h"
#include "SystemProfile.h"

class QTimer;
namespace lhw::priv {
class HelperClient;
}

// Live state of one drive.
struct DriveSample {
  lhw::DriveActivity io;
  double temp = qQNaN();                                     // °C from its sensor
  uint64_t readBytes = 0, writeBytes = 0, discardBytes = 0;  // since boot
  uint64_t ioTicksMs = 0;
};

// The last health data read from a drive through the helper.
struct DriveHealthReading {
  bool supported = false;  // a kind of drive the helper can ask (NVMe, SATA, USB)
  bool read = false;       // tried since administrator access was granted
  std::optional<lhw::NvmeHealth> nvme;
  std::optional<lhw::AtaSmart> ata;
  std::string error;  // why there is no data
  qint64 msecsSinceEpoch = 0;
  bool hasData() const { return nvme.has_value() || ata.has_value(); }
};

// Live state of one network interface.
struct NetSample {
  std::string name;  // "enp7s0"
  lhw::NetLinkState link;
  std::optional<lhw::NetCounters> total;  // since the interface came up
  lhw::NetRates rate;
  std::vector<lhw::NetAddress> addresses;
  std::optional<lhw::WifiLink> wifi;    // wireless ones
  std::optional<lhw::LinkModes> modes;  // wired ones, from ethtool
};

// One round of live readings. Sensor values are flat, in the order of the
// chips (chip by chip, sensor by sensor): those found at startup, then the
// ones that came later (see `changes`); NaN = read failed.
struct Snapshot {
  qint64 msecsSinceEpoch = 0;  // wall clock, but never going back (lhw::SteadyWallClock)
  qint64 monotonicMs = 0;      // the boot clock: for intervals and rates
  // The devices that came or went since the last one, usually none. The
  // lists below are already in the new order: to be taken over first.
  std::shared_ptr<const DeviceChanges> changes;
  double cpuTotal = qQNaN();
  // Per logical CPU, in the order of SystemProfile::cpus: NaN for one taken
  // offline; empty when none can be read.
  QVector<double> cpuCores;  // 0..100
  QVector<double> cpuMhz;
  std::optional<lhw::MemInfo> mem;
  std::vector<std::pair<std::string, uint64_t>> memFields;  // all of /proc/meminfo
  std::vector<lhw::SwapDevice> swaps;
  std::vector<lhw::ZramDevice> zram;
  std::optional<lhw::ZswapInfo> zswap;
  std::optional<lhw::LoadAvg> load;
  double uptime = qQNaN();
  // CPU package power from RAPL, or from the graphics built into an AMD
  // processor; NaN when unknown. powerLocked: the counters exist but need
  // administrator access to read.
  double cpuPowerW = qQNaN();
  bool cpuPowerLocked = false;
  // With the user's corrections (offset and scale) applied, for display;
  // rawSensors as the chips report them, for fan control and its safety
  // stop, which must not depend on a display setting.
  QVector<double> sensors;
  QVector<double> rawSensors;
  // Where each of the chips is now ("hwmon8"), "" for one that is gone: a
  // device that comes back has another number, and its old one may be
  // another chip's.
  std::vector<std::string> hwmon;
  // Per GPU, in the order of SystemProfile::gpus.
  std::vector<lhw::GpuSample> gpus;
  // Per drive / mounted file system, in the order of SystemProfile::drives
  // and SystemProfile::filesystems.
  std::vector<DriveSample> drives;
  std::vector<std::optional<lhw::FsUsage>> filesystems;
  std::vector<DriveHealthReading> health;
  bool healthNeedsAccess = false;  // some drive has health data, but the helper is not running
  // Per interface, in the order of SystemProfile::networks; then the
  // default routes, DNS servers and VPN tunnels up right now.
  std::vector<NetSample> nets;
  std::vector<lhw::Route> routes;
  std::vector<std::string> dns;
  std::vector<std::string> tunnels;
  // Per PCI function, in the order of SystemProfile::pciDevices; every USB
  // device plugged in right now (read again when one comes or goes).
  std::vector<lhw::PciLiveState> pci;
  std::vector<lhw::UsbDevice> usb;
  // Batteries, adapters and UPS units, and the power-saving settings in effect.
  std::vector<lhw::PowerSupply> supplies;
  lhw::PowerSettings power;
  // Operating system: loaded modules (read every few seconds), taint
  // flags, suspend counts since boot, whether the clock is synchronised.
  std::vector<lhw::KernelModule> modules;
  uint64_t taint = 0;
  lhw::SuspendStats suspend;
  std::optional<bool> clockSync;
  // Which programs take the processor and the memory; only while somebody
  // looks (Sampler::setProgramsWanted()), else null.
  std::shared_ptr<const lhw::ProgramList> programs;
};
Q_DECLARE_METATYPE(Snapshot)

// Gives the channels the driver has no name for ("Fan 2") one in the UI language.
void localizeGeneratedLabels(std::vector<lhw::Chip>& chips);

// Position of the CPU package temperature in Snapshot::sensors, if any.
std::optional<int> cpuTemperatureIndex(const std::vector<lhw::Chip>& chips);

// Reads every live value on its own thread and hands the result to the UI
// as a queued signal: some hwmon drivers (Super I/O over LPC, i2c DIMM
// sensors, sleeping drives) take milliseconds per read, which must not
// stall painting or input.
//
// Construct it on the UI thread, call start(), and it moves itself onto a
// worker thread; the destructor stops and joins that thread.
class Sampler : public QObject {
  Q_OBJECT
 public:
  explicit Sampler(lhw::SysFs fs, std::vector<lhw::Chip> chips);
  // The tree everything is read from ("" = this machine, or --sysroot).
  const lhw::SysFs& fs() const { return fs_; }
  ~Sampler() override;

  // The chips found at startup. The list never changes, so both threads may
  // read it; the ones that come later are in Snapshot::changes.
  const std::vector<lhw::Chip>& chips() const { return chips_; }

  void start(int intervalMs);
  // Ends the readings. False when one hangs (a failing drive, a sensor that
  // never answers) and is still at it after `ms`: its thread goes on using
  // this object, which must then never be deleted (see leaveSampler()).
  bool stop(int ms);
  // Thread-safe: takes effect on the next tick.
  void setInterval(int intervalMs);
  // Before start(): the GPUs to sample (SystemProfile::gpuDetails). NVIDIA
  // cards get NVML started here and their static facts (memory, clocks,
  // firmware, driver version) filled into `gpus`. Returns NVML's status
  // (NotTried when there is no NVIDIA card, or with a synthetic root).
  lhw::Nvml::Status attachGpus(std::vector<lhw::GpuDetails>& gpus);

  // Thread-safe: whether an idle second graphics card may be left alone now
  // and then, so that it can power down (lhw::GpuSleep). Off while every
  // reading counts: a stability test, a fan that follows the card.
  void setGpuPauses(bool allowed) { gpuPauses_ = allowed; }

  // Thread-safe: whether somebody looks at the programs. To go through every
  // process takes some milliseconds, which are not to be spent for nobody.
  void setProgramsWanted(bool wanted) { programsWanted_ = wanted; }

  // Before start(): the drives and mounted file systems to watch.
  void attachDrives(std::vector<lhw::Drive> drives, std::vector<lhw::MountedFs> filesystems);
  // Before start(): the network interfaces to watch.
  void attachNetworks(std::vector<lhw::NetInterface> interfaces);
  // Before start(): the PCI functions to watch and the USB devices found
  // at startup, with the names database for those plugged in later.
  void attachDevices(std::vector<std::string> pciSlots, std::vector<lhw::UsbDevice> usb,
                     std::shared_ptr<const lhw::IdDatabase> usbIds);
  // Before start(), after the ones above: tell of the devices that come and
  // go as well (Snapshot::changes). `watch` made its first check before the
  // lists of `profile` were read; `pciIds` reads the names of PCI devices,
  // again each time a new one needs them.
  void followDevices(lhw::DeviceWatch watch, const SystemProfile& profile, std::function<lhw::IdDatabase()> pciIds);
  // Thread-safe: read drive health again on the next tick.
  void refreshHealth();

  // Thread-safe: the corrections (SensorCustom scale/offset) to apply to
  // Snapshot::sensors from the next tick.
  void setCorrections(const lhw::SensorSettings& settings);

  // Thread-safe: the helper used for root-only readings (RAPL, SMART), or null.
  void setHelper(std::shared_ptr<lhw::priv::HelperClient> helper);
  // Before start(): a card's load is that of all programs, or none is given.
  // For who reads it elsewhere, without a word on whose programs they are.
  void onlyWholeLoads() { wholeLoads_ = true; }

 signals:
  void sampled(const Snapshot& snapshot);

 private:
  void tick();
  // What came or went.
  void findChanges(double now, DeviceChanges& changes);
  // The chips that went, came back or changed number, and the new ones.
  void findChips(DeviceChanges& changes);
  // Whether udev has yet to say who a drive that has just come is.
  bool drivesIncomplete(const std::vector<lhw::Drive>& drives) const;
  void setDrives(std::vector<lhw::Drive> drives, std::vector<lhw::MountedFs> filesystems);
  void setNetworks(std::vector<lhw::NetInterface> interfaces);
  void setPciSlots(std::vector<std::string> pciSlots);
  // Load and clock of every logical CPU; the ones put online since the start.
  void readCpus(Snapshot& s, DeviceChanges& changes);
  void findCpus(const std::vector<int>& online, DeviceChanges& changes);
  int gpuOf(const lhw::Chip& chip) const;  // the card it belongs to, or -1
  // The load of a card whose driver does not tell it, from its programs.
  void readDrmLoad(size_t gpu, lhw::GpuSample& sample, double now);
  void readPrograms(Snapshot& s, double now);
  // Which graphics cards to read in this round; one entry per gpus_.
  std::vector<lhw::GpuSleep::Read> planGpus(double now);
  // Goes on with the round of drive health requests, a little at each tick.
  void readHealth(lhw::priv::HelperClient& helper, qint64 monotonicMs, qint64 now);
  static void storeHealth(DriveHealthReading& r, const lhw::Drive& d, const std::optional<std::string>& payload,
                          std::string error, qint64 now);

  const lhw::SysFs fs_;
  const std::vector<lhw::Chip> chips_;
  std::vector<lhw::Chip> all_;       // chips_, then the ones that came later
  std::vector<std::string> places_;  // where each of all_ is, "/sys/class/hwmon/hwmon8"; "" gone
  // New chips seen once, with their sensors: the driver may still be adding some.
  std::map<std::string, size_t> arriving_;
  double drivesHeldSince_ = -1;  // since when udev is not done with a new drive; -1: it is
  lhw::DeviceWatch watch_;
  bool follow_ = false;
  std::function<lhw::IdDatabase()> pciIds_;
  std::unique_ptr<QThread> thread_;
  QTimer* timer_ = nullptr;  // lives on the worker thread
  std::optional<lhw::ProcStat> prevStat_;
  std::vector<lhw::LogicalCpu> cpus_;  // as last told of, like their settings
  lhw::CpuPower cpuPower_;
  std::vector<int> cpuNumbers_;  // the order of the per-CPU readings, rising
  std::vector<int> newCpus_;     // put online a moment ago: the kernel may still be adding their details
  lhw::RaplMeter rapl_;
  std::vector<lhw::GpuDetails> gpus_;
  std::vector<lhw::GpuSysfsSampler> gpuSamplers_;
  // Per gpus_ as well: its programs, read here or, for all of them, by the helper.
  struct DrmReading {
    lhw::DrmLoad load;
    std::map<std::string, double> busy;
    std::optional<uint64_t> job;
  };
  std::vector<DrmReading> drm_;
  bool wholeLoads_ = false;
  lhw::DrmClients drmClients_;
  std::vector<lhw::GpuSleep> gpuSleep_;
  std::vector<int> chipGpu_;                // per chip: gpuOf()
  std::vector<int> pciGpu_;                 // per PCI function: the card it is part of, or -1
  std::vector<lhw::GpuSample> lastGpus_;    // shown again while a card is left alone
  QVector<double> lastSensors_;             // the same for its sensors, as read
  std::vector<lhw::PciLiveState> lastPci_;  // and for its PCI functions
  std::atomic<bool> gpuPauses_{true};
  lhw::Nvml nvml_;
  std::vector<lhw::Drive> drives_;
  std::vector<lhw::MountedFs> filesystems_;
  std::vector<lhw::DriveActivityMeter> driveMeters_;
  std::vector<DriveHealthReading> health_;
  size_t healthNext_ = 0;  // the drive being asked; past the last: no round under way
  std::optional<uint64_t> healthJob_;
  qint64 healthAsked_ = 0;
  qint64 lastHealth_ = std::numeric_limits<qint64>::min() / 2;  // boot clock
  lhw::SteadyWallClock wallClock_;
  std::vector<lhw::NetInterface> nets_;
  std::vector<lhw::NetRateMeter> netMeters_;
  std::unique_ptr<lhw::Nl80211> nl80211_;
  // The wired ones' link modes, asked again only when the link changes:
  // asking wakes up an adapter that sleeps because nothing is plugged in.
  struct AskedModes {
    bool asked = false, up = false;
    uint64_t changes = 0;
    std::optional<lhw::LinkModes> modes;
  };
  std::vector<AskedModes> netModes_;
  std::vector<lhw::PciDevice> pci_;  // as last told of, like the monitors
  std::vector<lhw::Monitor> monitors_;
  std::vector<std::string> pciSlots_;
  std::vector<lhw::UsbDevice> usb_;
  std::vector<std::string> usbEntries_;     // /sys/bus/usb/devices when usb_ was read
  std::vector<lhw::KernelModule> modules_;  // read again every few ticks
  int moduleTicks_ = 0;
  std::shared_ptr<const lhw::IdDatabase> usbIds_;
  std::atomic<bool> programsWanted_{false};
  lhw::ProgramMeter programMeter_;
  std::shared_ptr<const lhw::ProgramList> programs_;  // as last read; null: nobody looks
  double programsRead_ = 0;
  std::atomic<bool> healthDue_{true};
  std::mutex correctionsMutex_;
  lhw::SensorSettings settings_;  // guarded by it, like the next
  bool correctionsDue_ = false;
  std::vector<std::pair<double, double>> corrections_;  // flat, scale/offset; empty = none
  std::mutex helperMutex_;
  std::shared_ptr<lhw::priv::HelperClient> helper_;
};

// Ends the readings and deletes the sampler, unless one of them hangs: then
// it is left behind, and the process ends without waiting for it.
void leaveSampler(std::unique_ptr<Sampler> sampler);
