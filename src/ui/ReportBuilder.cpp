#include "ReportBuilder.h"

#include <QDateTime>
#include <QLocale>
#include <cmath>
#include <functional>
#include <optional>

#include "BoardPage.h"
#include "Channels.h"
#include "DevicesPage.h"
#include "Format.h"
#include "NetworkPage.h"
#include "Sampler.h"
#include "Smart.h"

namespace {

std::string s8(const QString& s) { return s.toStdString(); }

QString q(const std::string& s) { return QString::fromStdString(s); }

QString yesNo(bool v) { return v ? ReportBuilder::tr("Yes") : ReportBuilder::tr("No"); }

QString joined(const std::vector<std::string>& list, const QString& sep = QStringLiteral(", ")) {
  QStringList out;
  for (const auto& s : list) out << q(s);
  return out.join(sep);
}

QString hex4(uint16_t v) { return QStringLiteral("%1").arg(v, 4, 16, QLatin1Char('0')); }

QString dateTime(int64_t secs) {
  return secs > 0 ? QLocale().toString(QDateTime::fromSecsSinceEpoch(secs), QLocale::ShortFormat) : QString();
}

bool known(double v) { return std::isfinite(v); }

// A section being filled: values with nothing in them are skipped, so each
// part shows only what this machine has.
class Sec {
 public:
  Sec(const char* key, const QString& title) {
    s_.key = key;
    s_.title = s8(title);
  }
  Sec& add(const char* key, const QString& label, const QString& value, bool sensitive = false) {
    if (!value.trimmed().isEmpty()) s_.fields.push_back({key, s8(label), s8(value), sensitive});
    return *this;
  }
  Sec& add(const char* key, const QString& label, const std::string& value, bool sensitive = false) {
    return add(key, label, q(value), sensitive);
  }
  Sec& table(lhw::ReportTable t) {
    if (!t.rows.empty()) s_.tables.push_back(std::move(t));
    return *this;
  }
  Sec& sub(lhw::ReportSection s) {
    if (!s.empty()) s_.sections.push_back(std::move(s));
    return *this;
  }
  // Next to nested sections (one per drive, ...) a table gets a heading of
  // its own, so it does not read as part of the last of them.
  lhw::ReportSection done() {
    if (!s_.sections.empty()) {
      for (auto& t : s_.tables) {
        lhw::ReportSection own;
        own.key = t.key;
        own.title = t.title;
        t.title.clear();
        own.tables.push_back(std::move(t));
        s_.sections.push_back(std::move(own));
      }
      s_.tables.clear();
    }
    return std::move(s_);
  }

 private:
  lhw::ReportSection s_;
};

// A table being filled, columns first.
class Tab {
 public:
  Tab(const char* key, const QString& title) {
    t_.key = key;
    t_.title = s8(title);
  }
  Tab& col(const char* key, const QString& label, bool sensitive = false, bool numeric = false) {
    t_.columns.push_back({key, s8(label), sensitive, numeric});
    return *this;
  }
  Tab& num(const char* key, const QString& label) { return col(key, label, false, true); }
  Tab& row(const QStringList& cells) {
    std::vector<std::string> r;
    for (const auto& c : cells) r.push_back(s8(c));
    t_.rows.push_back(std::move(r));
    return *this;
  }
  lhw::ReportTable done() { return std::move(t_); }

 private:
  lhw::ReportTable t_;
};

QString memoryTimings(const lhw::MemoryTimings& t) {
  if (t.speed <= 0) return {};
  QString s = ReportBuilder::tr("%1 MT/s").arg(t.speed);
  if (t.cl > 0) s += QStringLiteral(" %1-%2-%3-%4").arg(t.cl).arg(t.trcd).arg(t.trp).arg(t.tras);
  if (t.voltage > 0) s += QStringLiteral(" %1 V").arg(fmt::number(t.voltage, 2));
  return s;
}

QString vulnState(lhw::VulnState v) {
  switch (v) {
    case lhw::VulnState::NotAffected:
      return ReportBuilder::tr("Not affected");
    case lhw::VulnState::Mitigated:
      return ReportBuilder::tr("Mitigated");
    case lhw::VulnState::Vulnerable:
      return ReportBuilder::tr("Vulnerable");
    case lhw::VulnState::Unknown:
      break;
  }
  return ReportBuilder::tr("Unknown");
}

QString computerName(const lhw::DmiInfo& d) {
  QStringList parts;
  if (!lhw::isPlaceholder(d.sysVendor)) parts << q(d.sysVendor);
  if (!lhw::isPlaceholder(d.productName)) parts << q(d.productName);
  return parts.join(QLatin1Char(' '));
}

QString boardName(const lhw::DmiInfo& d) {
  QStringList parts;
  if (!lhw::isPlaceholder(d.boardVendor)) parts << q(d.boardVendor);
  if (!lhw::isPlaceholder(d.boardName)) parts << q(d.boardName);
  return parts.join(QLatin1Char(' '));
}

}  // namespace

