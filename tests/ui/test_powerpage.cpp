#include <sys/stat.h>
#include <unistd.h>

#include <QComboBox>
#include <QLabel>
#include <QPushButton>
#include <QSpinBox>

#include "ChargeDialog.h"
#include "PowerPage.h"
#include "Privileges.h"
#include "SystemProfile.h"
#include "UiTestSupport.h"
#include "Widgets.h"

namespace {

const std::string kBattery = "/sys/class/power_supply/BAT0/";

// As root (package builders in a container) the helper refuses a test
// tree: those builds skip what needs it.
bool root() { return ::geteuid() == 0; }

struct Laptop {
  test::FakeRoot tree;
  lhw::SysFs fs{tree.root()};
  SystemProfile profile;
  Privileges privileges;
  PowerPage page{profile, &privileges};

  Laptop() {
    tree.put(kBattery + "type", "Battery");
    tree.put(kBattery + "status", "Not charging");
    tree.put(kBattery + "capacity", "79");
    tree.put(kBattery + "charge_control_start_threshold", "0");
    tree.put(kBattery + "charge_control_end_threshold", "100");
  }
  void read() {
    Snapshot s;
    s.supplies = lhw::readPowerSupplies(fs);
    page.onSnapshot(s);
  }
  std::string file(const char* name) const { return lhw::trim(fs.readText(kBattery + name).value_or("")); }
  QPushButton* button() const { return page.findChild<QPushButton*>(); }
  bool shows(const QString& text) const {
    for (const QLabel* l : page.findChildren<QLabel*>())
      if (!l->isHidden() && l->text().contains(text)) return true;
    return false;
  }
};

lhw::PowerSupply battery(int start, int end, const char* types = "") {
  lhw::PowerSupply p;
  p.name = "BAT0";
  p.type = "Battery";
  p.chargeStart = start;
  p.chargeEnd = end;
  p.chargeTypes = lhw::parseChoices(types);
  return p;
}

}  // namespace

TEST(charge_dialog_with_two_limits) {
  ChargeDialog dialog(battery(0, 100), false);
  auto* limit = dialog.findChild<WrapCheckBox*>();
  const auto spins = dialog.findChildren<QSpinBox*>();
  CHECK_EQ(spins.size(), 2);
  QSpinBox *end = spins[0], *start = spins[1];
  // No limit yet, and the usual one is offered.
  CHECK(!limit->isChecked() && !end->isEnabled() && !start->isEnabled());
  CHECK(dialog.plan() == (lhw::ChargePlan{"", 0, 100}));
  limit->setChecked(true);
  CHECK(end->isEnabled() && start->isEnabled());
  CHECK(dialog.plan() == (lhw::ChargePlan{"", 75, 80}));
  // The start follows the end, as far below it as it was.
  start->setValue(60);
  end->setValue(90);
  CHECK(dialog.plan() == (lhw::ChargePlan{"", 70, 90}));
  end->setValue(40);
  CHECK(dialog.plan() == (lhw::ChargePlan{"", 20, 40}));
  start->setValue(40);
  CHECK(dialog.plan() == (lhw::ChargePlan{"", 35, 40}));

  // The limits in use are those shown first.
  const ChargeDialog again(battery(50, 60), true);
  CHECK(again.plan() == (lhw::ChargePlan{"", 50, 60}));
  // A laptop with an end alone.
  const ChargeDialog alone(battery(-1, 80), true);
  CHECK_EQ(alone.findChildren<QSpinBox*>().size(), 1);
  CHECK(alone.plan() == (lhw::ChargePlan{"", -1, 80}));
}

TEST(charge_dialog_with_profiles) {
  // Dell: the limits belong to one of the profiles.
  ChargeDialog dell(battery(50, 90, "Trickle Fast Standard [Adaptive] Custom"), true);
  CHECK(dell.findChild<WrapCheckBox*>() == nullptr);
  auto* type = dell.findChild<QComboBox*>();
  CHECK_EQ(type->count(), 5);
  CHECK(dell.plan() == (lhw::ChargePlan{"Adaptive", -1, -1}));
  CHECK(!dell.findChild<QSpinBox*>()->isEnabled());
  type->setCurrentIndex(type->findData(QStringLiteral("Custom")));
  CHECK(dell.findChild<QSpinBox*>()->isEnabled());
  CHECK(dell.plan() == (lhw::ChargePlan{"Custom", 50, 90}));
  // IdeaPad: profiles and no limit.
  ChargeDialog ideapad(battery(-1, -1, "[Standard] Long_Life"), true);
  CHECK(ideapad.findChild<QSpinBox*>() == nullptr);
  type = ideapad.findChild<QComboBox*>();
  type->setCurrentIndex(1);
  CHECK(ideapad.plan() == (lhw::ChargePlan{"Long_Life", -1, -1}));
}

