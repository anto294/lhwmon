#include <QLabel>
#include <QStackedWidget>

#include "MainWindow.h"
#include "ProgramsCard.h"
#include "Sampler.h"
#include "SystemProfile.h"
#include "UiTestSupport.h"

namespace {

lhw::Program program(const char* name, double cpu, uint64_t mib) {
  lhw::Program p;
  p.name = name;
  p.processes = 2;
  p.cpu = cpu;
  p.memory = mib << 20;
  return p;
}

// The names on the card, from the first.
QStringList names(const ProgramsCard& card) {
  QStringList out;
  for (const auto* l : card.findChildren<ElidedLabel*>())
    if (!l->toolTip().isEmpty()) out << l->text();
  return out;
}

bool shows(const QWidget& w, const char* text) {
  for (const auto* l : w.findChildren<QLabel*>())
    if (!l->isHidden() && l->text().contains(QString::fromUtf8(text))) return true;
  return false;
}

}  // namespace

TEST(programs_that_take_the_most_first) {
  Snapshot s;
  s.mem = lhw::MemInfo{};
  s.mem->total = uint64_t{8} << 30;
  auto list = std::make_shared<lhw::ProgramList>();
  list->programs = {program("idle", 0, 0),       program("editor", 1.5, 900), program("browser", 40.25, 3000),
                    program("music", 0.4, 120),  program("shell", 0.1, 20),   program("compiler", 55, 400),
                    program("<b>odd</b>", 2, 10)};
  list->programs.push_back(program("", 3, 0));
  list->programs.back().kernel = true;
  s.programs = list;

  ProgramsCard cpu(ProgramsCard::Of::Processor), memory(ProgramsCard::Of::Memory);
  CHECK(shows(cpu, "Looking"));
  cpu.onSnapshot(Snapshot());  // nobody has looked yet
  CHECK(shows(cpu, "Looking"));
  cpu.onSnapshot(s);
  memory.onSnapshot(s);
  CHECK(names(cpu) == (QStringList{"compiler", "browser", "Linux kernel", "<b>odd</b>", "editor"}));
  CHECK(names(memory) == (QStringList{"browser", "editor", "compiler", "music", "shell"}));
  CHECK(shows(cpu, "55.0 %") && shows(cpu, "40.3 %"));
  CHECK(shows(memory, "2.9 GiB"));
  CHECK(!shows(cpu, "Looking"));

  // Fewer than there is room for; and before the loads are known, those of before stay.
  auto few = std::make_shared<lhw::ProgramList>();
  few->programs = {program("browser", 12, 3000)};
  few->all = false;
  s.programs = few;
  cpu.onSnapshot(s);
  CHECK(names(cpu) == QStringList{"browser"});
  CHECK(shows(cpu, "only your own"));
  auto unknown = std::make_shared<lhw::ProgramList>();
  unknown->programs = {program("browser", qQNaN(), 3000)};
  s.programs = unknown;
  cpu.onSnapshot(s);
  CHECK(names(cpu) == QStringList{"browser"});
}

// Going through every process costs: only while the card is in sight.
TEST(programs_are_read_for_who_looks) {
  test::clearSettings();
  test::Machine m;
  m.root.put("/proc/1/stat", "1 (systemd) S 0 1 1 0 -1 4194560 5 6 7 8 10 10 3 4 20 0 1 0 5 1000 200");
  m.root.put("/proc/1/statm", "900 300 100 1 0 1 0");
  m.root.put("/proc/stat", "cpu  100 0 50 900 0 0 0 0 0 0\ncpu0 100 0 50 900 0 0 0 0 0 0");
  const SystemProfile profile = SystemProfile::read(m.fs, lhw::IdDatabase(), lhw::IdDatabase());
  auto owned = std::make_unique<Sampler>(m.fs, m.chips);
  Sampler* sampler = owned.get();
  int with = 0, without = 0;
  MainWindow w(profile, std::move(owned));
  QObject::connect(sampler, &Sampler::sampled, &w, [&](const Snapshot& s) { (s.programs ? with : without)++; });
  w.show();
  sampler->start(30);
  CHECK(test::waitFor([&] { return without > 2; }));
  CHECK_EQ(with, 0);
  CHECK(w.showPage(QStringLiteral("memory")));
  CHECK(test::waitFor([&] { return with > 2; }));
  // Another page, another tab, or no window at all.
  const auto stops = [&] {
    without = 0;
    if (!test::waitFor([&] { return without > 1; })) return false;
    with = 0;
    return test::waitFor([&] { return without > 4; }) && with == 0;
  };
  CHECK(w.showPage(QStringLiteral("memory/details")) || w.showPage(QStringLiteral("summary")));
  CHECK(stops());
  CHECK(w.showPage(QStringLiteral("processor")));
  CHECK(test::waitFor([&] { return with > 2; }));
  w.hide();
  CHECK(stops());
}
