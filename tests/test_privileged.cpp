#include <fcntl.h>
#include <spawn.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#include <chrono>
#include <csignal>
#include <cstring>
#include <thread>

#include "Privileged.h"
#include "Rapl.h"
#include "TestSupport.h"

using namespace lhw;
using namespace lhw::priv;

namespace {

const std::string kHw = "/sys/class/hwmon/hwmon3/";

// A Super I/O chip with two PWM channels: pwm1 automatic (mode 5), pwm2 manual.
void addFans(const test::FakeRoot& r) {
  r.put(kHw + "name", "nct6798");
  r.put(kHw + "pwm1", "77");
  r.put(kHw + "pwm1_enable", "5");
  r.put(kHw + "pwm2", "120");
  r.put(kHw + "pwm2_enable", "1");
}

int64_t value(const test::FakeRoot& r, const std::string& file) {
  return SysFs(r.root()).readInt(kHw + file).value_or(-1);
}

void mode(const test::FakeRoot& r, const std::string& file, mode_t m) {
  CHECK_EQ(::chmod((r.root() + kHw + file).c_str(), m), 0);
}

// Permissions do not stop root (package builders in a container): the tests
// that take them away have nothing to check there.
bool root() { return ::geteuid() == 0; }

}  // namespace

TEST(privileged_validation) {
  CHECK(validHwmonName("hwmon0"));
  CHECK(validHwmonName("hwmon12345"));
  CHECK(!validHwmonName("hwmon"));
  CHECK(!validHwmonName("hwmon1/../x"));
  CHECK(!validHwmonName("../hwmon1"));
  CHECK(!validHwmonName("hwmon123456"));
  CHECK(msrAllowed(0x19c));
  CHECK(msrAllowed(0xc001029b));
  CHECK(!msrAllowed(0x10));  // TSC: not on the list

  test::FakeRoot r;
  addFans(r);
  Executor ex{SysFs(r.root())};
  CHECK_EQ(ex.handle("hello 4"), std::string("ok lhwmon-helper 4"));
  CHECK(ex.handle("hello 3").rfind("err ", 0) == 0);
  CHECK_EQ(ex.handle("ping"), std::string("ok"));
  for (const char* bad :
       {"", "pwm hwmon3 1", "pwm hwmon3 1 256", "pwm hwmon3 0 10", "pwm hwmon3 33 10", "pwm hwmon3 1 -1",
        "pwm hwmon3 1 1e2", "pwm ../hwmon3 1 10", "pwm hwmon3 1 10 x", "pwm-mode hwmon3 1 8", "pwm hwmon9 1 10",
        "msr 0 0x10", "msr x 0x19c", "write /etc/shadow x", "PING"}) {
    CHECK(ex.handle(bad).rfind("err ", 0) == 0);
  }
  CHECK(!ex.controlling());  // nothing was written
  CHECK_EQ(value(r, "pwm1"), int64_t(77));
}

TEST(privileged_drive_health_requests) {
  CHECK(validNvmeName("nvme0"));
  CHECK(validNvmeName("nvme12"));
  CHECK(!validNvmeName("nvme"));
  CHECK(!validNvmeName("nvme0n1"));
  CHECK(!validNvmeName("nvme1/../../x"));
  CHECK(validScsiDiskName("sda"));
  CHECK(validScsiDiskName("sdab"));
  CHECK(!validScsiDiskName("sda1"));
  CHECK(!validScsiDiskName("sd"));
  CHECK(!validScsiDiskName("sr0"));

  test::FakeRoot r;
  r.put("/dev/nvme0", "not a device");
  r.put("/dev/sda", "not a device");
  Executor ex{SysFs(r.root())};
  CHECK_EQ(ex.handle("nvme-health nvme0"), std::string("err not a device"));
  CHECK_EQ(ex.handle("nvme-health nvme1"), std::string("err no such device"));
  CHECK_EQ(ex.handle("ata-smart sda"), std::string("err not a device"));
  for (const char* bad : {"nvme-health", "nvme-health nvme0n1", "nvme-health ../nvme0", "ata-smart sda1",
                          "ata-smart /dev/sda", "ata-smart sda sdb"})
    CHECK(ex.handle(bad).rfind("err ", 0) == 0);
}