QList<ReportBuilder::Part> ReportBuilder::parts() {
  return {{QStringLiteral("summary"), tr("Summary")},   {QStringLiteral("os"), tr("Operating system")},
          {QStringLiteral("board"), tr("Motherboard")}, {QStringLiteral("processor"), tr("Processor")},
          {QStringLiteral("memory"), tr("Memory")},     {QStringLiteral("graphics"), tr("Graphics")},
          {QStringLiteral("storage"), tr("Storage")},   {QStringLiteral("network"), tr("Network")},
          {QStringLiteral("devices"), tr("Devices")},   {QStringLiteral("power"), tr("Power")},
          {QStringLiteral("sensors"), tr("Sensors")}};
}

ReportBuilder::ReportBuilder(const SystemProfile& profile, const Snapshot* latest, const ChannelCatalog* catalog)
    : p_(profile), s_(latest), catalog_(catalog) {}

lhw::ReportOptions ReportBuilder::options(bool privacy) {
  lhw::ReportOptions o;
  o.privacy = privacy;
  o.hidden = s8(tr("(hidden)"));
  o.privacyNote =
      s8(tr("Serial numbers, MAC addresses, network addresses and other identifiers are left out of this report."));
  o.language = s8(QLocale().name().section(QLatin1Char('_'), 0, 0));
  return o;
}

lhw::Report ReportBuilder::build(const QStringList& keys) const {
  lhw::Report r;
  r.title = s8(tr("lhwmon report"));
  r.generator = s8(QStringLiteral("lhwmon %1").arg(QStringLiteral(LHWMON_VERSION)));
  r.created = s8(
      QDateTime::currentDateTime().toOffsetFromUtc(QDateTime::currentDateTime().offsetFromUtc()).toString(Qt::ISODate));
  r.createdLabel = s8(tr("Created"));
  const std::vector<std::pair<QString, std::function<lhw::ReportSection()>>> all = {
      {QStringLiteral("summary"), [this] { return summary(); }},
      {QStringLiteral("os"), [this] { return operatingSystem(); }},
      {QStringLiteral("board"), [this] { return motherboard(); }},
      {QStringLiteral("processor"), [this] { return processor(); }},
      {QStringLiteral("memory"), [this] { return memory(); }},
      {QStringLiteral("graphics"), [this] { return graphics(); }},
      {QStringLiteral("storage"), [this] { return storage(); }},
      {QStringLiteral("network"), [this] { return network(); }},
      {QStringLiteral("devices"), [this] { return devices(); }},
      {QStringLiteral("power"), [this] { return power(); }},
      {QStringLiteral("sensors"), [this] { return sensors(); }}};
  for (const auto& [key, make] : all)
    if (keys.isEmpty() || keys.contains(key)) r.sections.push_back(make());
  return r;
}

lhw::ReportSection ReportBuilder::summary() const {
  Sec s("summary", tr("Summary"));
  s.add("hostname", tr("Host name"), p_.kernel.hostname, true);
  s.add("computer", tr("Computer"), computerName(p_.dmi));
  s.add("chassis", tr("Chassis"), BoardPage::chassisName(p_.dmi.chassisType));
  s.add("board", tr("Motherboard"), boardName(p_.dmi));
  s.add("os", tr("Operating system"), p_.os.prettyName);
  s.add("kernel", tr("Kernel"), p_.kernel.release);
  s.add("arch", tr("Architecture"), p_.arch);
  QString desktop = p_.desktop;
  if (!p_.desktopVersion.empty()) desktop += QLatin1Char(' ') + q(p_.desktopVersion);
  if (!p_.session.isEmpty()) desktop += QStringLiteral(" (%1)").arg(p_.session);
  s.add("desktop", tr("Desktop"), desktop);
  QString cpu = q(p_.cpu.model);
  if (p_.cpu.cores > 0) cpu += QStringLiteral(" · ") + fmt::coresAndThreads(p_.cpu.cores, p_.cpu.threads);
  s.add("processor", tr("Processor"), cpu);
  if (p_.memTotal > 0) s.add("memory", tr("Memory"), fmt::bytes(p_.memTotal));
  QStringList gpus;
  for (const auto& g : p_.gpus) gpus << q(g.name.empty() ? g.vendorName : g.name);
  s.add("graphics", tr("Graphics"), gpus.join(QStringLiteral("\n")));
  QStringList disks;
  for (const auto& d : p_.drives)
    disks << QStringLiteral("%1 (%2)").arg(q(d.model.empty() ? d.name : d.model), fmt::bytesDecimal(d.size));
  s.add("storage", tr("Storage"), disks.join(QStringLiteral("\n")));
  s.add("boot_time", tr("Started"), dateTime(p_.bootTime));
  if (s_ != nullptr && known(s_->uptime)) s.add("uptime", tr("Up for"), fmt::duration(s_->uptime));
  return s.done();
}

