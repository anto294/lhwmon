#include "BoardProfiles.h"
#include "TestSupport.h"

using namespace lhw;

TEST(board_profiles_are_imported_and_well_formed) {
  CHECK(boardProfiles().size() > 100);
  for (const auto& p : boardProfiles()) {
    CHECK(*p.vendor && *p.source && *p.chip);
    CHECK(!p.boards.empty());
    CHECK(!p.channels.empty());
    for (const auto& ch : p.channels) CHECK(ch.scale > 0);
  }
}

TEST(board_names_compare_letters_and_digits_only) {
  CHECK(boardNameMatches("TUF-GAMING-X570-PLUS", "TUF GAMING X570-PLUS"));
  CHECK(boardNameMatches("TUF-GAMING-X570-PLUS", "TUF GAMING X570-PLUS (WI-FI)"));
  CHECK(boardNameMatches("B550-VISION-D", "B550 VISION D-CF"));
  CHECK(boardNameMatches("Z390_Taichi", "Z390 Taichi"));
  CHECK(!boardNameMatches("PRIME-Z370-A", "PRIME Z370-A II"));  // another board
  CHECK(!boardNameMatches("M5A97", "M5A97 PRO"));
  CHECK(boardNameMatches("MS-7C91", "MAG B550 TOMAHAWK (MS-7C91)"));
  CHECK(!boardNameMatches("MS-7C91", "MAG B550M MORTAR (MS-7C94)"));
  CHECK(!boardNameMatches("", "anything"));
}

TEST(board_profile_is_found_by_vendor_board_and_chip) {
  const BoardProfile* p = findBoardProfile("ASUSTeK COMPUTER INC.", "PRIME Z370-A", "nct6793");
  CHECK(p != nullptr);
  CHECK_EQ(std::string(p->source), std::string("Asus/PRIME-Z370-A.conf"));
  CHECK(findBoardProfile("ASUSTeK COMPUTER INC.", "PRIME Z370-A", "nct6798") == nullptr);  // other chip
  CHECK(findBoardProfile("Gigabyte Technology Co., Ltd.", "PRIME Z370-A", "nct6793") == nullptr);
  CHECK(findBoardProfile("Micro-Star International Co., Ltd.", "MAG B550 TOMAHAWK (MS-7C91)", "nct6687") != nullptr);
}

TEST(board_profile_relabels_scales_and_ignores_channels) {
  test::FakeRoot r;
  const std::string hw = "/sys/class/hwmon/hwmon2/";
  r.put(hw + "name", "nct6793");
  r.put(hw + "in4_input", "1000");  // 1.000 V at the pin
  r.put(hw + "in4_min", "900");
  r.put(hw + "in5_input", "500");
  r.put(hw + "fan2_input", "1200");
  r.put(hw + "temp1_input", "40000");
  r.put(hw + "temp1_label", "SYSTIN");
  r.put("/sys/class/dmi/id/board_vendor", "ASUSTeK COMPUTER INC.");
  r.put("/sys/class/dmi/id/board_name", "PRIME Z370-A");
  const SysFs fs(r.root());
  const auto chips = discoverHwmon(fs);
  CHECK_EQ(chips.size(), size_t{1});
  CHECK_EQ(chips[0].profile, std::string("Asus/PRIME-Z370-A.conf"));
  const auto find = [&](const std::string& attr) -> const Sensor& {
    for (const auto& s : chips[0].sensors) {
      if (s.attr == attr) return s;
    }
    throw test::Failure{"no " + attr};
  };
  const Sensor& v12 = find("in4");
  CHECK_EQ(v12.label, std::string("ATX +12 V Voltage"));
  CHECK_NEAR(readSensor(fs, v12).value(), 12.0, 1e-9);
  CHECK_NEAR(v12.min.value(), 10.8, 1e-9);
  CHECK(find("in5").ignoredByProfile);
  CHECK_EQ(find("fan2").label, std::string("CPU_FAN Header"));
  CHECK(!find("fan2").ignoredByProfile);
}

TEST(no_profile_without_a_known_board) {
  test::FakeRoot r;
  r.put("/sys/class/hwmon/hwmon0/name", "nct6793");
  r.put("/sys/class/hwmon/hwmon0/in4_input", "1000");
  const SysFs fs(r.root());
  const auto chips = discoverHwmon(fs);
  CHECK(chips[0].profile.empty());
  CHECK_NEAR(readSensor(fs, chips[0].sensors[0]).value(), 1.0, 1e-9);
}