TEST(privileged_fan_writes_and_restore) {
  test::FakeRoot r;
  addFans(r);
  {
    Executor ex{SysFs(r.root())};
    CHECK_EQ(ex.handle("pwm-mode hwmon3 1 1"), std::string("ok"));
    CHECK_EQ(ex.handle("pwm hwmon3 1 200"), std::string("ok"));
    CHECK_EQ(ex.handle("pwm hwmon3 2 30"), std::string("ok"));
    CHECK(ex.controlling());
    CHECK_EQ(value(r, "pwm1_enable"), int64_t(1));
    CHECK_EQ(value(r, "pwm1"), int64_t(200));
    CHECK_EQ(value(r, "pwm2"), int64_t(30));

    // A second write keeps the state saved on the first one.
    CHECK_EQ(ex.handle("pwm hwmon3 1 180"), std::string("ok"));
    CHECK_EQ(ex.handle("restore hwmon3 1"), std::string("ok"));
    CHECK_EQ(value(r, "pwm1_enable"), int64_t(5));               // automatic again
    CHECK_EQ(ex.handle("restore hwmon3 7"), std::string("ok"));  // never touched
    CHECK(ex.controlling());                                     // pwm2 still ours
  }
  // Executor gone: pwm2 back to manual at its old duty.
  CHECK_EQ(value(r, "pwm2"), int64_t(120));
  CHECK_EQ(value(r, "pwm2_enable"), int64_t(1));
}

TEST(privileged_duty_takes_manual_mode_back) {
  test::FakeRoot r;
  addFans(r);
  Executor ex{SysFs(r.root())};
  CHECK_EQ(ex.handle("pwm-mode hwmon3 1 1"), std::string("ok"));
  CHECK_EQ(ex.handle("pwm hwmon3 1 200"), std::string("ok"));
  // The watchdog, a resume or the firmware put the channel in automatic.
  r.put(kHw + "pwm1_enable", "5");
  CHECK_EQ(ex.handle("pwm hwmon3 1 210"), std::string("ok"));
  CHECK_EQ(value(r, "pwm1_enable"), int64_t(1));
  CHECK_EQ(value(r, "pwm1"), int64_t(210));
  ex.restoreAll();
  CHECK_EQ(value(r, "pwm1_enable"), int64_t(5));
}

TEST(privileged_restore_that_fails_is_not_forgotten) {
  if (root()) return;
  test::FakeRoot r;
  addFans(r);
  Executor ex{SysFs(r.root())};
  CHECK_EQ(ex.handle("pwm-mode hwmon3 1 1"), std::string("ok"));
  CHECK_EQ(ex.handle("pwm hwmon3 1 40"), std::string("ok"));
  // The chip refuses to go back to automatic: full speed meanwhile, and
  // the channel is still ours to give back.
  mode(r, "pwm1_enable", 0444);
  CHECK_EQ(ex.handle("restore hwmon3 1"), std::string("err restore failed"));
  CHECK(ex.controlling());
  CHECK_EQ(value(r, "pwm1"), int64_t(255));
  CHECK_EQ(ex.restoreAll(), 0);
  CHECK(ex.controlling());
  mode(r, "pwm1_enable", 0644);
  CHECK_EQ(ex.handle("restore hwmon3 1"), std::string("ok"));
  CHECK(!ex.controlling());
  CHECK_EQ(value(r, "pwm1_enable"), int64_t(5));
}

TEST(privileged_refused_write_leaves_nothing_behind) {
  if (root()) return;
  test::FakeRoot r;
  addFans(r);
  mode(r, "pwm1_enable", 0444);
  mode(r, "pwm2", 0444);
  Executor ex{SysFs(r.root())};
  // Like a ThinkPad whose driver is loaded without fan control.
  CHECK(ex.handle("pwm-mode hwmon3 1 1").rfind("err ", 0) == 0);
  CHECK(ex.handle("pwm hwmon3 2 10").rfind("err ", 0) == 0);
  CHECK(!ex.controlling());
  CHECK_EQ(value(r, "pwm1"), int64_t(77));
  // Taken, then refused: that one must still be given back.
  mode(r, "pwm2", 0644);
  CHECK_EQ(ex.handle("pwm hwmon3 2 10"), std::string("ok"));
  mode(r, "pwm2", 0444);
  CHECK(ex.handle("pwm hwmon3 2 20").rfind("err ", 0) == 0);
  CHECK(ex.controlling());
  mode(r, "pwm2", 0644);
  CHECK_EQ(ex.restoreAll(), 1);
  CHECK_EQ(value(r, "pwm2"), int64_t(120));
}

