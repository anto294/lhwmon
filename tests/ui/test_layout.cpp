// Every page at the smallest size of the window: nothing may scroll sideways,
// lie on its neighbour or be cut short, in English and in Italian (whose
// texts are longer), in both modes.
//
// That depends on the font, so it runs only where LHWMON_LAYOUT_TEST is set:
// in the project's own checks, with a wide one (DejaVu Sans).

#include <QAbstractButton>
#include <QAbstractScrollArea>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDateTime>
#include <QDialog>
#include <QLabel>
#include <QLayout>
#include <QLineEdit>
#include <QScrollBar>
#include <QStackedWidget>
#include <QToolButton>
#include <QTranslator>
#include <functional>
#include <utility>

#include "AboutDialog.h"
#include "AlertManager.h"
#include "AlertsPage.h"
#include "Channels.h"
#include "ChargeDialog.h"
#include "GraphsPage.h"
#include "LoggingPage.h"
#include "MainWindow.h"
#include "Sampler.h"
#include "SensorLogger.h"
#include "SensorPrefs.h"
#include "SensorsPage.h"
#include "SystemProfile.h"
#include "Theme.h"
#include "UiTestSupport.h"
#include "Widgets.h"

namespace {

// A computer where everything has a long name.
struct Wordy {
  test::Machine m;
  SystemProfile profile;
  std::unique_ptr<Sampler> sampler;

