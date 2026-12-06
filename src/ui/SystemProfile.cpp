#include "SystemProfile.h"

#include <QSysInfo>

#include "ProcStats.h"

SystemProfile SystemProfile::read(const lhw::SysFs& fs, const lhw::IdDatabase& pciIds) {
  SystemProfile p;
  p.os = lhw::readOsRelease(fs);
  p.kernel = lhw::readKernelInfo(fs);
  p.dmi = lhw::readDmi(fs);
  p.cpu = lhw::readCpuInfo(fs);
  p.cpuPower = lhw::readCpuPower(fs);
  p.cpus = lhw::readLogicalCpus(fs);
  p.vulnerabilities = lhw::readVulnerabilities(fs);
  p.gpus = lhw::readGpus(fs, pciIds);
  for (const auto& g : p.gpus) p.gpuDetails.push_back(lhw::readGpuDetails(fs, g));
  p.monitors = lhw::readMonitors(fs);
  p.disks = lhw::readDisks(fs);
  p.nics = lhw::readNetInterfaces(fs);
  if (auto m = lhw::readMemInfo(fs)) p.memTotal = m->total;
  p.modules = lhw::readMemoryModules(fs);
  p.dmiFields = lhw::readDmiFields(fs);
  p.firmware = lhw::readFirmware(fs);
  p.tpm = lhw::readTpm(fs);
  p.superIo = lhw::readSuperIo(fs);
  p.platform = lhw::readPlatform(fs);
  p.arch = QSysInfo::currentCpuArchitecture();
  p.desktop = qEnvironmentVariable("XDG_CURRENT_DESKTOP").replace(':', QStringLiteral(" / "));
  p.session = qEnvironmentVariable("XDG_SESSION_TYPE");
  return p;
}