// Dell laptops: one switch for every fan, write-only.
TEST(privileged_switch_that_cannot_be_read) {
  if (root()) return;
  test::FakeRoot r;
  r.put(kHw + "name", "dell_smm");
  r.put(kHw + "pwm1", "128");
  r.put(kHw + "pwm1_enable", "2");
  r.put(kHw + "pwm2", "128");
  mode(r, "pwm1_enable", 0200);
  {
    Executor ex{SysFs(r.root())};
    CHECK_EQ(ex.handle("pwm-mode hwmon3 1 1"), std::string("ok"));
    CHECK_EQ(ex.handle("pwm hwmon3 1 255"), std::string("ok"));
    // No switch of its own: it is as manual as it gets.
    CHECK_EQ(ex.handle("pwm-mode hwmon3 2 1"), std::string("ok"));
    CHECK(ex.handle("pwm-mode hwmon3 2 2").rfind("err ", 0) == 0);
    CHECK_EQ(ex.handle("pwm hwmon3 2 0"), std::string("ok"));
    CHECK(ex.handle("pwm-mode hwmon3 3 1").rfind("err ", 0) == 0);  // no such output
    mode(r, "pwm1_enable", 0600);
    CHECK_EQ(value(r, "pwm1_enable"), int64_t(1));
    mode(r, "pwm1_enable", 0200);
    // Given back meanwhile (the watchdog): the next duty takes it again.
    CHECK_EQ(ex.handle("restore-all"), std::string("ok"));
    CHECK_EQ(ex.handle("pwm hwmon3 1 200"), std::string("ok"));
    mode(r, "pwm1_enable", 0600);
    CHECK_EQ(value(r, "pwm1_enable"), int64_t(1));
    mode(r, "pwm1_enable", 0200);
  }
  // The BIOS has them back, though nobody could tell it had them before.
  mode(r, "pwm1_enable", 0600);
  CHECK_EQ(value(r, "pwm1_enable"), int64_t(2));
  CHECK_EQ(value(r, "pwm2"), int64_t(128));
}

TEST(privileged_restore_of_a_chip_that_is_gone) {
  test::FakeRoot r;
  addFans(r);
  Executor ex{SysFs(r.root())};
  CHECK_EQ(ex.handle("pwm hwmon3 1 200"), std::string("ok"));
  std::filesystem::remove_all(r.root() + kHw);
  CHECK_EQ(ex.handle("restore hwmon3 1"), std::string("ok"));
  CHECK(!ex.controlling());
}

// The number of a chip that is gone goes to the next one that comes.
TEST(privileged_restore_spares_another_chip_with_the_same_number) {
  test::FakeRoot r;
  const std::string one = "/sys/devices/usb1/hwmon/hwmon3/", two = "/sys/devices/usb2/hwmon/hwmon3/";
  for (const std::string& chip : {one, two}) {
    r.put(chip + "pwm1", "77");
    r.put(chip + "pwm1_enable", "5");
  }
  r.link("/sys/class/hwmon/hwmon3", one);
  const SysFs fs(r.root());
  Executor ex{fs};
  CHECK_EQ(ex.handle("pwm hwmon3 1 200"), std::string("ok"));
  std::filesystem::remove(r.root() + "/sys/class/hwmon/hwmon3");
  r.link("/sys/class/hwmon/hwmon3", two);
  r.put(two + "pwm1_enable", "2");  // someone else's setting
  CHECK_EQ(ex.handle("restore hwmon3 1"), std::string("ok"));
  CHECK_EQ(fs.readInt(two + "pwm1_enable").value_or(-1), int64_t(2));
  // Taken anew, it is given back to its own state, not to the other's.
  CHECK_EQ(ex.handle("pwm hwmon3 1 200"), std::string("ok"));
  CHECK_EQ(ex.restoreAll(), 1);
  CHECK_EQ(fs.readInt(two + "pwm1_enable").value_or(-1), int64_t(2));
}

TEST(privileged_rescue_writes_what_was_saved) {
  test::FakeRoot r;
  addFans(r);
  Executor ex{SysFs(r.root())};
  ex.rescue();  // nothing touched, nothing written
  CHECK_EQ(value(r, "pwm1_enable"), int64_t(5));
  CHECK_EQ(ex.handle("pwm hwmon3 1 10"), std::string("ok"));
  CHECK_EQ(ex.handle("pwm hwmon3 2 10"), std::string("ok"));
  ex.rescue();
  CHECK_EQ(value(r, "pwm1_enable"), int64_t(5));
  CHECK_EQ(value(r, "pwm1"), int64_t(10));  // the firmware's to set again
  CHECK_EQ(value(r, "pwm2_enable"), int64_t(1));
  CHECK_EQ(value(r, "pwm2"), int64_t(120));
  // Given back: no longer among those to rescue.
  CHECK_EQ(ex.handle("restore hwmon3 1"), std::string("ok"));
  r.put(kHw + "pwm1_enable", "3");
  ex.rescue();
  CHECK_EQ(value(r, "pwm1_enable"), int64_t(3));
}

