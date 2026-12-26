#include "SystemProfile.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QStandardPaths>
#include <QSysInfo>
#include <algorithm>
#include <iterator>

#include "ProcStats.h"

namespace {

// "Intel Corporation Ethernet Controller I225-V".
std::string pciName(const lhw::IdDatabase& ids, const lhw::PciAddress& pci) {
  const std::string vendor = ids.vendor(pci.vendor), device = ids.device(pci.vendor, pci.device);
  return vendor.empty() || device.empty() ? vendor + device : vendor + ' ' + device;
}

bool samePciFunction(const lhw::PciAddress& a, const lhw::PciAddress& b) {
  return a.slot == b.slot && a.vendor == b.vendor && a.device == b.device;
}

}  // namespace

StorageLists readStorage(const lhw::SysFs& fs, const PciNames& names, const std::vector<lhw::Drive>& known) {
  StorageLists out;
  out.drives = lhw::readDrives(fs);
  for (auto& d : out.drives) {
    if (d.pci.vendor == 0) continue;
    const auto before =
        std::find_if(known.begin(), known.end(), [&d](const lhw::Drive& k) { return samePciFunction(k.pci, d.pci); });
    d.controllerName = before != known.end() ? before->controllerName : pciName(names(), d.pci);
  }
  out.filesystems = lhw::mountedFilesystems(out.drives);
  return out;
}

NetworkLists readNetworks(const lhw::SysFs& fs, const PciNames& names, const std::vector<lhw::NetInterface>& known) {
  NetworkLists out;
  out.networks = lhw::readNetInterfaces(fs, true);
  std::copy_if(out.networks.begin(), out.networks.end(), std::back_inserter(out.nics),
               [](const lhw::NetInterface& n) { return n.physical; });
  for (auto& n : out.networks) {
    const auto before = std::find_if(known.begin(), known.end(), [&n](const lhw::NetInterface& k) {
      return k.name == n.name && k.ifindex == n.ifindex && k.driver == n.driver && samePciFunction(k.pci, n.pci);
    });
    if (before != known.end()) {
      n.deviceName = before->deviceName;
      n.driverVersion = before->driverVersion;
      n.firmware = before->firmware;
      continue;
    }
    if (n.pci.vendor != 0) {
      n.deviceName = pciName(names(), n.pci);
    } else if (!n.usbProductName.empty()) {
      n.deviceName = n.usbManufacturer.empty() || n.usbProductName.rfind(n.usbManufacturer, 0) == 0
                         ? n.usbProductName
                         : n.usbManufacturer + ' ' + n.usbProductName;
    }
    if (n.physical && fs.root().empty()) {
      if (auto d = lhw::readDriverInfo(n.name)) {
        n.driverVersion = d->version;
        n.firmware = d->firmware;
      }
    }
  }
  return out;
}

void SystemProfile::apply(const DeviceChanges& changes) {
  if (changes.superIo) superIo = *changes.superIo;
  if (changes.storage) {
    drives = changes.storage->drives;
    filesystems = changes.storage->filesystems;
  }
  if (changes.networks) {
    nics = changes.networks->nics;
    networks = changes.networks->networks;
  }
  if (changes.pciDevices) pciDevices = *changes.pciDevices;
  if (changes.monitors) monitors = *changes.monitors;
  if (changes.cpus) cpus = *changes.cpus;
  if (changes.cpuPower) cpuPower = *changes.cpuPower;
}

