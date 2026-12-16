#include <fcntl.h>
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
  CHECK_EQ(ex.handle("bg disk-read sdz read.seq.q8 400 0"), std::string("ok 2"));
  const auto begin = std::chrono::steady_clock::now();
  CHECK_EQ(ex.handle("ping"), std::string("ok"));
  CHECK_EQ(ex.handle("pwm hwmon3 2 30"), std::string("ok"));
  CHECK_EQ(ex.handle("result 2"), std::string("ok wait"));
  CHECK(std::chrono::steady_clock::now() - begin < std::chrono::milliseconds(350));
  CHECK(wait("2").rfind("ok done ok ", 0) == 0);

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
  CHECK(std::chrono::steady_clock::now() - begin < std::chrono::milliseconds(200));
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