// The helper itself crashes, or is told to stop: the fans go back all the same.
TEST(privileged_helper_killed_gives_the_fans_back) {
  if (root()) return;
  for (const int sig : {SIGSEGV, SIGABRT, SIGTERM}) {
    test::FakeRoot r;
    addFans(r);
    int in[2], out[2];
    CHECK_EQ(::pipe2(in, O_CLOEXEC), 0);
    CHECK_EQ(::pipe2(out, O_CLOEXEC), 0);
    posix_spawn_file_actions_t actions;
    posix_spawn_file_actions_init(&actions);
    posix_spawn_file_actions_adddup2(&actions, in[0], STDIN_FILENO);
    posix_spawn_file_actions_adddup2(&actions, out[1], STDOUT_FILENO);
    std::string helper = LHWMON_HELPER_PATH, option = "--root", tree = r.root();
    char* argv[] = {helper.data(), option.data(), tree.data(), nullptr};
    char* env[] = {nullptr};
    pid_t pid = -1;
    CHECK_EQ(::posix_spawn(&pid, helper.c_str(), &actions, nullptr, argv, env), 0);
    posix_spawn_file_actions_destroy(&actions);
    ::close(in[0]);
    ::close(out[1]);
    const std::string requests = "pwm hwmon3 1 30\npwm hwmon3 2 30\n";
    CHECK(::write(in[1], requests.data(), requests.size()) == static_cast<ssize_t>(requests.size()));
    std::string answers;
    char c;
    while (answers != "ok\nok\n" && ::read(out[0], &c, 1) == 1) answers += c;
    CHECK_EQ(answers, std::string("ok\nok\n"));
    CHECK_EQ(value(r, "pwm1_enable"), int64_t(1));
    CHECK_EQ(::kill(pid, sig), 0);
    int status = 0;
    CHECK_EQ(::waitpid(pid, &status, 0), pid);
    // A crash still ends as one, for whoever collects them.
    CHECK(sig == SIGTERM ? WIFEXITED(status) : WIFSIGNALED(status) && WTERMSIG(status) == sig);
    CHECK_EQ(value(r, "pwm1_enable"), int64_t(5));
    CHECK_EQ(value(r, "pwm2"), int64_t(120));
    ::close(in[1]);
    ::close(out[0]);
  }
}

