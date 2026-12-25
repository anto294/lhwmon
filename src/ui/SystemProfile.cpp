#include "SystemProfile.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QStandardPaths>
#include <QSysInfo>

#include "ProcStats.h"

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
  for (const auto& g : p.gpus) p.gpuDetails.push_back(lhw::readGpuDetails(fs, g));
  p.monitors = lhw::readMonitors(fs);
  p.disks = lhw::readDisks(fs);
  p.drives = lhw::readDrives(fs);
  for (auto& d : p.drives) {
    if (d.pci.vendor == 0) continue;
    const std::string vendor = pciIds.vendor(d.pci.vendor), device = pciIds.device(d.pci.vendor, d.pci.device);
    d.controllerName = vendor;
    if (!vendor.empty() && !device.empty()) d.controllerName += ' ';
    d.controllerName += device;
  }
  p.filesystems = lhw::mountedFilesystems(p.drives);
  p.nics = lhw::readNetInterfaces(fs);
  p.networks = lhw::readNetInterfaces(fs, true);
  for (auto& n : p.networks) {
    if (n.pci.vendor != 0) {
      const std::string vendor = pciIds.vendor(n.pci.vendor), device = pciIds.device(n.pci.vendor, n.pci.device);
      n.deviceName = vendor;
      if (!vendor.empty() && !device.empty()) n.deviceName += ' ';
      n.deviceName += device;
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