  Wordy() {
    const auto put = [this](const std::string& path, const std::string& text) { m.root.put(path, text); };
    for (int n = 0; n < 8; n++) {
      const std::string cpu = "/sys/devices/system/cpu/cpu" + std::to_string(n);
      put(cpu + "/topology/physical_package_id", "0");
      put(cpu + "/topology/core_id", std::to_string(n / 2));
      put(cpu + "/topology/core_cpus_list", std::to_string(n / 2 * 2) + "," + std::to_string(n / 2 * 2 + 1));
      put(cpu + "/cpufreq/scaling_cur_freq", "4762528");
      put(cpu + "/cpufreq/cpuinfo_max_freq", "4762528");
    }
    const std::string freq = "/sys/devices/system/cpu/cpu0/cpufreq/";
    put(freq + "scaling_governor", "powersave");
    put(freq + "scaling_available_governors", "performance powersave");
    put(freq + "energy_performance_preference", "balance_performance");
    put(freq + "energy_performance_available_preferences",
        "default performance balance_performance balance_power power");
    for (const char* flaw : {"spectre_v1", "spectre_v2", "spec_store_bypass", "reg_file_data_sampling", "meltdown",
                             "indirect_target_selection", "tsa", "gather_data_sampling"})
      put(std::string("/sys/devices/system/cpu/vulnerabilities/") + flaw,
          "Mitigation: Retpolines; IBPB: conditional; STIBP: disabled; RSB filling; PBRSB-eIBRS: Not affected");
    put("/proc/cpuinfo",
        "processor : 0\nvendor_id : AuthenticAMD\ncpu family : 25\nmodel : 97\n"
        "model name : AMD Ryzen Threadripper PRO 7995WX 96-Cores Processor\nflags : fpu sse sse2 avx avx2 fma aes\n");
    put("/proc/meminfo", "MemTotal: 1056784124 kB\nMemAvailable: 12345678 kB\nSwapTotal: 8388604 kB\nSwapFree: 1 kB");
    put("/proc/uptime", "31536000.50 1000.00");
    put("/proc/loadavg", "128.50 96.25 64.12 12/3456 7890");
    put("/etc/os-release", "NAME=\"openSUSE Tumbleweed-Slowroll\"\nPRETTY_NAME=\"openSUSE Tumbleweed-Slowroll\"\n");
    put("/proc/sys/kernel/osrelease", "7.3.9-200.fc45.x86_64+debug");
    put("/proc/sys/kernel/hostname", "a-computer-with-a-long-host-name");
    put("/proc/cmdline", "BOOT_IMAGE=/vmlinuz-linux root=UUID=0a1b2c3d-0000-1111-2222-333344445555 rw quiet splash");
    put("/proc/modules",
        "snd_hda_codec_realtek_a_long_name 212992 1 snd_hda_intel,snd_hda_codec,snd_hda_core,snd_pcm, Live 0x0\n"
        "nvidia_modeset 1589248 12 nvidia_drm,nvidia_uvm, Live 0x0 (POE)\n");
    put("/sys/module/nvidia_modeset/version", "610.42.01-release-candidate");
    put("/sys/class/dmi/id/board_vendor", "Micro-Star International Co., Ltd.");
    put("/sys/class/dmi/id/board_name", "MPG X670E CARBON WIFI (MS-7D70) SPECIAL EDITION");
    const std::string disk = "/sys/devices/pci0000:00/ata1/host0/target0:0:0/0:0:0:0/block/sda";
    put(disk + "/size", "39063650304");
    put(disk + "/dev", "8:0");
    put(disk + "/device/model", "WDC WUH722020BLE6L4 ULTRASTAR");
    put(disk + "/device/vendor", "ATA");
    put(disk + "/queue/rotational", "1");
    put(disk + "/stat", "100 0 800 10 0 0 0 0 0 10 10");
    put(disk + "/sda1/partition", "1");
    put(disk + "/sda1/dev", "8:1");
    put(disk + "/sda1/size", "39063648256");
    m.root.link("/sys/block/sda", disk);
    put("/run/udev/data/b8:0", "E:ID_SERIAL_SHORT=2TG0AAAAAAAAAAAAAAAA\nE:ID_PART_TABLE_TYPE=gpt");
    put("/run/udev/data/b8:1", "E:ID_FS_TYPE=ext4\nE:ID_FS_LABEL=Everything I ever photographed");
    m.root.mkdir("/run/media/somebody/Everything I ever photographed");
    put("/proc/self/mounts", "/dev/sda1 /run/media/somebody/Everything\\040I\\040ever\\040photographed ext4 rw 0 0");
    for (const char* name : {"enp5s0f1np1", "wlp0s20f3"}) {
      const std::string net = std::string("/sys/class/net/") + name;
      put(net + "/ifindex", "2");
      put(net + "/operstate", "up");
      put(net + "/speed", "2500");
      put(net + "/address", "02:00:00:00:00:01");
      put(net + "/statistics/rx_bytes", "123456789012");
      put(net + "/statistics/tx_bytes", "12345678901");
      m.root.mkdir(net + "/device");
    }
    m.root.mkdir("/sys/class/net/wlp0s20f3/wireless");
    const std::string battery = "/sys/class/power_supply/BAT0/";
    for (const auto& [file, text] :
         std::initializer_list<std::pair<const char*, const char*>>{{"type", "Battery"},
                                                                    {"status", "Discharging"},
                                                                    {"capacity", "73"},
                                                                    {"manufacturer", "SMP-SANYO"},
                                                                    {"energy_now", "41230000"},
                                                                    {"energy_full", "56480000"},
                                                                    {"energy_full_design", "57000000"},
                                                                    {"power_now", "12340000"},
                                                                    {"cycle_count", "312"},
                                                                    {"charge_types", "Fast Standard [Custom]"},
                                                                    {"charge_control_start_threshold", "75"},
                                                                    {"charge_control_end_threshold", "80"},
                                                                    {"technology", "Li-poly"}})
      put(battery + file, text);

    const lhw::IdDatabase none;
    profile = SystemProfile::read(m.fs, none, none);
    for (int slot = 0; slot < 4; slot++) {
      lhw::MemoryModule module;
      module.device = "1-005" + std::to_string(slot);
      module.slot = slot;
      module.type = "DDR4";
      module.formFactor = "UDIMM";
      module.sizeBytes = uint64_t{32} << 30;
      module.manufacturer = "G.Skill International Enterprise";
      module.partNumber = "F4-3600C16-32GTZNC-RIPJAWS";
      module.jedec.speed = 2666;
      module.xmp.push_back(module.jedec);
      module.hasXmp = true;
      profile.modules.push_back(module);
    }
    sampler = std::make_unique<Sampler>(m.fs, m.chips);
    sampler->attachGpus(profile.gpuDetails);
    sampler->attachDrives(profile.drives, profile.filesystems);
    sampler->attachNetworks(profile.networks);
    std::vector<std::string> pciSlots;
    for (const auto& d : profile.pciDevices) pciSlots.push_back(d.addr.slot);
    sampler->attachDevices(pciSlots, {}, nullptr);
  }
};

QString nameOf(const QWidget* w) {
  const QString text = w->property("text").toString().simplified().left(40);
  return QString::fromLatin1(w->metaObject()->className()) + (text.isEmpty() ? QString() : " \"" + text + '"');
}

bool holds(const QLayout* layout, const QWidget* w) {
  for (int i = 0; layout && i < layout->count(); i++) {
    QLayoutItem* item = layout->itemAt(i);
    if (item->widget() == w || holds(item->layout(), w)) return true;
  }
  return false;
}

// What is wrong on what can be seen of `window` now.
QStringList faults(const QWidget& window) {
  QStringList out;
  for (const auto* w : window.findChildren<QWidget*>()) {
    if (!w->isVisible()) continue;
    if (const auto* area = qobject_cast<const QAbstractScrollArea*>(w);
        area && area->horizontalScrollBar()->maximum() > 0)
      out << QStringLiteral("%1 scrolls sideways by %2").arg(nameOf(w)).arg(area->horizontalScrollBar()->maximum());
    const QWidget* parent = w->parentWidget();
    if (!parent || !holds(parent->layout(), w)) continue;
    const QString text = w->property("text").toString();
    if (qobject_cast<const QAbstractButton*>(w) && !qobject_cast<const WrapCheckBox*>(w) && !text.isEmpty() &&
        w->width() < w->sizeHint().width())
      out << QStringLiteral("%1 has %2 of the %3 it needs").arg(nameOf(w)).arg(w->width()).arg(w->sizeHint().width());
    if (const auto* l = qobject_cast<const QLabel*>(w); l && !text.isEmpty() && !qobject_cast<const ElidedLabel*>(w)) {
      if (!l->wordWrap() && l->width() + 1 < l->minimumSizeHint().width()) out << nameOf(w) + QStringLiteral(" is cut");
      if (l->wordWrap() && l->height() + 2 < l->heightForWidth(l->width()))
        out << nameOf(w) + QStringLiteral(" lacks its last lines");
    }
    for (const auto* next : parent->findChildren<QWidget*>(Qt::FindDirectChildrenOnly)) {
      if (next <= w || !next->isVisible() || !holds(parent->layout(), next)) continue;
      const QRect both = w->geometry().intersected(next->geometry());
      if (both.width() > 1 && both.height() > 1) out << QStringLiteral("%1 lies on %2").arg(nameOf(w), nameOf(next));
    }
  }
  return out;
}

// How wide a page is in the smallest window.
constexpr int kPageWidth = 674;

int tell(const char* language, const std::string& where, const QStringList& wrong) {
  for (const QString& fault : wrong)
    std::cout << "  " << language << ", " << where << ": " << fault.toStdString() << "\n";
  return static_cast<int>(wrong.size());
}

// A page or dialog by itself, as wide as it can be there.
int faultsOf(const char* language, const std::string& where, QWidget& w, int width = kPageWidth) {
  w.resize(width, 700);
  w.show();
  test::waitFor([] { return false; }, 60);
  QStringList wrong = faults(w);
  if (w.width() > width) wrong << QStringLiteral("needs %1 instead of %2").arg(w.width()).arg(width);
  return tell(language, where, wrong);
}

// A dialog as it opens, of the size it gives itself.
int faultsOfDialog(const char* language, const std::string& where, QDialog& d) {
  d.show();
  test::waitFor([] { return false; }, 60);
  return tell(language, where, faults(d));
}

// What a window that has just been opened does not show.
int faultsOfOtherStates(const char* language) {
  int found = 0;
  test::Machine m;
  SystemProfile profile;
  SensorPrefs prefs(QStringLiteral("test"));
  ChannelCatalog catalog(profile, m.chips, &prefs);
  Snapshot s = m.snapshot();
  s.cpuTotal = 50;
  catalog.update(s);

  SensorLogger logger(&catalog, QStringLiteral("test"));
  LogSettings settings = logger.settings();
  settings.directory = QString::fromStdString(m.root.root()) + QStringLiteral("/a folder/for the recordings of lhwmon");
  logger.setSettings(settings);
  {
    LoggingPage page(&catalog, &logger);
    page.setExpert(true);
    CHECK(logger.start());
    found += faultsOf(language, "logging, recording", page);
    s = m.snapshot(5);
    s.msecsSinceEpoch = QDateTime::currentMSecsSinceEpoch() + 1000;
    s.cpuTotal = 60;
    catalog.update(s);
    logger.onSnapshot();
    logger.stop();
    found += faultsOf(language, "logging, recorded", page);
  }
  {
    GraphsPage page(&catalog, &prefs, QStringLiteral("test"));
    page.openRecording({logger.path()});
    CHECK(test::waitFor([&page] { return page.showsRecording(); }));
    found += faultsOf(language, "graphs, a recording", page);
  }
  const std::pair<const char*, std::pair<int, int>> batteries[] = {
      {"", {75, 80}}, {"Trickle Fast Standard Adaptive [Custom]", {50, 90}}, {"Standard [Long_Life]", {-1, -1}}};
  for (const auto& [types, limits] : batteries) {
    lhw::PowerSupply p;
    p.type = "Battery";
    p.chargeTypes = lhw::parseChoices(types);
    p.chargeStart = limits.first;
    p.chargeEnd = limits.second;
    ChargeDialog dialog(p, false);
    found += faultsOf(language, std::string("charge dialog ") + types, dialog, dialog.minimumWidth());
    ChargeDialog open(p, true);
    found += faultsOfDialog(language, std::string("charge dialog, open ") + types, open);
  }
  {
    AboutDialog dialog;
    found += faultsOfDialog(language, "about", dialog);
  }
  AlertManager alerts(&catalog, &logger, QStringLiteral("test"));
  for (const bool expert : {false, true}) {
    AlertDialog dialog(&alerts, &catalog, {}, expert);
    found += faultsOfDialog(language, expert ? "alert dialog, expert" : "alert dialog", dialog);
    // Longer texts while it is open: the longest name, everything it may do.
    auto* channel = dialog.findChild<QComboBox*>();
    int longest = 0;
    for (int i = 0; i < channel->count(); i++)
      if (channel->itemText(i).size() > channel->itemText(longest).size()) longest = i;
    channel->setCurrentIndex(longest);
    for (auto* box : dialog.findChildren<QCheckBox*>()) box->setChecked(true);
    for (auto* line : dialog.findChildren<QLineEdit*>())
      if (line->isEnabled()) line->setText(QStringLiteral("notify-send"));
    test::waitFor([] { return false; }, 60);
    found += tell(language, "alert dialog, long texts", faults(dialog));
  }
  for (const lhw::Sensor& sensor : m.chips.front().sensors) {
    SensorDialog dialog(m.chips.front(), sensor, {}, 45);
    found += faultsOfDialog(language, "sensor dialog", dialog);
  }
  return found;
}

// Goes to every tab of every page, and says where it is.
void everyTab(MainWindow& w, bool expert, const std::function<void(const std::string&)>& look) {
  const auto* stack = w.findChild<QStackedWidget*>();
  w.setExpert(expert);
  for (const QString& id : MainWindow::pageIds()) {
    CHECK(w.showPage(id));
    auto* page = qobject_cast<TabbedPage*>(stack->currentWidget());
    QList<QToolButton*> tabs;
    if (page) {
      for (auto* b : page->findChildren<QToolButton*>(QStringLiteral("PageTab")))
        if (b->isVisible() && b->parentWidget()->parentWidget() == page) tabs << b;
    }
    for (int t = 0; t < std::max<int>(1, static_cast<int>(tabs.size())); t++) {
      if (!tabs.isEmpty()) tabs[t]->click();
      test::waitFor([] { return false; }, 30);
      look((expert ? "expert, " : "basic, ") + id.toStdString() +
           (tabs.isEmpty() ? std::string() : "/" + tabs[t]->text().toStdString()));
    }
  }
}

bool saysSomething(const QLayout* layout) {
  for (int i = 0; layout && i < layout->count(); i++) {
    QLayoutItem* item = layout->itemAt(i);
    const auto* w = item->widget();
    if (w && w->isVisible() && !w->size().isEmpty() && (!w->layout() || saysSomething(w->layout()))) return true;
    if (saysSomething(item->layout())) return true;
  }
  return false;
}

int faultsOfEveryPage(const char* language) {
  Wordy f;
  // From an AppImage there is more to set.
  f.m.root.put("/lhwmon.AppImage", "");
  qputenv("APPIMAGE", QByteArray::fromStdString(f.m.root.root() + "/lhwmon.AppImage"));
  Sampler* sampler = f.sampler.get();
  MainWindow w(f.profile, std::move(f.sampler));
  w.resize(w.minimumSize());
  w.show();
  sampler->start(100);
  test::waitFor([] { return false; }, 600);
  qunsetenv("APPIMAGE");
  int found = faultsOfOtherStates(language);
  for (const bool expert : {false, true})
    everyTab(w, expert, [&](const std::string& where) {
      QStringList wrong = faults(w);
      if (!wrong.isEmpty()) {  // or not settled yet: a page may take a few rounds to find its height
        test::waitFor([] { return false; }, 300);
        wrong = faults(w);
      }
      found += tell(language, where, wrong);
    });
  return found;
}

}  // namespace