TEST(privileged_background_requests) {
  test::FakeRoot r;
  addFans(r);
  r.put("/dev/nvme0", "not a device");
  r.put("/dev/sdz", std::string(8U * 1024U * 1024U, 'x'), false);
  r.mkdir("/sys/block/sdz");
  Executor ex{SysFs(r.root())};
  const auto wait = [&ex](const std::string& id) {
    std::string answer;
    for (int i = 0; i < 1000; i++) {
      answer = ex.handle("result " + id);
      if (answer != "ok wait") break;
      std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    return answer;
  };
  // Only what waits for a drive; the rest answers at once anyway.
  for (const char* bad :
       {"bg", "bg ping", "bg pwm hwmon3 1 10", "bg bg nvme-health nvme0", "bg quit", "result", "result x", "result 99"})
    CHECK(ex.handle(bad).rfind("err ", 0) == 0);
  CHECK_EQ(ex.handle("bg nvme-health nvme0"), std::string("ok 1"));
  CHECK_EQ(wait("1"), std::string("ok done err not a device"));
  CHECK(ex.handle("result 1").rfind("err ", 0) == 0);  // given once

  // While a drive is busy everything else goes on.
  CHECK_EQ(ex.handle("bg disk-read sdz read.seq.q8 1500 0"), std::string("ok 2"));
  const auto begin = std::chrono::steady_clock::now();
  CHECK_EQ(ex.handle("ping"), std::string("ok"));
  CHECK_EQ(ex.handle("pwm hwmon3 2 30"), std::string("ok"));
  CHECK_EQ(ex.handle("result 2"), std::string("ok wait"));
  CHECK_EQ(ex.handle("bg disk-read sdz read.seq.q8 1500 0"), std::string("err busy"));  // once is enough
  CHECK_EQ(ex.handle("bg disk-read sdz read.seq.q8 10 0"), std::string("ok 3"));
  CHECK(std::chrono::steady_clock::now() - begin < std::chrono::milliseconds(1200));
  CHECK(wait("2").rfind("ok done ok ", 0) == 0);
  CHECK(wait("3").rfind("ok done ok ", 0) == 0);
  CHECK_EQ(ex.handle("bg disk-read sdz read.seq.q8 1500 0"), std::string("ok 4"));
  CHECK(wait("4").rfind("ok done ok ", 0) == 0);

  // Answers nobody asks for do not pile up.
  for (size_t i = 0; i < 3 * kMaxJobs; i++) {
    std::string answer;
    for (int tries = 0; tries < 1000; tries++) {
      answer = ex.handle("bg nvme-health nvme0");
      if (answer != "err busy") break;
      std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    CHECK(answer.rfind("ok ", 0) == 0);
  }
}

TEST(privileged_charge_of_a_battery) {
  test::FakeRoot r;
  const SysFs fs(r.root());
  const std::string supplies = "/sys/class/power_supply/", bat = supplies + "BAT0/";
  const auto text = [&fs](const std::string& path) { return trim(fs.readText(path).value_or("")); };
  r.put(bat + "type", "Battery");
  r.put(bat + "charge_control_start_threshold", "0");
  r.put(bat + "charge_control_end_threshold", "100");
  Executor ex{SysFs(r.root())};
  CHECK_EQ(ex.handle("charge BAT0 - 75 80"), std::string("ok - 75 80"));
  CHECK_EQ(text(bat + "charge_control_start_threshold"), std::string("75"));
  CHECK_EQ(text(bat + "charge_control_end_threshold"), std::string("80"));
  CHECK_EQ(ex.handle("charge BAT0 - - 90"), std::string("ok - 75 90"));
  // Meant to last: it is not given back like a fan.
  CHECK(!ex.controlling());
  CHECK_EQ(ex.handle("restore-all"), std::string("ok"));
  CHECK_EQ(text(bat + "charge_control_end_threshold"), std::string("90"));

  // Dell: the limits count with one of its profiles.
  r.put(supplies + "BAT1/type", "Battery");
  r.put(supplies + "BAT1/charge_types", "Fast [Standard] Custom");
  r.put(supplies + "BAT1/charge_control_start_threshold", "50");
  r.put(supplies + "BAT1/charge_control_end_threshold", "90");
  CHECK_EQ(ex.handle("charge BAT1 Custom 75 80"), std::string("ok - 75 80"));
  CHECK_EQ(text(supplies + "BAT1/charge_types"), std::string("Custom"));
  // IdeaPad: a profile and no limits.
  r.put(supplies + "CMB0/type", "Battery");
  r.put(supplies + "CMB0/charge_types", "[Standard] Long_Life");
  CHECK(ex.handle("charge CMB0 Long_Life - -").rfind("ok ", 0) == 0);
  CHECK_EQ(text(supplies + "CMB0/charge_types"), std::string("Long_Life"));
  // The names of before Linux 5.9.
  r.put(supplies + "BAT2/type", "Battery");
  r.put(supplies + "BAT2/charge_start_threshold", "0");
  r.put(supplies + "BAT2/charge_stop_threshold", "100");
  CHECK_EQ(ex.handle("charge BAT2 - 75 80"), std::string("ok - 75 80"));

  r.put(supplies + "CMB0/charge_types", "[Standard] Long_Life");
  r.put(supplies + "AC/type", "Mains");
  r.put(supplies + "AC/charge_control_end_threshold", "100");
  r.put(supplies + "mouse/type", "Battery");
  r.put(supplies + "mouse/scope", "Device");
  r.put(supplies + "mouse/charge_control_end_threshold", "100");
  for (const char* bad :
       {"charge", "charge BAT0", "charge BAT0 - 75", "charge BAT0 - 75 80 1", "charge BAT0 - 80 75",
        "charge BAT0 - 75 101", "charge BAT0 - 75 0", "charge BAT0 - 95 -", "charge BAT0 - - 70", "charge BAT0 - -5 80",
        "charge BAT0 Custom - -", "charge BAT9 - - 80", "charge AC - - 80", "charge mouse - - 80", "charge CMB0 - - 80",
        "charge CMB0 Fast - -", "charge ../power_supply/BAT0 - - 80", "charge BAT0/ - - 80", "charge . - - 80"})
    CHECK(ex.handle(bad).rfind("err ", 0) == 0);
  CHECK_EQ(text(bat + "charge_control_end_threshold"), std::string("90"));
  CHECK_EQ(text(supplies + "AC/charge_control_end_threshold"), std::string("100"));

  // Some laptops take a second for it: the fans do not wait.
  CHECK(ex.handle("bg charge BAT0 - 40 60").rfind("ok ", 0) == 0);

  if (root()) return;
  // The start taken and the end refused: both as they were.
  r.put(supplies + "BAT3/type", "Battery");
  r.put(supplies + "BAT3/charge_control_start_threshold", "40");
  r.put(supplies + "BAT3/charge_control_end_threshold", "60");
  CHECK_EQ(::chmod((r.root() + supplies + "BAT3/charge_control_end_threshold").c_str(), 0444), 0);
  CHECK(ex.handle("charge BAT3 - 75 80").rfind("err ", 0) == 0);
  CHECK_EQ(text(supplies + "BAT3/charge_control_start_threshold"), std::string("40"));
  CHECK_EQ(text(supplies + "BAT3/charge_control_end_threshold"), std::string("60"));
}

TEST(privileged_fan_curve_of_a_card) {
  test::FakeRoot r;
  const SysFs fs(r.root());
  const std::string hw = "/sys/class/hwmon/hwmon5/", curve = hw + "device/gpu_od/fan_ctrl/fan_curve";
  const auto text = [&] { return trim(fs.readText(curve).value_or("")); };
  const std::string range = "OD_RANGE:\nFAN_CURVE(hotspot temp): 25C 100C\nFAN_CURVE(fan speed): 15% 100%";
  r.put(hw + "pwm1", "60");
  r.put(curve, "OD_FAN_CURVE:\n0: 0C 0%\n1: 0C 0%\n2: 0C 0%\n3: 0C 0%\n4: 0C 0%\n" + range);
  {
    Executor ex{SysFs(r.root())};
    for (const char* bad :
         {"fan-curve", "fan-curve hwmon5", "fan-curve hwmon5 50", "fan-curve hwmon5 50:", "fan-curve hwmon5 :50",
          "fan-curve hwmon5 50:101", "fan-curve hwmon5 151:50", "fan-curve hwmon5 -5:50", "fan-curve ../hwmon5 50:50",
          "fan-curve hwmon6 50:50",
          "fan-curve hwmon5 1:1 2:1 3:1 4:1 5:1 6:1 7:1 8:1 9:1 10:1 11:1 12:1 13:1 14:1 15:1 16:1 17:1"})
      CHECK(ex.handle(bad).rfind("err ", 0) == 0);
    CHECK(!ex.controlling());
    CHECK_EQ(ex.handle("fan-curve hwmon5 40:20 80:70"), std::string("ok"));
    CHECK_EQ(text(), std::string("c"));  // the last of its lines
    CHECK(ex.controlling());
    // Again: what it takes is known by now.
    CHECK_EQ(ex.handle("fan-curve hwmon5 40:30"), std::string("ok"));
    CHECK_EQ(ex.handle("restore hwmon5 1"), std::string("ok"));
    CHECK_EQ(text(), std::string("r"));
    CHECK(!ex.controlling());
    // Taken again, then lhwmon goes away.
    r.put(curve, "OD_FAN_CURVE:\n0: 0C 0%\n1: 0C 0%\n" + range);
    CHECK_EQ(ex.handle("fan-curve hwmon5 40:20"), std::string("ok"));
  }
  CHECK_EQ(text(), std::string("r"));
  // As after a crash.
  r.put(curve, "OD_FAN_CURVE:\n0: 0C 0%\n1: 0C 0%\n" + range);
  Executor ex{SysFs(r.root())};
  CHECK_EQ(ex.handle("fan-curve hwmon5 40:20"), std::string("ok"));
  ex.rescue();
  CHECK_EQ(text(), std::string("r"));
  CHECK_EQ(ex.handle("restore-all"), std::string("ok"));
  // One that was there before lhwmon: back it goes, points and all.
  r.put(curve, "OD_FAN_CURVE:\n0: 40C 30%\n1: 90C 80%\n" + range);
  CHECK_EQ(ex.handle("fan-curve hwmon5 40:20"), std::string("ok"));
  r.put(curve, "");
  ex.rescue();
  CHECK_EQ(text(), std::string("c"));
  r.put(curve, "");
  CHECK_EQ(ex.restoreAll(), 1);
  CHECK_EQ(text(), std::string("c"));
  // Not a curve: nothing is touched.
  r.put(curve, "what is this");
  CHECK(ex.handle("fan-curve hwmon5 40:20").rfind("err ", 0) == 0);
  CHECK_EQ(text(), std::string("what is this"));
  // The card is gone, or another has its number.
  r.put(curve, "OD_FAN_CURVE:\n0: 0C 0%\n1: 0C 0%\n" + range);
  CHECK_EQ(ex.handle("fan-curve hwmon5 40:20"), std::string("ok"));
  std::filesystem::remove_all(r.root() + hw);
  CHECK_EQ(ex.restoreAll(), 1);
  if (root()) return;
  // Refused: the card has its own back, and nothing is left to give.
  r.put(curve, "OD_FAN_CURVE:\n0: 0C 0%\n1: 0C 0%\n" + range);
  CHECK_EQ(::chmod((r.root() + curve).c_str(), 0444), 0);
  CHECK(ex.handle("fan-curve hwmon5 40:20").rfind("err ", 0) == 0);
}

TEST(privileged_client_stop_ends_a_waiting_start) {
  // Like pkexec while its password prompt is open: alive, and silent.
  HelperClient client;
  std::string error;
  bool started = true;
  std::thread starter([&] { started = client.start({"/bin/sleep", "60"}, 60000, &error); });
  std::this_thread::sleep_for(std::chrono::milliseconds(300));
  const auto begin = std::chrono::steady_clock::now();
  CHECK(!client.running());  // without waiting for start()
  CHECK(!client.request("ping"));
  CHECK(std::chrono::steady_clock::now() - begin < std::chrono::seconds(5));
  client.stop();
  starter.join();
  CHECK(!started);
  CHECK(std::chrono::steady_clock::now() - begin < std::chrono::seconds(10));
}

TEST(privileged_rapl_and_msr) {
  test::FakeRoot r;
  const std::string pc = "/sys/class/powercap/";
  r.mkdir(pc + "intel-rapl");
  r.put(pc + "intel-rapl:0/name", "package-0");
  r.put(pc + "intel-rapl:0/energy_uj", "1000000");
  r.put(pc + "intel-rapl:0/max_energy_range_uj", "65532610987");
  r.put(pc + "intel-rapl:0:0/name", "core");
  r.put(pc + "intel-rapl:0:0/energy_uj", "400000");
  // 8 bytes at offset 0x19c of a fake msr "device".
  {
    std::string blob(0x19c + 8, '\0');
    const uint64_t v = 0x88430800;
    std::memcpy(&blob[0x19c], &v, 8);
    r.put("/dev/cpu/0/msr", blob, false);
  }
  Executor ex{SysFs(r.root())};
  const std::string rapl = ex.handle("rapl");
  CHECK_EQ(rapl, std::string("ok intel-rapl:0=1000000 intel-rapl:0:0=400000"));
  auto parsed = parseRapl(rapl.substr(3));
  CHECK_EQ(parsed.size(), size_t(2));
  CHECK_EQ(parsed["intel-rapl:0:0"], uint64_t(400000));
  CHECK_EQ(ex.handle("msr 0 0x19c"), std::string("ok 0x88430800"));
  CHECK(ex.handle("msr 1 0x19c").rfind("err ", 0) == 0);  // no such cpu

  auto zones = readRaplZones(SysFs(r.root()));
  CHECK_EQ(zones.size(), size_t(2));
  CHECK(zones[0].isPackage());
  CHECK(zones[0].energyUj.has_value());
  RaplMeter meter;
  CHECK(!meter.packageWatts(zones, {{"intel-rapl:0", 1000000}}, 10.0));
  auto w = meter.packageWatts(zones, {{"intel-rapl:0", 46000000}}, 11.0);
  CHECK(w.has_value());
  CHECK_NEAR(*w, 45.0, 1e-9);
  // Counter wrapped: 65532610987 - 65532000000 + 9389013 uj over 0.5 s = 20 W.
  meter.packageWatts(zones, {{"intel-rapl:0", 65532000000}}, 20.0);
  w = meter.packageWatts(zones, {{"intel-rapl:0", 9389013}}, 20.5);
  CHECK(w.has_value());
  CHECK_NEAR(*w, 20.0, 1e-6);
  // Started again from zero by a sleep: not a wrap, so no reading, and the
  // next one is right again.
  meter.packageWatts(zones, {{"intel-rapl:0", 30000000000}}, 100.0);
  CHECK(!meter.packageWatts(zones, {{"intel-rapl:0", 5000000}}, 110.0));
  CHECK(!meter.packageWatts(zones, {{"intel-rapl:0", 1000000}}, 10000.0));
  w = meter.packageWatts(zones, {{"intel-rapl:0", 31000000}}, 10001.0);
  CHECK(w.has_value());
  CHECK_NEAR(*w, 30.0, 1e-6);
}

TEST(privileged_serve_loop_restores_on_eof_and_watchdog) {
  test::FakeRoot r;
  addFans(r);
  int in[2], out[2];
  CHECK(pipe(in) == 0);
  CHECK(pipe(out) == 0);
  Executor ex{SysFs(r.root())};
  std::thread server([&] {
    ServeOptions o;
    o.watchdogMs = 1000;
    serve(in[0], out[1], ex, o);
  });
  auto send = [&](const std::string& line) {
    const std::string l = line + "\n";
    CHECK(write(in[1], l.data(), l.size()) == static_cast<ssize_t>(l.size()));
    std::string answer;
    char c;
    while (read(out[0], &c, 1) == 1 && c != '\n') answer += c;
    return answer;
  };
  CHECK_EQ(send("pwm-mode hwmon3 1 1"), std::string("ok"));
  CHECK_EQ(send(std::string(400, 'x') + " " + "ping").substr(0, 4), std::string("err "));
  CHECK_EQ(value(r, "pwm1_enable"), int64_t(1));
  // No request for longer than the watchdog: back to automatic, still serving.
  std::this_thread::sleep_for(std::chrono::milliseconds(1700));
  CHECK_EQ(value(r, "pwm1_enable"), int64_t(5));
  CHECK_EQ(send("pwm hwmon3 2 10"), std::string("ok"));
  close(in[1]);  // client gone
  server.join();
  CHECK_EQ(value(r, "pwm2"), int64_t(120));
  close(in[0]);
  close(out[0]);
  close(out[1]);
}

TEST(privileged_helper_process_end_to_end) {
  test::FakeRoot r;
  addFans(r);
  CHECK_EQ(helperCommand("/opt/x/lhwmon-helper", "", true).size(), size_t(1));
  CHECK_EQ(helperCommand("/opt/x/lhwmon-helper", "", false)[0], std::string("/usr/bin/pkexec"));
  CHECK_EQ(helperCommand("/h", "/home/u/lhwmon.AppImage", false)[2], std::string("--helper"));

  HelperClient bad;
  std::string error;
  CHECK(!bad.start({"/nonexistent/lhwmon-helper"}, 2000, &error));
  CHECK(!error.empty());
  CHECK(!bad.request("ping"));

  HelperClient client;
  if (::geteuid() == 0) {
    // As root the helper refuses a test tree (it would let the caller
    // redirect its writes), so a build as root (package builders in a
    // container) checks the refusal instead.
    CHECK(!client.start({LHWMON_HELPER_PATH, "--root", r.root()}, 5000, &error));
    CHECK(!client.running());
    return;
  }
  CHECK(client.start({LHWMON_HELPER_PATH, "--root", r.root()}, 5000, &error));
  CHECK(client.running());
  CHECK(client.request("ping").has_value());
  CHECK(client.request("pwm hwmon3 1 222").has_value());
  CHECK_EQ(value(r, "pwm1"), int64_t(222));
  CHECK(!client.request("pwm hwmon3 1 999", 3000, &error));
  CHECK_EQ(error, std::string("bad duty"));
  CHECK(!client.requestInBackground("nvme-health nvme7", 5000, &error));
  CHECK_EQ(error, std::string("no such device"));
  CHECK(client.running());  // a refused request keeps the helper
  client.stop();            // pipe closed: helper restores and exits
  CHECK(!client.running());
  // Automatic before: only the mode goes back (writing pwmN in automatic
  // mode switches some drivers to manual), the firmware owns the duty.
  CHECK_EQ(value(r, "pwm1_enable"), int64_t(5));

  // Killed client side (SIGKILL of the app is just EOF for the helper).
  HelperClient again;
  CHECK(again.start({LHWMON_HELPER_PATH, "--root", r.root()}, 5000, &error));
  CHECK(again.request("pwm hwmon3 2 5").has_value());
  CHECK(again.request("quit").has_value());
  again.stop();
  CHECK_EQ(value(r, "pwm2"), int64_t(120));
}