lhw::ReportSection ReportBuilder::operatingSystem() const {
  Sec s("os", tr("Operating system"));
  s.add("name", tr("Distribution"), p_.os.prettyName);
  s.add("id", tr("Identifier"), p_.os.id);
  s.add("based_on", tr("Based on"), p_.os.idLike);
  s.add("version", tr("Version"), p_.os.version);
  s.add("build", tr("Build"), p_.os.buildId);
  s.add("kernel", tr("Kernel"), p_.kernel.release);
  s.add("kernel_version", tr("Kernel build"), p_.kernel.version);
  s.add("compiler", tr("Compiler"), p_.kernelBuild.compiler);
  s.add("preemption", tr("Preemption"), p_.kernelBuild.preemption());
  // The command line names disks and partitions by UUID.
  s.add("command_line", tr("Command line"), p_.commandLine, true);
  s.add("lockdown", tr("Lockdown"), p_.security.lockdown);
  s.add("security_modules", tr("Security modules"), joined(p_.security.lsms));
  QString init = q(p_.init.name);
  if (!p_.init.version.empty()) init += QLatin1Char(' ') + q(p_.init.version);
  s.add("init", tr("Init system"), init);
  QStringList packages;
  for (const auto& pc : p_.packages) packages << QStringLiteral("%1 %2").arg(pc.count).arg(q(pc.manager));
  s.add("packages", tr("Packages"), packages.join(QStringLiteral(", ")));
  s.add("timezone", tr("Time zone"), p_.timezone);
  s.add("boot_time", tr("Started"), dateTime(p_.bootTime));

  if (s_ != nullptr) {
    Tab t("modules", tr("Loaded modules"));
    t.col("name", tr("Name")).num("size", tr("Size")).num("used", tr("Used by")).col("version", tr("Version"));
    for (const auto& m : s_->modules) t.row({q(m.name), fmt::bytes(m.size), QString::number(m.useCount), q(m.version)});
    s.table(t.done());
  }
  Tab b("boots", tr("Recent starts"));
  b.col("start", tr("Started")).col("end", tr("Ended")).col("kernel", tr("Kernel")).col("how", tr("How it ended"));
  int n = 0;
  for (const auto& r : p_.boots) {
    if (n++ == 10) break;
    QString how = r.how == lhw::BootRecord::End::Running ? tr("Running")
                  : r.how == lhw::BootRecord::End::Clean ? tr("Shut down")
                                                         : tr("Did not shut down cleanly");
    b.row({dateTime(r.start), dateTime(r.end), q(r.kernel), how});
  }
  s.table(b.done());
  return s.done();
}

lhw::ReportSection ReportBuilder::motherboard() const {
  Sec s("board", tr("Motherboard"));
  const auto& d = p_.dmi;
  s.add("computer", tr("Computer"), computerName(d));
  s.add("board", tr("Motherboard"), boardName(d));
  if (!lhw::isPlaceholder(d.boardVersion)) s.add("board_version", tr("Board revision"), d.boardVersion);
  s.add("bios", tr("BIOS"), QStringLiteral("%1 %2").arg(q(d.biosVendor), q(d.biosVersion)).trimmed());
  s.add("bios_date", tr("BIOS date"), BoardPage::firmwareDate(d.biosDate));
  const auto& f = p_.firmware;
  s.add("firmware", tr("Firmware"),
        f.uefi ? (f.uefiVersion.empty() ? QStringLiteral("UEFI") : q(f.uefiVersion)) : tr("Legacy BIOS"));
  if (f.secureBoot) s.add("secure_boot", tr("Secure Boot"), *f.secureBoot ? tr("On") : tr("Off"));
  s.add("boot_loader", tr("Boot loader"), f.loader);
  if (p_.tpm) {
    QString tpm = p_.tpm->version == 2   ? QStringLiteral("TPM 2.0")
                  : p_.tpm->version == 1 ? QStringLiteral("TPM 1.2")
                                         : QStringLiteral("TPM");
    if (!p_.tpm->interface.empty()) tpm += QStringLiteral(" (%1)").arg(q(p_.tpm->interface));
    s.add("tpm", tr("Security chip"), tpm);
  }
  QStringList superio;
  for (const auto& c : p_.superIo) superio << QStringLiteral("%1 (%2)").arg(q(c.model), q(c.driver));
  s.add("sensor_chip", tr("Sensor chip"), superio.join(QStringLiteral(", ")));
  s.add("acpi_tables", tr("ACPI tables"), joined(p_.platform.acpiTables, QStringLiteral(" ")));

  Tab dmi("dmi", tr("SMBIOS"));
  dmi.col("field", tr("Field")).col("value", tr("Value"));
  for (const auto& [k, v] : p_.dmiFields) {
    // Serial numbers and UUIDs are readable as root, asset tags always.
    if (lhw::dmiIdentifier(k))
      s.add(k.c_str(), q(k), v, true);
    else
      dmi.row({q(k), q(v)});
  }
  s.table(dmi.done());

  Tab boot("boot_entries", tr("Boot entries"));
  boot.col("number", tr("Entry"))
      .col("description", tr("Description"))
      .col("path", tr("File"))
      .col("partition", tr("Partition"))
      .col("state", tr("State"));
  for (const auto& e : f.bootEntries) {
    QStringList state;
    if (e.current) state << tr("this boot");
    if (!e.active) state << tr("off");
    boot.row({QStringLiteral("Boot") + QStringLiteral("%1").arg(e.number, 4, 16, QLatin1Char('0')).toUpper(),
              q(e.description), q(e.filePath), q(e.partition), state.join(QStringLiteral(", "))});
  }
  s.table(boot.done());
  return s.done();
}