TEST(layout_of_every_page_at_the_smallest_size) {
  if (qEnvironmentVariableIsEmpty("LHWMON_LAYOUT_TEST")) return;
  // Its value: the size of the text, in points.
  QFont font = QApplication::font();
  const QFont before = font;
  font.setPointSizeF(std::max(6.0, qgetenv("LHWMON_LAYOUT_TEST").toDouble()));
  QApplication::setFont(font);
  theme::apply(*qApp, lhw::ThemeChoice::Dark);
  CHECK_EQ(faultsOfEveryPage("English"), 0);
  QTranslator italian;
  CHECK(italian.load(QStringLiteral(LHWMON_ITALIAN)));
  QCoreApplication::installTranslator(&italian);
  const int found = faultsOfEveryPage("Italian");
  QCoreApplication::removeTranslator(&italian);
  QApplication::setFont(before);
  CHECK_EQ(found, 0);
}

// Of a computer that tells little of itself, or no more than every kernel
// does: no title with nothing under it.
TEST(no_card_is_empty) {
  test::Machine m;
  const test::FakeRoot container;
  const lhw::SysFs bare(container.root());
  const lhw::IdDatabase none;
  for (const test::FakeRoot* root : {&std::as_const(m.root), &container}) {
    root->put("/proc/meminfo", "MemTotal: 16000000 kB\nMemFree: 8000000 kB\nMemAvailable: 9000000 kB\n");
    root->put("/proc/uptime", "3600.50 1000.00");
    root->put("/proc/loadavg", "0.50 0.25 0.12 1/345 6789");
    root->put("/proc/sys/kernel/hostname", "computer");
  }
  int found = 0;
  for (const bool any : {true, false}) {
    const lhw::SysFs& fs = any ? m.fs : bare;
    SystemProfile profile = SystemProfile::read(fs, none, none);
    auto sampler = std::make_unique<Sampler>(fs, any ? m.chips : std::vector<lhw::Chip>());
    sampler->attachGpus(profile.gpuDetails);
    Sampler* reads = sampler.get();
    MainWindow w(profile, std::move(sampler));
    w.show();
    reads->start(50);
    test::waitFor([] { return false; }, 200);
    for (const bool expert : {false, true})
      everyTab(w, expert, [&](const std::string& where) {
        QStringList wrong;
        for (const auto* card : w.findChildren<SectionCard*>())
          if (card->isVisible() && !saysSomething(card->body()))
            wrong << card->findChild<ElidedLabel*>()->text() + QStringLiteral(" is empty");
        found += tell(any ? "little" : "nothing", where, wrong);
      });
  }
  CHECK_EQ(found, 0);
}