TEST(charge_limit_is_set_by_the_helper) {
  if (root()) return;
  Laptop l;
  l.read();
  CHECK(l.button() != nullptr);
  CHECK(!l.shows(QStringLiteral("charges from")));
  l.privileges.startHelper({LHWMON_HELPER_PATH, "--root", l.tree.root()});
  CHECK(test::waitFor([&l] { return l.privileges.state() == Privileges::State::Elevated; }));
  l.page.setCharge(QStringLiteral("BAT0"), {"", 75, 80});
  CHECK(!l.button()->isEnabled());  // one change at a time
  l.page.setCharge(QStringLiteral("BAT0"), {"", 40, 50});
  CHECK(test::waitFor([&l] { return l.button()->isEnabled(); }));
  CHECK_EQ(l.file("charge_control_start_threshold"), std::string("75"));
  CHECK_EQ(l.file("charge_control_end_threshold"), std::string("80"));
  l.read();
  CHECK(l.shows(QStringLiteral("charges from 75 % to 80 %")));

  // Refused: it is said, and the limits are those of before.
  const std::string end = l.tree.root() + kBattery + "charge_control_end_threshold";
  CHECK_EQ(::chmod(end.c_str(), 0444), 0);
  l.page.setCharge(QStringLiteral("BAT0"), {"", 85, 90});
  CHECK(test::waitFor([&l] { return l.button()->isEnabled(); }));
  CHECK(l.shows(QStringLiteral("did not take it")));
  CHECK_EQ(l.file("charge_control_start_threshold"), std::string("75"));
  // Taken again: nothing to say.
  CHECK_EQ(::chmod(end.c_str(), 0644), 0);
  l.page.setCharge(QStringLiteral("BAT0"), {"", 0, 100});
  CHECK(test::waitFor([&l] { return l.button()->isEnabled(); }));
  CHECK(!l.shows(QStringLiteral("did not take it")));
  l.read();
  CHECK(!l.shows(QStringLiteral("charges from")));
  CHECK_EQ(l.file("charge_control_end_threshold"), std::string("100"));
}

TEST(charge_limit_without_a_helper) {
  if (root()) return;
  Laptop l;
  l.read();
  // This program has none next to it: said by the window, and all is as before.
  QString said;
  QObject::connect(&l.privileges, &Privileges::failed, &l.page, [&said](const QString& why) { said = why; });
  l.page.setCharge(QStringLiteral("BAT0"), {"", 75, 80});
  CHECK(!said.isEmpty());
  CHECK(l.button()->isEnabled());
  CHECK_EQ(l.file("charge_control_end_threshold"), std::string("100"));
}

TEST(charge_limit_waits_for_the_access) {
  if (root()) return;
  Laptop l;
  l.read();
  // Asked for while the password is being typed: done once it is there.
  l.privileges.startHelper(
      {"/bin/sh", "-c", "sleep 0.3; exec \"$0\" --root \"$1\"", LHWMON_HELPER_PATH, l.tree.root()});
  CHECK(l.privileges.state() == Privileges::State::Starting);
  l.page.setCharge(QStringLiteral("BAT0"), {"", 75, 80});
  CHECK_EQ(l.file("charge_control_end_threshold"), std::string("100"));
  CHECK(test::waitFor([&l] { return l.button()->isEnabled(); }));
  CHECK_EQ(l.file("charge_control_end_threshold"), std::string("80"));
  l.privileges.lock();
  // Not granted: nothing is left waiting.
  l.privileges.startHelper({"/bin/false"});
  l.page.setCharge(QStringLiteral("BAT0"), {"", 40, 50});
  CHECK(!l.button()->isEnabled());
  CHECK(test::waitFor([&l] { return l.button()->isEnabled(); }));
  CHECK_EQ(l.file("charge_control_end_threshold"), std::string("80"));
}

TEST(charge_limit_only_where_there_is_one) {
  Laptop l;
  for (const char* f : {"charge_control_start_threshold", "charge_control_end_threshold"})
    std::filesystem::remove(l.tree.root() + kBattery + f);
  l.read();
  CHECK(l.button() == nullptr);
}