lhw::ReportSection ReportBuilder::processor() const {
  Sec s("processor", tr("Processor"));
  const auto& c = p_.cpu;
  s.add("model", tr("Model"), c.model);
  s.add("vendor", tr("Vendor"), lhw::cpuVendorName(c.vendor));
  s.add("machine", tr("Machine"), c.machine);
  if (c.family >= 0)
    s.add("signature", tr("Family / model / stepping"),
          QStringLiteral("%1 / %2 / %3").arg(c.family).arg(c.modelNumber).arg(c.stepping));
  s.add("microcode", tr("Microcode"), c.microcode);
  if (c.packages > 1) s.add("packages", tr("Packages"), QString::number(c.packages));
  if (c.cores > 0) s.add("cores", tr("Cores"), QString::number(c.cores));
  if (c.threads > 0) s.add("threads", tr("Threads"), QString::number(c.threads));
  if (p_.cpuPower.baseMhz > 0) s.add("base_clock", tr("Base clock"), fmt::mhz(p_.cpuPower.baseMhz));
  if (c.maxMhz > 0) s.add("max_clock", tr("Highest clock"), fmt::mhz(c.maxMhz));
  if (const int level = lhw::x86Level(c.flags); level > 0)
    s.add("x86_level", tr("x86-64 level"), QStringLiteral("x86-64-v%1").arg(level));
  QStringList isa;
  for (const auto& f : lhw::instructionSets(c.flags))
    if (f.supported) isa << q(f.name);
  s.add("instruction_sets", tr("Instruction sets"), isa.join(QStringLiteral(", ")));
  const auto& pw = p_.cpuPower;
  QString driver = q(pw.driver);
  if (!pw.driverMode.empty()) driver += QStringLiteral(" (%1)").arg(q(pw.driverMode));
  s.add("scaling_driver", tr("Frequency driver"), driver);
  s.add("governor", tr("Governor"), pw.governor);
  s.add("energy_preference", tr("Energy preference"), pw.epp);
  if (pw.boost) s.add("boost", tr("Boost"), *pw.boost ? tr("On") : tr("Off"));
  if (pw.smtActive) s.add("smt", tr("Simultaneous multithreading"), *pw.smtActive ? tr("On") : tr("Off"));
  s.add("idle_driver", tr("Idle driver"), pw.idleDriver);

  Tab caches("caches", tr("Caches"));
  caches.col("level", tr("Level"))
      .col("type", tr("Type"))
      .num("size", tr("Size"))
      .num("count", tr("Count"))
      .num("ways", tr("Ways"));
  for (const auto& k : c.caches)
    caches.row({QStringLiteral("L%1").arg(k.level), q(k.type), fmt::bytes(k.sizeBytes), QString::number(k.instances),
                k.ways > 0 ? QString::number(k.ways) : QString()});
  s.table(caches.done());

  Tab threads("threads", tr("Threads"));
  threads.num("cpu", tr("CPU")).num("core", tr("Core")).col("type", tr("Type")).num("max", tr("Highest clock"));
  const bool live = s_ != nullptr;
  if (live) threads.num("clock", tr("Clock")).num("load", tr("Load"));
  // The numbers the Processor page shows, not the kernel's.
  std::vector<int> core(p_.cpus.size(), 0);
  for (const auto& pc : lhw::groupCores(p_.cpus))
    for (const size_t t : pc.threads) core[t] = pc.number;
  for (size_t i = 0; i < p_.cpus.size(); i++) {
    const auto& t = p_.cpus[i];
    QStringList row{QString::number(t.index), QString::number(core[i]), q(t.coreType),
                    t.maxMhz > 0 ? fmt::mhz(t.maxMhz) : QString()};
    if (live) {
      const double mhz = i < static_cast<size_t>(s_->cpuMhz.size()) ? s_->cpuMhz[static_cast<int>(i)] : qQNaN();
      const double load = i < static_cast<size_t>(s_->cpuCores.size()) ? s_->cpuCores[static_cast<int>(i)] : qQNaN();
      row << (known(mhz) && mhz > 0 ? fmt::mhz(mhz) : QString())
          << (known(load) ? QStringLiteral("%1 %").arg(fmt::number(load, 0)) : QString());
    }
    threads.row(row);
  }
  s.table(threads.done());

  Tab vul("vulnerabilities", tr("Vulnerabilities"));
  vul.col("name", tr("Name")).col("state", tr("State")).col("detail", tr("Detail"));
  for (const auto& v : p_.vulnerabilities) vul.row({q(v.title), vulnState(v.state), q(v.status)});
  s.table(vul.done());
  return s.done();
}