SystemProfile SystemProfile::read(const lhw::SysFs& fs, const lhw::IdDatabase& pciIds, const lhw::IdDatabase& usbIds) {
  SystemProfile p;
  p.os = lhw::readOsRelease(fs);
  p.kernel = lhw::readKernelInfo(fs);
  p.dmi = lhw::readDmi(fs);
  p.cpu = lhw::readCpuInfo(fs);
  p.cpuPower = lhw::readCpuPower(fs);
  for (const auto& z : lhw::readRaplZones(fs)) p.cpuEnergyMeter = p.cpuEnergyMeter || z.isPackage();
  p.cpus = lhw::readLogicalCpus(fs);
  p.vulnerabilities = lhw::readVulnerabilities(fs);
  p.gpus = lhw::readGpus(fs, pciIds);
  for (const auto& g : p.gpus) {
    p.gpuDetails.push_back(lhw::readGpuDetails(fs, g));
    p.cpuEnergyMeter = p.cpuEnergyMeter || p.gpuDetails.back().chipPower;
  }
  p.monitors = lhw::readMonitors(fs);
  const PciNames names = [&pciIds]() -> const lhw::IdDatabase& { return pciIds; };
  DeviceChanges devices;
  devices.storage = readStorage(fs, names);
  devices.networks = readNetworks(fs, names);
  p.apply(devices);
  p.pciDevices = lhw::readPciDevices(fs, pciIds);
  p.usbDevices = lhw::readUsbDevices(fs, usbIds);
  if (auto m = lhw::readMemInfo(fs)) p.memTotal = m->total;
  if (fs.root().empty()) {
    // SPD EEPROMs are slow (over a second per module): keep their images in
    // the user's cache, so later starts only check that they are the same.
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::CacheLocation);
    const std::string file = QDir(dir).filePath(QStringLiteral("spd.cache")).toStdString();
    auto cache = lhw::SpdCache::load(file);
    bool changed = false;
    p.modules = lhw::readMemoryModules(fs, &cache, &changed);
    if (changed && QDir().mkpath(dir) && cache.save(file))
      QFile::setPermissions(QString::fromStdString(file), QFile::ReadOwner | QFile::WriteOwner);
  } else {
    p.modules = lhw::readMemoryModules(fs);
  }
  p.dmiFields = lhw::readDmiFields(fs);
  p.firmware = lhw::readFirmware(fs);
  p.tpm = lhw::readTpm(fs);
  p.superIo = lhw::readSuperIo(fs);
  p.platform = lhw::readPlatform(fs);
  p.arch = QSysInfo::currentCpuArchitecture();
  p.desktop = qEnvironmentVariable("XDG_CURRENT_DESKTOP").replace(':', QStringLiteral(" / "));
  p.session = qEnvironmentVariable("XDG_SESSION_TYPE");
  p.kernelBuild = lhw::parseProcVersion(fs.readText("/proc/version").value_or(""));
  p.commandLine = lhw::trim(fs.readText("/proc/cmdline").value_or(""));
  p.security = lhw::readKernelSecurity(fs);
  p.init = lhw::readInitSystem(fs);
  p.packages = lhw::readPackageCounts(fs, fs.root().empty() ? qEnvironmentVariable("HOME").toStdString() : "");
  p.desktopVersion = lhw::readDesktopVersion(fs, qEnvironmentVariable("XDG_CURRENT_DESKTOP").toStdString());
  p.timezone = lhw::readTimezone(fs);
  p.bootTime = lhw::readBootTime(fs).value_or(0);
  p.boots = lhw::readBootHistory(fs, p.bootTime);
  return p;
}

QString SystemProfile::machineKey() const {
  QString machine = QString::fromStdString(dmi.boardVendor + " " + dmi.boardName).simplified();
  if (machine.isEmpty()) machine = QString::fromStdString(dmi.sysVendor + " " + dmi.productName).simplified();
  if (machine.isEmpty()) machine = QStringLiteral("default");
  machine.replace(QLatin1Char('/'), QLatin1Char('_'));
  return machine;
}

QString physicalCoreName(const lhw::PhysicalCore& core, bool severalSockets) {
  return severalSockets ? QCoreApplication::translate("CoreGrid", "S%1 · Core %2").arg(core.package).arg(core.number)
                        : QCoreApplication::translate("CoreGrid", "Core %1").arg(core.number);
}
