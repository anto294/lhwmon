#include <QLabel>

#include "BoardPage.h"
#include "Channels.h"
#include "PowerPage.h"
#include "ProcessorPage.h"
#include "Report.h"
#include "ReportBuilder.h"
#include "SensorPrefs.h"
#include "SummaryPage.h"
#include "SystemProfile.h"
#include "UiTestSupport.h"

using test::Machine;

// Everything on this machine that says whose it is, or which one it is, in
// every place the kernel puts it. None of it may be in a private report.
TEST(report_private_names_nobody) {
  Machine m;
  SystemProfile p = SystemProfile::read(m.fs, lhw::IdDatabase(), lhw::IdDatabase());
  p.kernel.hostname = "pc-di-mario";
  lhw::Drive d;
  d.name = "nvme0n1";
  d.model = "Samsung SSD 990 PRO 1TB";
  d.serial = "S6B0NX0T123456X";
  d.wwid = "eui.0025384b31b5d0c1";
  d.transport = "NVMe";
  lhw::Volume luks;
  luks.name = "nvme0n1p2";
  luks.fsUuid = "3f0c1e2d-1234-4bcd-9ef0-0123456789ab";
  lhw::Volume root;
  root.name = "dm-0";
  root.layer = "crypt";
  root.mapper = "luks-3f0c1e2d-1234-4bcd-9ef0-0123456789ab";
  root.mountpoints = {"/", "/home/mario/Archivio"};
  luks.children.push_back(root);
  lhw::Volume group;
  group.name = "dm-1";
  group.layer = "lvm";
  group.mapper = "vg_mario-dati";
  group.fsLabel = "Dati di Mario";
  group.mountpoints = {"/run/media/mario/Dati di Mario"};
  d.volumes = {luks, group};
  p.drives = {d};
  p.filesystems = lhw::mountedFilesystems(p.drives);
  lhw::BootEntry boot;
  boot.number = 3;
  boot.description = "UEFI Samsung SSD 990 PRO 1TB S6B0NX0T123456X 1";
  boot.partition = "7c1a2b3c-aaaa-bbbb-cccc-0123456789ab";
  p.firmware.uefi = true;
  p.firmware.bootEntries = {boot};
  lhw::NetInterface usb;
  usb.name = "enxa0cec8123456";
  usb.mac = "a0:ce:c8:12:34:56";
  usb.physical = true;
  p.networks = {usb};

  Snapshot s = m.snapshot();
  s.nets.resize(1);
  s.nets[0].name = usb.name;
  s.nets[0].rate.rxBps = 1000;
  s.nets[0].addresses = {{false, "192.168.1.77", 24, "private"}};
  s.dns = {"192.168.1.250"};
  s.filesystems.resize(p.filesystems.size());
  lhw::PowerSupply headset;
  headset.name = "hid-04:52:c7:11:22:33-battery";
  headset.model = "Cuffie di Mario";
  headset.type = "Battery";
  headset.scope = "Device";
  headset.capacity = 70;
  s.supplies = {headset};
  // The same headset, as a sensor.
  lhw::Chip chip;
  chip.name = "hid_04:52:c7:11:22:33_battery";
  chip.id = chip.name + "@hid-04:52:c7:11:22:33-battery";
  chip.displayName = "Hid_04:52:c7:11:22:33_battery";
  lhw::Sensor volts;
  volts.id = chip.id + "/in0";
  volts.attr = "in0";
  volts.label = "Voltage 0";
  volts.kind = lhw::SensorKind::Voltage;
  chip.sensors = {volts};
  m.chips.push_back(chip);
  s.sensors.push_back(3.9);
  s.rawSensors.push_back(3.9);

  SensorPrefs prefs(QStringLiteral("test"));
  ChannelCatalog catalog(p, m.chips, &prefs);
  catalog.update(s);
  const lhw::Report report = ReportBuilder(p, &s, &catalog).build();
  for (const auto format : {lhw::ReportFormat::Text, lhw::ReportFormat::Json, lhw::ReportFormat::Html}) {
    const std::string text = lhw::renderReport(report, format, ReportBuilder::options(true));
    for (const char* secret : {"mario", "Mario", "S6B0NX0T123456X", "0025384b31b5d0c1", "0123456789ab", "a0cec8123456",
                               "a0:ce:c8", "04:52:c7", "192.168.1.77", "192.168.1.250"}) {
      if (text.find(secret) == std::string::npos) continue;
      const size_t at = text.find(secret);
      throw test::Failure{std::string("a private report says \"") + secret + "\": …" +
                          text.substr(at > 60 ? at - 60 : 0, 140)};
    }
    // What a report is for is still there.
    for (const char* wanted : {"Samsung SSD 990 PRO 1TB", "dm-0 (crypt)", "enx", "Boot0003"})
      CHECK(text.find(wanted) != std::string::npos);
    const std::string full = lhw::renderReport(report, format, ReportBuilder::options(false));
    for (const char* wanted : {"pc-di-mario", "S6B0NX0T123456X", "Cuffie di Mario", "enxa0cec8123456", "vg_mario-dati"})
      CHECK(full.find(wanted) != std::string::npos);
  }
}

// SMBIOS writes a day with the month first: left as it is, most people would
// read another one.
TEST(firmware_date_in_words) {
  Machine m;
  SystemProfile p;
  p.dmi.biosDate = "09/11/2026";
  const QString day = BoardPage::firmwareDate(p.dmi.biosDate);
  CHECK(day.contains(QStringLiteral("11")) && day.contains(QStringLiteral("2026")) && !day.contains(QLatin1Char('/')));
  CHECK_EQ(BoardPage::firmwareDate("some day").toStdString(), std::string("some day"));
  const SummaryPage page(p, m.chips);
  int said = 0;
  for (const auto* label : page.findChildren<QLabel*>()) said += label->text() == day ? 1 : 0;
  CHECK_EQ(said, 1);
  const Snapshot s = m.snapshot();
  SensorPrefs prefs(QStringLiteral("test"));
  const ChannelCatalog catalog(p, m.chips, &prefs);
  const std::string text =
      lhw::renderReport(ReportBuilder(p, &s, &catalog).build(), lhw::ReportFormat::Text, ReportBuilder::options(false));
  CHECK(text.find(day.toStdString()) != std::string::npos);
  CHECK(text.find("09/11") == std::string::npos);
}

// What the processor favours is said in words, as on the Power page.
TEST(energy_preference_in_words) {
  SystemProfile p;
  p.cpuPower.epp = "balance_performance";
  p.cpuPower.epps = {"performance", "balance_performance"};
  bool said = false;
  for (const auto& section : ProcessorPage::sections(p))
    for (const auto& row : section.rows)
      said = said || row.value.startsWith(QStringLiteral("Balanced, favour performance (balance_performance)"));
  CHECK(said);
  CHECK_EQ(PowerPage::energyPreferenceText("132").toStdString(), std::string("132"));
}