lhw::ReportSection ReportBuilder::memory() const {
  Sec s("memory", tr("Memory"));
  if (p_.memTotal > 0) s.add("total", tr("Installed"), fmt::bytes(p_.memTotal));
  if (s_ != nullptr && s_->mem) {
    s.add("used", tr("In use"), fmt::bytes(s_->mem->used()));
    s.add("available", tr("Available"), fmt::bytes(s_->mem->available));
    if (s_->mem->swapTotal > 0)
      s.add("swap", tr("Swap"),
            tr("%1 of %2 in use")
                .arg(fmt::bytes(s_->mem->swapTotal - s_->mem->swapFree), fmt::bytes(s_->mem->swapTotal)));
  }
  for (const auto& m : p_.modules) {
    Sec mod("module", m.slot >= 0 ? tr("Slot %1").arg(m.slot + 1) : q(m.device));
    QString kind = q(m.type);
    if (!m.formFactor.empty()) kind += QLatin1Char(' ') + q(m.formFactor);
    mod.add("type", tr("Type"), kind);
    if (m.sizeBytes > 0) mod.add("size", tr("Size"), fmt::bytes(m.sizeBytes));
    mod.add("manufacturer", tr("Manufacturer"), m.manufacturer);
    mod.add("part_number", tr("Part number"), m.partNumber);
    mod.add("dram", tr("Memory chips"), m.dramManufacturer);
    if (m.ranks > 0) mod.add("ranks", tr("Ranks"), QString::number(m.ranks));
    mod.add("ecc", tr("ECC"), yesNo(m.ecc));
    mod.add("jedec", tr("Standard speed"), memoryTimings(m.jedec));
    QStringList xmp;
    for (const auto& x : m.xmp) xmp << memoryTimings(x);
    if (xmp.isEmpty() && m.hasXmp) xmp << QStringLiteral("XMP");
    if (m.hasExpo) xmp << QStringLiteral("EXPO");
    mod.add("profiles", tr("Overclocking profiles"), xmp.join(QStringLiteral("\n")));
    if (m.year > 0)
      mod.add("made", tr("Made"), m.week > 0 ? tr("week %1 of %2").arg(m.week).arg(m.year) : QString::number(m.year));
    s.sub(mod.done());
  }
  if (s_ != nullptr) {
    Tab sw("swap", tr("Swap devices"));
    sw.col("path", tr("Device"))
        .col("type", tr("Type"))
        .num("size", tr("Size"))
        .num("used", tr("Used"))
        .num("priority", tr("Priority"));
    for (const auto& d : s_->swaps)
      sw.row({q(d.path), q(d.type), fmt::bytes(d.size), fmt::bytes(d.used), QString::number(d.priority)});
    s.table(sw.done());
    Tab z("zram", tr("Compressed swap (zram)"));
    z.col("name", tr("Device"))
        .col("algorithm", tr("Algorithm"))
        .num("size", tr("Size"))
        .num("stored", tr("Stored"))
        .num("compressed", tr("Compressed"));
    for (const auto& d : s_->zram)
      z.row({q(d.name), q(d.algorithm), fmt::bytes(d.diskSize), fmt::bytes(d.original), fmt::bytes(d.compressed)});
    s.table(z.done());
    Tab mi("meminfo", tr("Kernel memory counters"));
    mi.col("field", tr("Field")).num("value", tr("Value"));
    for (const auto& [k, v] : s_->memFields) {
      const bool count = k.rfind("HugePages_", 0) == 0;
      mi.row({q(k), count ? QString::number(v) : fmt::bytes(v)});
    }
    s.table(mi.done());
  }
  return s.done();
}

lhw::ReportSection ReportBuilder::graphics() const {
  Sec s("graphics", tr("Graphics"));
  for (size_t i = 0; i < p_.gpus.size(); i++) {
    const auto& g = p_.gpus[i];
    Sec card("gpu", q(g.name.empty() ? g.vendorName : g.name));
    card.add("vendor", tr("Vendor"), g.vendorName);
    card.add("board", tr("Card"), g.boardName);
    if (g.vramBytes > 0) card.add("memory", tr("Video memory"), fmt::bytes(g.vramBytes));
    card.add("slot", tr("PCI address"), g.pci.slot);
    card.add("ids", tr("Device ID"), QStringLiteral("%1:%2").arg(hex4(g.pci.vendor), hex4(g.pci.device)));
    if (i < p_.gpuDetails.size()) {
      const auto& d = p_.gpuDetails[i];
      QString driver = q(d.driver);
      if (!d.driverVersion.empty()) driver += QLatin1Char(' ') + q(d.driverVersion);
      card.add("driver", tr("Driver"), driver);
      card.add("vbios", tr("Video BIOS"), d.vbios);
      card.add("memory_vendor", tr("Memory maker"), d.vramVendor);
      if (d.maxCoreMhz > 0) card.add("max_core", tr("Highest core clock"), fmt::mhz(d.maxCoreMhz));
      if (d.maxMemMhz > 0) card.add("max_memory", tr("Highest memory clock"), fmt::mhz(d.maxMemMhz));
      card.add("link_max", tr("Fastest link"), fmt::pcieLink(d.linkMax));
      if (d.bootVga) card.add("boot", tr("Primary"), tr("Yes"));
    }
    if (s_ != nullptr && i < s_->gpus.size()) {
      const auto& l = s_->gpus[i];
      if (l.asleep) card.add("power_state", tr("Power state"), tr("Asleep, to save energy"));
      if (known(l.temp)) card.add("temperature", tr("Temperature"), fmt::temperature(l.temp));
      if (known(l.load))
        card.add("load", tr("Load"),
                 (l.ownPrograms ? tr("%1 % by your programs") : QStringLiteral("%1 %")).arg(fmt::number(l.load, 0)));
      if (known(l.coreMhz)) card.add("core_clock", tr("Core clock"), fmt::mhz(l.coreMhz));
      if (known(l.memMhz)) card.add("memory_clock", tr("Memory clock"), fmt::mhz(l.memMhz));
      if (known(l.power)) {
        const bool chip = i < p_.gpuDetails.size() && p_.gpuDetails[i].chipPower;
        const QString watts = QStringLiteral("%1 W").arg(fmt::number(l.power, 1));
        card.add("power", tr("Power"), chip ? tr("%1, processor included").arg(watts) : watts);
      }
      if (l.vramTotal > 0)
        card.add("memory_used", tr("Video memory in use"),
                 tr("%1 of %2").arg(fmt::bytes(l.vramUsed), fmt::bytes(l.vramTotal)));
      card.add("link", tr("Link now"), fmt::pcieLink(l.link));
    }
    s.sub(card.done());
  }
  Tab mon("monitors", tr("Monitors"));
  mon.col("connector", tr("Connector"))
      .col("name", tr("Name"))
      .col("maker", tr("Maker"))
      .col("mode", tr("Resolution"))
      .num("size", tr("Size"))
      .num("year", tr("Year"))
      .col("in_use", tr("In use"));
  for (const auto& m : p_.monitors) {
    const auto& e = m.edid;
    QString mode;
    if (e.width > 0) mode = QStringLiteral("%1 × %2 @ %3 Hz").arg(e.width).arg(e.height).arg(fmt::number(e.refresh, 0));
    mon.row({q(m.connector), q(e.name), q(e.vendor.empty() ? e.vendorId : e.vendor), mode,
             e.diagonalInches > 0 ? QStringLiteral("%1\"").arg(fmt::number(e.diagonalInches, 1)) : QString(),
             e.year > 0 ? QString::number(e.year) : QString(), yesNo(m.enabled)});
  }
  s.table(mon.done());
  return s.done();
}

lhw::ReportSection ReportBuilder::storage() const {
  Sec s("storage", tr("Storage"));
  for (size_t i = 0; i < p_.drives.size(); i++) {
    const auto& d = p_.drives[i];
    Sec drive("drive", QStringLiteral("%1 · %2").arg(q(d.name), q(d.model.empty() ? d.name : d.model)));
    drive.add("model", tr("Model"), d.model);
    drive.add("vendor", tr("Vendor"), d.vendor);
    drive.add("size", tr("Size"), fmt::bytesDecimal(d.size));
    drive.add("transport", tr("Connection"), d.transport);
    drive.add("controller", tr("Controller"), d.controllerName);
    drive.add("link", tr("Link"), fmt::pcieLink(d.linkNow));
    drive.add("sata_speed", tr("Link"), d.sataSpeed);
    if (d.usbSpeedMbps > 0) drive.add("usb_speed", tr("Link"), fmt::usbSpeed(d.usbSpeedMbps));
    drive.add("kind", tr("Kind"),
              d.rotational ? (d.rpm > 0 ? tr("Hard disk, %1 rpm").arg(d.rpm) : tr("Hard disk")) : tr("Solid state"));
    drive.add("firmware", tr("Firmware"), d.firmware);
    drive.add("serial", tr("Serial number"), d.serial, true);
    drive.add("wwid", tr("World wide name"), d.wwid, true);
    drive.add("partition_table", tr("Partition table"), q(d.partTable).toUpper());
    drive.add("partition_table_uuid", tr("Partition table ID"), d.partTableUuid, true);
    drive.add("scheduler", tr("I/O scheduler"), d.scheduler);
    if (s_ != nullptr && i < s_->drives.size() && known(s_->drives[i].temp))
      drive.add("temperature", tr("Temperature"), fmt::temperature(s_->drives[i].temp));
    std::optional<lhw::DriveHealth> health;
    if (s_ != nullptr && i < s_->health.size()) {
      const auto& h = s_->health[i];
      if (h.nvme)
        health = lhw::summarize(*h.nvme);
      else if (h.ata)
        health = lhw::summarize(*h.ata, !d.rotational);
    }
    if (health) {
      const lhw::DriveHealth& sum = *health;
      QString verdict;
      switch (sum.level) {
        case lhw::DriveHealth::Level::Good:
          verdict = tr("Good");
          break;
        case lhw::DriveHealth::Level::Warning:
          verdict = tr("Warning");
          break;
        case lhw::DriveHealth::Level::Bad:
          verdict = tr("Bad");
          break;
        case lhw::DriveHealth::Level::Unknown:
          break;
      }
      drive.add("health", tr("Health"), verdict);
      if (known(sum.wearPercent))
        drive.add("wear", tr("Wear"), QStringLiteral("%1 %").arg(fmt::number(sum.wearPercent, 0)));
      if (known(sum.powerOnHours))
        drive.add("power_on", tr("Powered on"), tr("%1 h").arg(fmt::number(sum.powerOnHours, 0)));
      if (known(sum.bytesWritten))
        drive.add("written", tr("Written"), fmt::bytesDecimal(static_cast<quint64>(sum.bytesWritten)));
    }
    Tab vols("volumes", tr("Partitions and volumes"));
    vols.col("name", tr("Name"))
        .num("size", tr("Size"))
        .col("fs", tr("File system"))
        .col("label", tr("Label"), true)
        .col("volume", tr("Volume name"), true)
        .col("uuid", tr("UUID"), true)
        .col("mounted", tr("Mounted on"));
    std::function<void(const lhw::Volume&, int)> addVolume = [&](const lhw::Volume& v, int depth) {
      QString name = QString(depth * 2, QLatin1Char(' ')) + q(v.name);
      // The RAID level says what it is; the name of an encrypted or logical
      // volume is one people (or their computer's name) gave it.
      const bool raid = v.layer == "raid";
      const std::string kind = raid && !v.mapper.empty() ? v.mapper : v.layer;
      if (!kind.empty()) name += QStringLiteral(" (%1)").arg(q(kind));
      vols.row({name, fmt::bytesDecimal(v.size), q(v.fsType), q(v.fsLabel), raid ? QString() : q(v.mapper), q(v.fsUuid),
                v.swapActive ? tr("swap") : joined(v.mountpoints)});
      for (const auto& c : v.children) addVolume(c, depth + 1);
    };
    for (const auto& v : d.volumes) addVolume(v, 0);
    drive.table(vols.done());
    s.sub(drive.done());
  }
  Tab fs("filesystems", tr("Mounted file systems"));
  fs.col("mount", tr("Mounted on"))
      .col("volume", tr("Volume"))
      .col("type", tr("Type"))
      .num("size", tr("Size"))
      .num("used", tr("Used"))
      .num("free", tr("Free"));
  for (size_t i = 0; i < p_.filesystems.size(); i++) {
    const auto& m = p_.filesystems[i];
    if (m.repeated) continue;
    QStringList row{m.mountpoints.empty() ? QString() : q(m.mountpoints.front()), q(m.volume), q(m.fsType)};
    std::optional<lhw::FsUsage> u;
    if (s_ != nullptr && i < s_->filesystems.size()) u = s_->filesystems[i];
    if (u)
      row << fmt::bytesDecimal(u->total) << QStringLiteral("%1 %").arg(fmt::number(u->usedFraction() * 100, 0))
          << fmt::bytesDecimal(u->available);
    else
      row << fmt::bytesDecimal(m.size) << QString() << QString();
    fs.row(row);
  }
  s.table(fs.done());
  return s.done();
}

lhw::ReportSection ReportBuilder::network() const {
  Sec s("network", tr("Network"));
  s.add("hostname", tr("Host name"), p_.kernel.hostname, true);
  if (s_ != nullptr) {
    s.add("dns", tr("DNS servers"), joined(s_->dns), true);
    QStringList routes;
    for (const auto& r : s_->routes)
      routes << (r.gateway.empty() ? q(r.iface) : QStringLiteral("%1 (%2)").arg(q(r.gateway), q(r.iface)));
    s.add("gateway", tr("Default gateway"), routes.join(QStringLiteral(", ")), true);
    s.add("vpn", tr("VPN"), joined(s_->tunnels));
  }
  Tab nics("interfaces", tr("Interfaces"));
  nics.col("name", tr("Name"))
      .col("kind", tr("Kind"))
      .col("device", tr("Device"))
      .col("driver", tr("Driver"))
      .col("mac", tr("MAC address"), true)
      .col("state", tr("State"))
      .num("speed", tr("Speed"));
  Tab addrs("addresses", tr("Addresses"));
  addrs.col("interface", tr("Interface")).col("address", tr("Address"), true).col("scope", tr("Scope"));
  std::vector<lhw::ReportSection> connections;  // one for each Wi-Fi adapter
  for (size_t i = 0; i < p_.networks.size(); i++) {
    const auto& n = p_.networks[i];
    const NetSample* live = s_ != nullptr && i < s_->nets.size() ? &s_->nets[i] : nullptr;
    QString state = q(live != nullptr ? live->link.operstate : n.state);
    const int speed = live != nullptr ? live->link.speedMbps : n.speedMbps;
    QString device = q(n.deviceName);
    if (device.isEmpty() && !n.usbProductName.empty()) device = q(n.usbProductName);
    nics.row({q(n.name), NetworkPage::kindName(n.kind), device, q(n.driver), q(n.mac), state,
              speed > 0 ? tr("%1 Mbit/s").arg(speed) : QString()});
    if (live == nullptr) continue;
    for (const auto& a : live->addresses)
      addrs.row({q(n.name), QStringLiteral("%1/%2").arg(q(a.address)).arg(a.prefix), q(a.scope)});
    if (live->wifi && live->wifi->connected) {
      const auto& w = *live->wifi;
      Sec wifi("wifi", QStringLiteral("%1 · %2").arg(tr("Wi-Fi"), q(n.name)));
      wifi.add("network", tr("Network name"), w.ssid, true);
      wifi.add("access_point", tr("Access point"), w.bssid, true);
      QStringList bands;
      for (const auto& radio : w.channels)
        bands << QStringLiteral("%1 (%2 MHz)").arg(q(lhw::wifiBand(radio.freqMHz))).arg(radio.freqMHz);
      wifi.add("band", tr("Band"), bands.join(QStringLiteral(" + ")));
      if (known(w.signalDbm))
        wifi.add("signal", tr("Signal"), QStringLiteral("%1 dBm").arg(fmt::number(w.signalDbm, 0)));
      if (known(w.tx.mbps)) wifi.add("tx_rate", tr("Send rate"), tr("%1 Mbit/s").arg(fmt::number(w.tx.mbps, 0)));
      if (known(w.rx.mbps)) wifi.add("rx_rate", tr("Receive rate"), tr("%1 Mbit/s").arg(fmt::number(w.rx.mbps, 0)));
      connections.push_back(wifi.done());
    }
  }
  s.table(nics.done());
  s.table(addrs.done());
  for (auto& wifi : connections) s.sub(std::move(wifi));
  return s.done();
}

lhw::ReportSection ReportBuilder::devices() const {
  Sec s("devices", tr("Devices"));
  Tab pci("pci", tr("PCI devices"));
  pci.col("slot", tr("Address"))
      .col("class", tr("Class"))
      .col("vendor", tr("Vendor"))
      .col("device", tr("Device"))
      .col("ids", tr("ID"))
      .col("driver", tr("Driver"))
      .col("link", tr("Link"));
  for (size_t i = 0; i < p_.pciDevices.size(); i++) {
    const auto& d = p_.pciDevices[i];
    lhw::PcieLink link = d.linkNow;
    if (s_ != nullptr && i < s_->pci.size()) link = s_->pci[i].linkNow;
    pci.row({q(d.addr.slot), DevicesPage::pciClassName(d.classCode), q(d.vendorName), q(d.deviceName),
             QStringLiteral("%1:%2").arg(hex4(d.addr.vendor), hex4(d.addr.device)), q(d.addr.driver),
             fmt::pcieLink(link)});
  }
  s.table(pci.done());
  Tab usb("usb", tr("USB devices"));
  usb.col("id", tr("Port"))
      .col("vendor", tr("Vendor"))
      .col("product", tr("Product"))
      .col("ids", tr("ID"))
      .col("speed", tr("Speed"))
      .col("serial", tr("Serial number"), true);
  const auto& list = s_ != nullptr && !s_->usb.empty() ? s_->usb : p_.usbDevices;
  for (const auto& d : list) {
    if (d.rootHub) continue;
    usb.row({q(d.id), q(d.manufacturer.empty() ? d.vendorDb : d.manufacturer),
             q(d.productName.empty() ? d.productDb : d.productName),
             QStringLiteral("%1:%2").arg(hex4(d.vendor), hex4(d.product)), fmt::usbSpeed(d.speedMbps), q(d.serial)});
  }
  s.table(usb.done());
  return s.done();
}

lhw::ReportSection ReportBuilder::power() const {
  Sec s("power", tr("Power"));
  if (s_ == nullptr) return s.done();
  const auto& set = s_->power;
  s.add("profile", tr("Power profile"), set.platformProfile.selected);
  s.add("governor", tr("Governor"), set.cpu.governor);
  s.add("energy_preference", tr("Energy preference"), set.cpu.epp);
  s.add("sleep", tr("Sleep mode"), set.sleepMode.selected);
  s.add("pcie_power", tr("PCIe power saving"), set.aspmPolicy.selected);
  if (set.usbAutosuspend)
    s.add("usb_autosuspend", tr("USB autosuspend"),
          *set.usbAutosuspend < 0 ? tr("Never") : tr("%1 s").arg(*set.usbAutosuspend));
  for (const auto& p : s_->supplies) {
    // A headset is often called after who wears it.
    Sec ps("supply", p.isPeripheral() ? tr("Wireless device") : q(p.model.empty() ? p.name : p.model));
    if (p.isPeripheral()) ps.add("name", tr("Name"), p.model.empty() ? p.name : p.model, true);
    ps.add("type", tr("Type"), p.type);
    ps.add("manufacturer", tr("Manufacturer"), p.manufacturer);
    ps.add("serial", tr("Serial number"), p.serial, true);
    ps.add("technology", tr("Technology"), p.technology);
    ps.add("status", tr("Status"), p.status);
    if (p.isAdapter() && p.online >= 0) ps.add("online", tr("Plugged in"), yesNo(p.online == 1));
    if (known(p.capacity)) ps.add("charge", tr("Charge"), QStringLiteral("%1 %").arg(fmt::number(p.capacity, 0)));
    if (known(p.energyFull))
      ps.add("full", tr("Full charge"), QStringLiteral("%1 Wh").arg(fmt::number(p.energyFull, 1)));
    if (known(p.energyDesign))
      ps.add("design", tr("Design capacity"), QStringLiteral("%1 Wh").arg(fmt::number(p.energyDesign, 1)));
    if (const double w = p.wearPercent(); known(w))
      ps.add("wear", tr("Wear"), QStringLiteral("%1 %").arg(fmt::number(w, 0)));
    if (p.cycles >= 0) ps.add("cycles", tr("Charge cycles"), QString::number(p.cycles));
    if (known(p.powerW)) ps.add("rate", tr("Rate"), QStringLiteral("%1 W").arg(fmt::number(p.powerW, 1)));
    ps.add("health", tr("Health"), p.health);
    s.sub(ps.done());
  }
  return s.done();
}

lhw::ReportSection ReportBuilder::sensors() const {
  Sec s("sensors", tr("Sensors"));
  if (catalog_ == nullptr) return s.done();
  const auto& channels = catalog_->channels();
  const auto& values = catalog_->values();
  Tab t("readings", QString());
  t.col("group", tr("Group")).col("sensor", tr("Sensor")).num("value", tr("Value")).col("id", tr("Source"));
  for (size_t i = 0; i < channels.size(); i++) {
    const auto& ch = channels[i];
    const double v = i < values.size() ? values[i] : qQNaN();
    // Drives and file systems have a part of their own, which knows what not
    // to tell.
    if (!known(v) || ch.id.startsWith(QLatin1String("fs:")) || ch.id.startsWith(QLatin1String("drive:"))) continue;
    t.row({ch.group, ch.name, channelValueText(ch, v), ch.id});
  }
  s.table(t.done());
  return s.done();
}
