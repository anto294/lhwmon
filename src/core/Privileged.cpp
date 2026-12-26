#include "Privileged.h"

#include <fcntl.h>
#include <linux/nvme_ioctl.h>
#include <poll.h>
#include <scsi/sg.h>
#include <signal.h>
#include <spawn.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#include <algorithm>
#include <cctype>
#include <cerrno>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <exception>
#include <sstream>
#include <thread>

#include "Clock.h"
#include "DiskBench.h"
#include "Power.h"
#include "Smart.h"

extern char** environ;

namespace lhw::priv {

namespace {

std::vector<std::string> words(const std::string& line) {
  std::vector<std::string> out;
  std::istringstream in(line);
  for (std::string w; in >> w;) out.push_back(w);
  return out;
}

// Strict non-negative integer (decimal, or 0x hex when `hex`), no sign, no junk.
std::optional<uint64_t> number(const std::string& s, bool hex = false) {
  if (s.empty() || s.size() > 18) return std::nullopt;
  size_t start = 0;
  int base = 10;
  if (hex && s.size() > 2 && s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) {
    start = 2;
    base = 16;
  }
  uint64_t v = 0;
  for (size_t i = start; i < s.size(); i++) {
    const char c = s[i];
    int d;
    if (c >= '0' && c <= '9')
      d = c - '0';
    else if (base == 16 && c >= 'a' && c <= 'f')
      d = c - 'a' + 10;
    else if (base == 16 && c >= 'A' && c <= 'F')
      d = c - 'A' + 10;
    else
      return std::nullopt;
    v = v * static_cast<uint64_t>(base) + static_cast<uint64_t>(d);
  }
  return start == s.size() ? std::nullopt : std::optional<uint64_t>(v);
}

std::string err(const std::string& message) { return "err " + message; }

bool writeAll(int fd, const std::string& data) {
  size_t done = 0;
  while (done < data.size()) {
    const ssize_t n = ::write(fd, data.data() + done, data.size() - done);
    if (n < 0 && errno == EINTR) continue;
    if (n <= 0) return false;
    done += static_cast<size_t>(n);
  }
  return true;
}

int64_t nowMs() {
  using namespace std::chrono;
  return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
}

}  // namespace

bool validHwmonName(const std::string& name) {
  if (name.size() < 6 || name.size() > 10 || name.compare(0, 5, "hwmon") != 0) return false;
  return std::all_of(name.begin() + 5, name.end(), [](char c) { return c >= '0' && c <= '9'; });
}

bool validNvmeName(const std::string& name) {
  if (name.size() < 5 || name.size() > 7 || name.compare(0, 4, "nvme") != 0) return false;
  return std::all_of(name.begin() + 4, name.end(), [](char c) { return c >= '0' && c <= '9'; });
}

bool validBlockDiskName(const std::string& name) {
  auto digits = [](const std::string& s, size_t from, size_t to) {
    return to > from && to - from <= 3 && to <= s.size() &&
           std::all_of(s.begin() + static_cast<long>(from), s.begin() + static_cast<long>(to),
                       [](char c) { return c >= '0' && c <= '9'; });
  };
  auto letters = [](const std::string& s, size_t from) {
    return s.size() > from && s.size() - from <= 3 &&
           std::all_of(s.begin() + static_cast<long>(from), s.end(), [](char c) { return c >= 'a' && c <= 'z'; });
  };
  if (name.compare(0, 4, "nvme") == 0) {
    const size_t n = name.find('n', 4);
    return n != std::string::npos && digits(name, 4, n) && digits(name, n + 1, name.size());
  }
  if (name.compare(0, 6, "mmcblk") == 0) return digits(name, 6, name.size());
  if (name.compare(0, 3, "xvd") == 0) return letters(name, 3);
  if (name.compare(0, 2, "sd") == 0 || name.compare(0, 2, "vd") == 0) return letters(name, 2);
  return false;
}

bool validScsiDiskName(const std::string& name) {
  if (name.size() < 3 || name.size() > 5 || name.compare(0, 2, "sd") != 0) return false;
  return std::all_of(name.begin() + 2, name.end(), [](char c) { return c >= 'a' && c <= 'z'; });
}

bool msrAllowed(uint32_t reg) {
  static const uint32_t allowed[] = {
      0x198,                                           // IA32_PERF_STATUS
      0x19c,                                           // IA32_THERM_STATUS
      0x1a2,                                           // MSR_TEMPERATURE_TARGET (TjMax)
      0x1b1,                                           // IA32_PACKAGE_THERM_STATUS
      0x606,                                           // MSR_RAPL_POWER_UNIT
      0x611,                                           // MSR_PKG_ENERGY_STATUS
      0x619,                                           // MSR_DRAM_ENERGY_STATUS
      0x639,                                           // MSR_PP0_ENERGY_STATUS
      0x641,                                           // MSR_PP1_ENERGY_STATUS
      0x64d,                                           // MSR_PLATFORM_ENERGY_STATUS
      0xc0010063,                                      // AMD P-state status
      0xc0010064, 0xc0010065, 0xc0010066, 0xc0010067,  // AMD P-state definitions 0..7
      0xc0010068, 0xc0010069, 0xc001006a, 0xc001006b,
      0xc0010293,  // AMD hardware P-state status
      0xc0010299,  // AMD RAPL power unit
      0xc001029a,  // AMD core energy
      0xc001029b,  // AMD package energy
  };
  return std::find(std::begin(allowed), std::end(allowed), reg) != std::end(allowed);
}

bool writeAttribute(const SysFs& fs, const std::string& path, const std::string& text, std::string* error) {
  const int fd = ::open(fs.resolve(path).c_str(), O_WRONLY | O_CLOEXEC | O_NOFOLLOW);
  if (fd < 0) {
    if (error) *error = lhw::errnoText(errno);
    return false;
  }
  // Regular files in the test trees keep old bytes past the new value.
  [[maybe_unused]] const int truncated = ::ftruncate(fd, 0);
  const bool ok = writeAll(fd, text + "\n");
  const int savedErrno = errno;
  ::close(fd);
  if (!ok && error) *error = lhw::errnoText(savedErrno);
  return ok;
}

// ---- Executor ----------------------------------------------------------

Executor::Executor(SysFs fs) : fs_(std::move(fs)) {}

Executor::~Executor() { restoreAll(); }

std::string Executor::pwmPath(const std::string& hwmon, int channel, bool enable) const {
  return "/sys/class/hwmon/" + hwmon + "/pwm" + std::to_string(channel) + (enable ? "_enable" : "");
}

std::string Executor::deviceOf(const std::string& hwmon) const { return fs_.readLink("/sys/class/hwmon/" + hwmon); }

namespace {

// pwmN_enable: 0 is full speed, 1 manual, 2 (and more, on some chips) automatic.
constexpr int64_t kManual = 1;
constexpr int64_t kAutomatic = 2;

template <size_t N>
bool copyText(const std::string& text, std::array<char, N>& out) {
  if (text.size() >= N) return false;
  std::copy(text.begin(), text.end(), out.begin());
  out[text.size()] = '\0';
  return true;
}

}  // namespace

Executor::Saved* Executor::save(const std::string& hwmon, int channel, std::string* error) {
  const std::string device = deviceOf(hwmon);
  for (size_t i = 0; i < saved_.size(); i++) {
    if (saved_[i].hwmon != hwmon || saved_[i].channel != channel || saved_[i].card) continue;
    if (saved_[i].device == device) return &saved_[i];
    forget(saved_.begin() + static_cast<std::ptrdiff_t>(i));  // another chip has the number now
    break;
  }
  const std::string enable = pwmPath(hwmon, channel, true), duty = pwmPath(hwmon, channel, false);
  Saved s;
  s.hwmon = hwmon;
  s.device = device;
  s.channel = channel;
  s.enable = fs_.readInt(enable);
  s.duty = fs_.readInt(duty);
  if (!s.enable && fs_.exists(enable)) {
    // Dell laptops have it write-only (their BIOS does not tell), and a read
    // can fail. Automatic is how the firmware leaves its fans, and the one
    // state that is safe to go back to without knowing.
    s.enable = kAutomatic;
    s.enableKnown = false;
  }
  if (!s.enable && !s.duty) {
    if (error) *error = "cannot read the channel's current state";
    return nullptr;
  }
  for (size_t i = 0; i < rescue_.size(); i++) {
    Rescue& r = rescue_[i];
    if (r.armed.load()) continue;
    r.duty[0] = r.enable[0] = r.curve[0] = '\0';
    bool fits = copyText(fs_.resolve(duty), r.dutyPath) && copyText(fs_.resolve(enable), r.enablePath);
    if (s.duty && (!s.enable || *s.enable == kManual)) fits = copyText(std::to_string(*s.duty), r.duty) && fits;
    if (s.enable) fits = copyText(std::to_string(*s.enable), r.enable) && fits;
    if (!fits) break;
    r.armed.store(true);
    s.rescue = static_cast<int>(i);
    break;
  }
  saved_.push_back(std::move(s));
  return &saved_.back();
}

void Executor::forget(std::vector<Saved>::iterator it) {
  if (it->rescue >= 0) rescue_[static_cast<size_t>(it->rescue)].armed.store(false);
  saved_.erase(it);
}

std::string Executor::curvePath(const std::string& hwmon) { return "/sys/class/hwmon/" + hwmon + fan::kCardCurveFile; }

Executor::Saved* Executor::saveCurve(const std::string& hwmon, std::string* error) {
  const std::string device = deviceOf(hwmon), path = curvePath(hwmon);
  for (size_t i = 0; i < saved_.size(); i++) {
    if (saved_[i].hwmon != hwmon || !saved_[i].card) continue;
    if (saved_[i].device == device) return &saved_[i];
    forget(saved_.begin() + static_cast<std::ptrdiff_t>(i));  // another card has the number now
    break;
  }
  Saved s;
  s.hwmon = hwmon;
  s.device = device;
  s.channel = 1;
  s.card = fan::parseCardCurve(fs_.readText(path).value_or(""));
  if (!s.card) {
    *error = "cannot read the card's curve";
    return nullptr;
  }
  s.back = fan::cardCurveLines({});
  if (s.card->set()) {
    // A curve of the user's, or one that the card came with? Its own is what
    // is there after giving it back.
    if (!writeAttribute(fs_, path, s.back.front(), error)) return nullptr;
    const auto own = fan::parseCardCurve(fs_.readText(path).value_or(""));
    const auto same = [](const fan::CurvePoint& a, const fan::CurvePoint& b) {
      return a.temp == b.temp && a.duty == b.duty;
    };
    if (!own || !std::equal(s.card->points.begin(), s.card->points.end(), own->points.begin(), own->points.end(), same))
      s.back = fan::cardCurveLines(s.card->points);
  }
  std::string lines;
  for (const std::string& line : s.back) lines += line + "\n";
  for (size_t i = 0; i < rescue_.size(); i++) {
    Rescue& r = rescue_[i];
    if (r.armed.load()) continue;
    r.duty[0] = r.enable[0] = '\0';
    if (!copyText(fs_.resolve(path), r.curvePath) || !copyText(lines, r.curve)) break;
    r.armed.store(true);
    s.rescue = static_cast<int>(i);
    break;
  }
  saved_.push_back(std::move(s));
  return &saved_.back();
}

std::string Executor::setCurve(const std::string& hwmon, const std::vector<fan::CurvePoint>& wanted) {
  const std::string path = curvePath(hwmon);
  if (!fs_.exists(path)) return err("no such curve");
  std::string e;
  const Saved* saved = saveCurve(hwmon, &e);
  if (!saved) return err(e);
  const auto points = fan::fitCardCurve(saved->card.value_or(fan::CardCurve{}), wanted);
  if (points.empty()) {
    e = "no room for a curve";
  } else {
    const auto lines = fan::cardCurveLines(points);
    if (std::all_of(lines.begin(), lines.end(),
                    [&](const std::string& line) { return writeAttribute(fs_, path, line, &e); }))
      return "ok";
  }
  // Half a curve must not stay, not even one that was never applied.
  const auto it = saved_.begin() + (saved - saved_.data());
  if (restore(*it)) forget(it);
  return err(e);
}

bool Executor::restore(const Saved& s) const {
  if (s.card) {
    const std::string path = curvePath(s.hwmon);
    if (deviceOf(s.hwmon) != s.device || !fs_.exists(path)) return true;
    for (const std::string& line : s.back)
      if (!writeAttribute(fs_, path, line, nullptr)) return false;
    return true;
  }
  const std::string enable = pwmPath(s.hwmon, s.channel, true), duty = pwmPath(s.hwmon, s.channel, false);
  // The chip is gone (a USB controller unplugged, its driver unloaded), and
  // its number may already be another's.
  if (deviceOf(s.hwmon) != s.device || (!fs_.exists(enable) && !fs_.exists(duty))) return true;
  bool ok = true;
  // Manual mode before: put the duty back first, so the fan never sits at
  // a stale duty once the mode is manual again. Automatic: the mode alone.
  if (s.duty && (!s.enable || *s.enable == kManual))
    ok = writeAttribute(fs_, duty, std::to_string(*s.duty), nullptr) && ok;
  if (s.enable) ok = writeAttribute(fs_, enable, std::to_string(*s.enable), nullptr) && ok;
  // The firmware does not take it back: rather loud than at whatever speed
  // the last request left it, with nobody watching the temperature.
  if (!ok && s.enable && *s.enable != kManual) writeAttribute(fs_, duty, "255", nullptr);
  return ok;
}

bool Executor::asFound(const Saved& s) const {
  if (!s.enableKnown) return false;
  if (s.enable && fs_.readInt(pwmPath(s.hwmon, s.channel, true)) != s.enable) return false;
  // In automatic the duty is the firmware's to change.
  return (s.enable && *s.enable != kManual) || fs_.readInt(pwmPath(s.hwmon, s.channel, false)) == s.duty;
}

int Executor::restoreAll() {
  int n = 0;
  for (size_t i = 0; i < saved_.size();) {
    if (!restore(saved_[i])) {
      i++;
      continue;
    }
    forget(saved_.begin() + static_cast<std::ptrdiff_t>(i));
    n++;
  }
  return n;
}

void Executor::restoreForGood() {
  for (int tries = 0; tries < 5; tries++) {
    if (tries > 0) ::usleep(100 * 1000);
    restoreAll();
    if (!controlling()) return;
  }
}

void Executor::rescue() const noexcept {
  const auto put = [](const char* path, const char* value) {
    const int fd = ::open(path, O_WRONLY | O_CLOEXEC | O_NOFOLLOW);
    if (fd < 0) return false;
    [[maybe_unused]] const int truncated = ::ftruncate(fd, 0);
    const size_t size = std::strlen(value);
    const bool ok = ::write(fd, value, size) == static_cast<ssize_t>(size);
    ::close(fd);
    return ok;
  };
  for (const Rescue& r : rescue_) {
    if (!r.armed.load()) continue;
    // Its lines go one by one: the driver takes each write as a command.
    for (const char* line = r.curve.data(); *line != '\0';) {
      const char* end = line;
      while (*end != '\n') end++;
      const int fd = ::open(r.curvePath.data(), O_WRONLY | O_CLOEXEC | O_NOFOLLOW);
      if (fd < 0) break;
      [[maybe_unused]] const int truncated = ::ftruncate(fd, 0);
      [[maybe_unused]] const ssize_t written = ::write(fd, line, static_cast<size_t>(end - line) + 1);
      ::close(fd);
      line = end + 1;
    }
    if (r.duty[0] != '\0') put(r.dutyPath.data(), r.duty.data());
    if (r.enable[0] != '\0' && !put(r.enablePath.data(), r.enable.data())) put(r.dutyPath.data(), "255");
  }
}

std::string Executor::setFan(const std::string& hwmon, int channel, bool mode, int value) {
  const std::string duty = pwmPath(hwmon, channel, false), enable = pwmPath(hwmon, channel, true);
  // An output without a switch is always in manual: nothing to write.
  const bool noSwitch = mode && !fs_.exists(enable);
  if (!fs_.exists(mode && !noSwitch ? enable : duty)) return err("no such channel");
  if (noSwitch && value != kManual) return err("this channel has no automatic mode");
  std::string e;
  Saved* saved = save(hwmon, channel, &e);
  if (!saved) return err(e);
  if (noSwitch) return "ok";
  bool ok = true;
  if (!mode) {
    // Taken back since: by the watchdog, by a resume from sleep or by the
    // firmware. A duty written in automatic mode would do nothing. Where the
    // mode cannot be read (Dell), what was asked for since the save tells.
    const auto now = fs_.readInt(enable);
    if (now ? *now != kManual : !saved->manual && fs_.exists(enable)) {
      ok = writeAttribute(fs_, enable, std::to_string(kManual), &e);
      saved->manual = ok;
    }
  }
  ok = ok && writeAttribute(fs_, mode ? enable : duty, std::to_string(value), &e);
  if (ok && mode) saved->manual = value == kManual;
  if (ok) return "ok";
  // Refused, and all is as it was: nothing to put back later.
  if (asFound(*saved)) forget(saved_.begin() + (saved - saved_.data()));
  return err(e);
}

std::string Executor::readRapl() const {
  std::string out = "ok";
  for (const auto& zone : fs_.list("/sys/class/powercap")) {
    // Package zones ("intel-rapl:0", also used by AMD) and their
    // subzones; the bare control type "intel-rapl" has no counter.
    if (zone.find(':') == std::string::npos) continue;
    if (!std::all_of(zone.begin(), zone.end(),
                     [](char c) { return std::isalnum(static_cast<unsigned char>(c)) || c == '-' || c == ':'; }))
      continue;
    if (auto uj = fs_.readInt("/sys/class/powercap/" + zone + "/energy_uj"); uj && *uj >= 0)
      out += " " + zone + "=" + std::to_string(*uj);
  }
  return out;
}

std::string Executor::readMsr(int cpu, uint32_t reg) const {
  const std::string path = fs_.resolve("/dev/cpu/" + std::to_string(cpu) + "/msr");
  const int fd = ::open(path.c_str(), O_RDONLY | O_CLOEXEC);
  if (fd < 0) return err(errno == ENOENT ? "no msr device (load the msr module)" : lhw::errnoText(errno));
  uint64_t value = 0;
  const ssize_t n = ::pread(fd, &value, sizeof value, static_cast<off_t>(reg));
  const int savedErrno = errno;
  ::close(fd);
  if (n != static_cast<ssize_t>(sizeof value)) return err(n < 0 ? lhw::errnoText(savedErrno) : "short read");
  char buf[32];
  std::snprintf(buf, sizeof buf, "ok 0x%llx", static_cast<unsigned long long>(value));
  return buf;
}

namespace {

// Opens /dev/<name> read-only and checks it is the kind of device expected.
int openDevice(const SysFs& fs, const std::string& name, bool block, std::string* error) {
  const std::string path = fs.resolve("/dev/" + name);
  const int fd = ::open(path.c_str(), O_RDONLY | O_NONBLOCK | O_CLOEXEC | O_NOFOLLOW);
  if (fd < 0) {
    *error = errno == ENOENT ? "no such device" : lhw::errnoText(errno);
    return -1;
  }
  struct stat st{};
  if (::fstat(fd, &st) != 0 || (block ? !S_ISBLK(st.st_mode) : !S_ISCHR(st.st_mode))) {
    ::close(fd);
    *error = "not a device";
    return -1;
  }
  return fd;
}

std::string readNvmeHealth(const SysFs& fs, const std::string& controller) {
  std::string e;
  const int fd = openDevice(fs, controller, false, &e);
  if (fd < 0) return err(e);
  std::vector<uint8_t> page(512);
  nvme_admin_cmd cmd{};
  cmd.opcode = 0x02;  // Get Log Page
  cmd.nsid = 0xffffffff;
  cmd.addr = static_cast<uint64_t>(reinterpret_cast<uintptr_t>(page.data()));
  cmd.data_len = static_cast<uint32_t>(page.size());
  cmd.cdw10 = ((static_cast<uint32_t>(page.size()) / 4U - 1U) << 16U) | 0x02U;  // dwords - 1, log 02h
  cmd.timeout_ms = 5000;
  const int rc = ::ioctl(fd, NVME_IOCTL_ADMIN_CMD, &cmd);
  const int savedErrno = errno;
  ::close(fd);
  if (rc < 0) return err(lhw::errnoText(savedErrno));
  if (rc > 0) return err("the drive refused the request");  // NVMe status code
  return "ok " + toHex(page);
}

std::string readAtaSmart(const SysFs& fs, const std::string& disk) {
  std::string e;
  const int fd = openDevice(fs, disk, true, &e);
  if (fd < 0) return err(e);
  // ATA PASS-THROUGH (16), PIO data-in, one 512-byte sector: SMART READ
  // DATA (feature D0h), then READ THRESHOLDS (D1h).
  const auto smart = [fd](uint8_t feature, std::vector<uint8_t>& out, std::string* error) {
    out.assign(512, 0);
    uint8_t cdb[16] = {0x85, 0x08 /* PIO data-in */, 0x0e, 0, feature, 0, 1, 0, 0, 0, 0x4f, 0, 0xc2, 0, 0xb0, 0};
    uint8_t sense[32] = {};
    sg_io_hdr_t io{};
    io.interface_id = 'S';
    io.dxfer_direction = SG_DXFER_FROM_DEV;
    io.cmd_len = sizeof cdb;
    io.mx_sb_len = sizeof sense;
    io.dxfer_len = static_cast<unsigned>(out.size());
    io.dxferp = out.data();
    io.cmdp = cdb;
    io.sbp = sense;
    io.timeout = 5000;
    if (::ioctl(fd, SG_IO, &io) < 0) {
      *error = lhw::errnoText(errno);
      return false;
    }
    // A check condition with "recovered error" or "no sense" still carries the data.
    const unsigned format = sense[0] & 0x7fU;  // 0x72/0x73: descriptor format
    const unsigned key = io.sb_len_wr > 2 ? (format >= 0x72U ? sense[1] : sense[2]) & 0x0fU : 0U;
    if (io.host_status != 0 || (io.driver_status & 0x07U) != 0 || (io.status != 0 && key != 0 && key != 1)) {
      *error = "the drive does not answer SMART requests";
      return false;
    }
    return true;
  };
  // Asking a spun-down disk for SMART data wakes it up. CHECK POWER MODE
  // (non-data, with the registers returned) does not: leave sleepers be.
  {
    uint8_t cdb[16] = {0x85, 0x06 /* non-data */, 0x20 /* return registers */, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0xe5,
                       0};
    std::vector<uint8_t> sense(32, 0);
    sg_io_hdr_t io{};
    io.interface_id = 'S';
    io.dxfer_direction = SG_DXFER_NONE;
    io.cmd_len = sizeof cdb;
    io.mx_sb_len = static_cast<unsigned char>(sense.size());
    io.cmdp = cdb;
    io.sbp = sense.data();
    io.timeout = 5000;
    if (::ioctl(fd, SG_IO, &io) == 0) {
      sense.resize(io.sb_len_wr);
      // 0: standby; 1: standby too, the lighter of the two that drives with
      // extended power conditions have (Standby_y).
      if (const auto mode = ataSenseCount(sense); mode && *mode <= 1) {
        ::close(fd);
        return err("standby");
      }
    }
  }
  std::vector<uint8_t> data, thresholds;
  const bool ok = smart(0xd0, data, &e);
  if (ok && !smart(0xd1, thresholds, &e)) thresholds.clear();  // the data alone is still useful
  ::close(fd);
  if (!ok) return err(e);
  return "ok " + toHex(data) + (thresholds.empty() ? std::string() : " " + toHex(thresholds));
}

std::string diskRead(const SysFs& fs, const std::string& disk, const std::string& test, int ms, uint64_t start) {
  // A whole drive the kernel knows, opened read-only: nothing is written.
  if (!fs.exists("/sys/block/" + disk)) return err("no such drive");
  std::string e;
  DiskTarget target = openDiskForReading(fs.resolve("/dev/" + disk), &e);
  if (target.fd < 0) return err(e);
  struct stat st{};
  // Only a block device on the real system; test trees use a plain file.
  if (::fstat(target.fd, &st) != 0 || (!S_ISBLK(st.st_mode) && !(fs.root().size() > 0 && S_ISREG(st.st_mode)))) {
    closeDiskTarget(target);
    return err("not a drive");
  }
  const DiskSample s = runDiskTest(target, *diskSpec(test), ms / 1000.0, start);
  closeDiskTarget(target);
  if (!s.ok) return err(s.error);
  return "ok " + formatDiskSample(s);
}

std::string setCharge(const SysFs& fs, const std::string& battery, const ChargePlan& plan) {
  const PowerSupply before = readPowerSupply(fs, battery);
  if (!before.isBattery() || before.isPeripheral()) return err("no such battery");
  const std::string dir = "/sys/class/power_supply/" + battery + "/";
  // The names of before Linux 5.9 second.
  const auto file = [&fs, &dir](bool end) {
    const std::string now = dir + (end ? "charge_control_end_threshold" : "charge_control_start_threshold");
    return fs.exists(now) ? now : dir + (end ? "charge_stop_threshold" : "charge_start_threshold");
  };
  if ((plan.start >= 0 && !fs.exists(file(false))) || (plan.end >= 0 && !fs.exists(file(true))))
    return err("this battery has no such limit");
  if (!plan.type.empty() && !before.offersChargeType(plan.type)) return err("this battery is not charged that way");
  const bool limits = plan.start >= 0 || plan.end >= 0;
  // One alone has to go with the other as it is.
  const int start = plan.start >= 0 ? plan.start : before.chargeStart,
            end = plan.end >= 0 ? plan.end : before.chargeEnd;
  if (limits && end >= 0 && start >= end) return err("bad charge limit");

  std::string e;
  const ChargeLimitFiles files{[&](bool end) { return static_cast<int>(fs.readInt(file(end)).value_or(-1)); },
                               [&](bool end, int percent, std::string* error) {
                                 return writeAttribute(fs, file(end), std::to_string(percent), error);
                               }};
  if (limits && !setChargeLimits(files, plan.start, plan.end, &e)) return err(e);
  // After the limits it is to use.
  if (!plan.type.empty() && !writeAttribute(fs, dir + "charge_types", plan.type, &e)) return err(e);
  const PowerSupply now = readPowerSupply(fs, battery);
  return "ok " + formatChargePlan({now.chargeTypes.selected, now.chargeStart, now.chargeEnd});
}

bool slowRequest(const std::string& op) {
  return op == "nvme-health" || op == "ata-smart" || op == "disk-read" || op == "gpu-clients" || op == "charge";
}

// The requests that wait for a drive, or for a laptop's firmware.
std::string askDevice(const SysFs& fs, const std::vector<std::string>& w) {
  const std::string& op = w[0];
  if (op == "nvme-health" && w.size() == 2) {
    if (!validNvmeName(w[1])) return err("bad controller name");
    return readNvmeHealth(fs, w[1]);
  }
  if (op == "ata-smart" && w.size() == 2) {
    if (!validScsiDiskName(w[1])) return err("bad disk name");
    return readAtaSmart(fs, w[1]);
  }

  if (op == "disk-read" && w.size() == 5) {
    if (!validBlockDiskName(w[1])) return err("bad disk name");
    const DiskTestSpec* spec = diskSpec(w[2]);
    if (!spec || spec->write) return err("not a read test");
    const auto ms = number(w[3]);
    const auto start = number(w[4]);
    if (!ms || *ms < 10 || *ms > 2000) return err("bad duration");
    if (!start) return err("bad start");
    return diskRead(fs, w[1], w[2], static_cast<int>(*ms), *start);
  }

  if (op == "charge" && w.size() == 5) {
    if (!validSupplyName(w[1])) return err("bad battery name");
    const auto plan = parseChargePlan(w[2] + " " + w[3] + " " + w[4]);
    if (!plan) return err("bad charge limit");
    return setCharge(fs, w[1], *plan);
  }
  return err("unknown request");
}

}  // namespace

std::string Executor::slowAnswer(const SysFs& fs, Cards& cards, const std::vector<std::string>& w) {
  if (w[0] == "charge") {
    const std::lock_guard<std::mutex> lock(cards.battery);
    return askDevice(fs, w);
  }
  if (w[0] != "gpu-clients") return askDevice(fs, w);
  if (w.size() != 2 || !validPciSlot(w[1])) return err("bad PCI address");
  const std::lock_guard<std::mutex> lock(cards.mutex);
  const int64_t ms = bootClockMs();
  const std::string clients = formatDrmClients(cards.clients.read(fs, w[1], static_cast<double>(ms) / 1000.0));
  return "ok " + std::to_string(ms) + (clients.empty() ? "" : " ") + clients;
}

std::string Executor::startJob(const std::string& request) {
  const auto w = words(request);
  if (w.empty() || !slowRequest(w[0])) return err("not a background request");
  // Asked again and again, a drive that has died would take every place, and
  // the others would get no answer either.
  for (const auto& [id, job] : jobs_) {
    const std::lock_guard<std::mutex> lock(job->mutex);
    if (!job->done && job->request == w) return err("busy");
  }
  // Answers nobody came back for make room first.
  for (auto it = jobs_.begin(); it != jobs_.end() && jobs_.size() >= kMaxJobs;) {
    const std::shared_ptr<Job> job = it->second;
    const std::lock_guard<std::mutex> lock(job->mutex);
    it = job->done ? jobs_.erase(it) : std::next(it);
  }
  if (jobs_.size() >= kMaxJobs) return err("busy");
  auto job = std::make_shared<Job>();
  job->request = w;
  try {
    std::thread([job, w, fs = fs_, cards = cards_] {
      std::string answer;
      try {
        answer = slowAnswer(fs, *cards, w);
      } catch (const std::exception&) {  // no memory, no threads: this request fails, not the fans' keeper
        answer = err("out of memory");
      }
      const std::lock_guard<std::mutex> lock(job->mutex);
      job->answer = std::move(answer);
      job->done = true;
    }).detach();
  } catch (const std::exception&) {
    return err("busy");
  }
  jobs_[nextJob_] = std::move(job);
  return "ok " + std::to_string(nextJob_++);
}

std::string Executor::jobResult(uint64_t id) {
  const auto it = jobs_.find(id);
  if (it == jobs_.end()) return err("no such job");
  const std::shared_ptr<Job> job = it->second;
  const std::lock_guard<std::mutex> lock(job->mutex);
  if (!job->done) return "ok wait";
  jobs_.erase(it);
  return "ok done " + job->answer;
}

std::string Executor::handle(const std::string& line) {
  const auto w = words(line);
  if (w.empty()) return err("empty request");
  const std::string& op = w[0];

  if (op == "hello" && w.size() == 2) {
    const auto v = number(w[1]);
    if (!v || *v != static_cast<uint64_t>(kProtocolVersion))
      return err("protocol version " + std::to_string(kProtocolVersion) + " expected");
    return "ok lhwmon-helper " + std::to_string(kProtocolVersion);
  }
  if (op == "ping" && w.size() == 1) return "ok";
  if (op == "quit" && w.size() == 1) {
    quit_ = true;
    return "ok";
  }
  if (op == "restore-all" && w.size() == 1) {
    restoreAll();
    return "ok";
  }
  if (op == "rapl" && w.size() == 1) return readRapl();
  if (op == "msr" && w.size() == 3) {
    const auto cpu = number(w[1]);
    const auto reg = number(w[2], true);
    if (!cpu || *cpu > 8191) return err("bad cpu");
    if (!reg || *reg > 0xffffffffULL || !msrAllowed(static_cast<uint32_t>(*reg))) return err("register not allowed");
    return readMsr(static_cast<int>(*cpu), static_cast<uint32_t>(*reg));
  }

  if (slowRequest(op)) return slowAnswer(fs_, *cards_, w);
  if (op == "bg" && w.size() > 1) return startJob(line.substr(line.find("bg") + 2));
  if (op == "result" && w.size() == 2) {
    const auto id = number(w[1]);
    return id ? jobResult(*id) : err("bad job");
  }

  if ((op == "pwm" || op == "pwm-mode") && w.size() == 4) {
    const std::string& hwmon = w[1];
    const auto ch = number(w[2]);
    const auto value = number(w[3]);
    if (!validHwmonName(hwmon)) return err("bad hwmon name");
    if (!ch || *ch < 1 || *ch > 32) return err("bad channel");
    const int channel = static_cast<int>(*ch);
    const bool mode = op == "pwm-mode";
    if (!value || *value > (mode ? 7u : 255u)) return err(mode ? "bad mode" : "bad duty");
    return setFan(hwmon, channel, mode, static_cast<int>(*value));
  }
  if (op == "fan-curve" && w.size() > 2) {
    if (!validHwmonName(w[1])) return err("bad hwmon name");
    std::vector<fan::CurvePoint> points;
    for (size_t i = 2; i < w.size(); i++) {
      const size_t colon = w[i].find(':');
      if (colon == std::string::npos) return err("bad curve");
      const auto temp = number(w[i].substr(0, colon)), duty = number(w[i].substr(colon + 1));
      if (!temp || *temp > 150 || !duty || *duty > 100 || points.size() >= 16) return err("bad curve");
      points.push_back({static_cast<double>(*temp), static_cast<double>(*duty)});
    }
    return setCurve(w[1], points);
  }
  if (op == "restore" && w.size() == 3) {
    const auto ch = number(w[2]);
    if (!validHwmonName(w[1]) || !ch) return err("bad channel");
    for (size_t i = 0; i < saved_.size();) {
      if (saved_[i].hwmon != w[1] || saved_[i].channel != static_cast<int>(*ch)) {
        i++;
        continue;
      }
      if (!restore(saved_[i])) return err("restore failed");
      forget(saved_.begin() + static_cast<std::ptrdiff_t>(i));
    }
    return "ok";  // or never touched: nothing to restore
  }
  return err("unknown request");
}

// ---- serve -------------------------------------------------------------

void serve(int inFd, int outFd, Executor& executor, const ServeOptions& options) {
  std::string buffer;
  int64_t lastRequest = nowMs();
  bool discarding = false;  // inside an over-long line
  while (!executor.quitRequested() && !(options.stop && *options.stop)) {
    pollfd p{inFd, POLLIN, 0};
    const int r = ::poll(&p, 1, 500);
    if (r < 0 && errno != EINTR) break;
    if (r > 0) {
      char chunk[512];
      const ssize_t n = ::read(inFd, chunk, sizeof chunk);
      if (n < 0 && errno == EINTR) continue;
      if (n <= 0) break;  // client gone: exit and restore
      buffer.append(chunk, static_cast<size_t>(n));
      size_t pos;
      while ((pos = buffer.find('\n')) != std::string::npos) {
        std::string line = buffer.substr(0, pos);
        buffer.erase(0, pos + 1);
        lastRequest = nowMs();
        if (discarding) {
          discarding = false;
          continue;
        }
        if (!line.empty() && line.back() == '\r') line.pop_back();
        std::string answer;
        try {
          answer = executor.handle(line);
        } catch (const std::exception&) {
          answer = err("out of memory");
        }
        if (!writeAll(outFd, answer + "\n")) {
          executor.restoreForGood();
          return;
        }
        if (executor.quitRequested()) break;
      }
      if (buffer.size() > kMaxLine) {
        buffer.clear();
        discarding = true;
        if (!writeAll(outFd, err("request too long") + "\n")) break;
      }
    }
    // What cannot be put back is tried again at every turn.
    if (executor.controlling() && nowMs() - lastRequest > options.watchdogMs) executor.restoreAll();
  }
  executor.restoreForGood();
}

// ---- HelperClient ------------------------------------------------------

HelperClient::~HelperClient() { stop(); }

void HelperClient::stop() {
  cancelStart_ = true;
  const std::lock_guard<std::mutex> lock(mutex_);
  stopLocked();
}

bool HelperClient::reap(int timeoutMs) {
  const int64_t deadline = nowMs() + timeoutMs;
  while (::waitpid(pid_, nullptr, WNOHANG) == 0) {
    if (nowMs() >= deadline) return false;
    ::usleep(10 * 1000);
  }
  return true;
}

void HelperClient::stopLocked() {
  const bool served = running_.exchange(false);
  if (toHelper_ >= 0) ::close(toHelper_);  // EOF: the helper restores and exits
  if (fromHelper_ >= 0) ::close(fromHelper_);
  toHelper_ = fromHelper_ = -1;
  buffer_.clear();
  if (pid_ <= 0) return;
  // Give it a moment to restore the fans; SIGTERM does the same, later (and
  // closes a password prompt at once). It runs as root, so the signal may
  // be refused, and a drive that does not answer may keep the process from
  // going away: then it is left to end by itself, with the fans restored.
  if (!served || !reap(1000)) {
    ::kill(pid_, SIGTERM);
    reap(1000);
  }
  pid_ = -1;
}

std::optional<std::string> HelperClient::readLine(int timeoutMs, std::string* error) {
  const int64_t deadline = nowMs() + timeoutMs;
  for (;;) {
    if (const size_t pos = buffer_.find('\n'); pos != std::string::npos) {
      std::string line = buffer_.substr(0, pos);
      buffer_.erase(0, pos + 1);
      return line;
    }
    const int64_t left = deadline - nowMs();
    if (left <= 0) {
      if (error) *error = "the helper did not answer";
      return std::nullopt;
    }
    pollfd p{fromHelper_, POLLIN, 0};
    const int r = ::poll(&p, 1, static_cast<int>(std::min<int64_t>(left, running_ ? 1000 : 100)));
    if (!running_ && cancelStart_) {
      if (error) *error = "cancelled";
      return std::nullopt;
    }
    if (r < 0 && errno != EINTR) {
      if (error) *error = lhw::errnoText(errno);
      return std::nullopt;
    }
    if (r <= 0) continue;
    char chunk[1024];
    const ssize_t n = ::read(fromHelper_, chunk, sizeof chunk);
    if (n < 0 && errno == EINTR) continue;
    if (n <= 0) {
      if (error) *error = "the helper exited";
      return std::nullopt;
    }
    buffer_.append(chunk, static_cast<size_t>(n));
    if (buffer_.size() > 64 * 1024) {
      if (error) *error = "the helper sent garbage";
      return std::nullopt;
    }
  }
}

bool HelperClient::start(const std::vector<std::string>& argv, int timeoutMs, std::string* error) {
  const std::lock_guard<std::mutex> lock(mutex_);
  stopLocked();
  cancelStart_ = false;
  if (argv.empty()) {
    if (error) *error = "no helper command";
    return false;
  }
  int in[2], out[2];
  if (::pipe2(in, O_CLOEXEC) != 0) {
    if (error) *error = lhw::errnoText(errno);
    return false;
  }
  if (::pipe2(out, O_CLOEXEC) != 0) {
    if (error) *error = lhw::errnoText(errno);
    ::close(in[0]);
    ::close(in[1]);
    return false;
  }
  posix_spawn_file_actions_t actions;
  posix_spawn_file_actions_init(&actions);
  posix_spawn_file_actions_adddup2(&actions, in[0], STDIN_FILENO);
  posix_spawn_file_actions_adddup2(&actions, out[1], STDOUT_FILENO);
  std::vector<char*> args;
  for (const auto& a : argv) args.push_back(const_cast<char*>(a.c_str()));
  args.push_back(nullptr);
  pid_t pid = -1;
  const int rc = ::posix_spawn(&pid, args[0], &actions, nullptr, args.data(), environ);
  posix_spawn_file_actions_destroy(&actions);
  ::close(in[0]);
  ::close(out[1]);
  if (rc != 0) {
    ::close(in[1]);
    ::close(out[0]);
    if (error) *error = argv[0] + ": " + lhw::errnoText(rc);
    return false;
  }
  pid_ = pid;
  toHelper_ = in[1];
  fromHelper_ = out[0];

  std::string e;
  if (!writeAll(toHelper_, "hello " + std::to_string(kProtocolVersion) + "\n")) e = "the helper exited";
  std::optional<std::string> answer;
  if (e.empty()) answer = readLine(timeoutMs, &e);
  if (answer && answer->rfind("ok lhwmon-helper ", 0) == 0) {
    running_ = true;
    return true;
  }
  if (answer) e = *answer;

  // pkexec's exit codes tell a dismissed prompt from a failed one.
  ::close(toHelper_);
  toHelper_ = -1;
  int status = 0;
  pid_t waited = 0;
  for (int i = 0; i < 50 && waited == 0; i++) {
    waited = ::waitpid(pid_, &status, WNOHANG);
    if (waited == 0) ::usleep(10 * 1000);
  }
  if (waited == pid_ && WIFEXITED(status)) {
    if (WEXITSTATUS(status) == 126)
      e = "authorization was dismissed";
    else if (WEXITSTATUS(status) == 127)
      e = "not authorized (wrong password, or no polkit authentication agent)";
    pid_ = -1;
  }
  stopLocked();
  if (error) *error = e;
  return false;
}

std::optional<std::string> HelperClient::request(const std::string& line, int timeoutMs, std::string* error) {
  if (!running_) {  // without waiting for a start() in progress
    if (error) *error = "the helper is not running";
    return std::nullopt;
  }
  const std::lock_guard<std::mutex> lock(mutex_);
  return requestLocked(line, timeoutMs, error);
}

std::optional<std::string> HelperClient::requestLocked(const std::string& line, int timeoutMs, std::string* error) {
  if (!running_) {
    if (error) *error = "the helper is not running";
    return std::nullopt;
  }
  std::string e;
  if (!writeAll(toHelper_, line + "\n")) e = "the helper exited";
  std::optional<std::string> answer;
  if (e.empty()) answer = readLine(timeoutMs, &e);
  if (!answer) {
    // Lost or stuck: drop it, so the caller sees "not running" from now on.
    stopLocked();
    if (error) *error = e;
    return std::nullopt;
  }
  if (*answer == "ok") return std::string();
  if (answer->rfind("ok ", 0) == 0) return answer->substr(3);
  if (error) *error = answer->rfind("err ", 0) == 0 ? answer->substr(4) : *answer;
  return std::nullopt;
}

std::optional<uint64_t> HelperClient::submit(const std::string& line, std::string* error) {
  const auto answer = request("bg " + line, 3000, error);
  if (!answer) return std::nullopt;
  const auto id = number(*answer);
  if (!id && error) *error = "unreadable answer";
  return id;
}

HelperClient::JobAnswer HelperClient::poll(uint64_t job) {
  JobAnswer out;
  std::string e;
  const auto answer = request("result " + std::to_string(job), 3000, &e);
  if (answer && *answer == "wait") return out;
  out.done = true;
  if (!answer)
    out.error = e;
  else if (*answer == "done ok")
    out.payload = std::string();
  else if (answer->rfind("done ok ", 0) == 0)
    out.payload = answer->substr(8);
  else
    out.error = answer->rfind("done err ", 0) == 0 ? answer->substr(9) : "unreadable answer";
  return out;
}

std::optional<std::string> HelperClient::requestInBackground(const std::string& line, int timeoutMs,
                                                             std::string* error) {
  const int64_t deadline = nowMs() + timeoutMs;
  const auto job = submit(line, error);
  if (!job) return std::nullopt;
  for (useconds_t pause = 1000;; pause = std::min<useconds_t>(pause * 2, 20 * 1000)) {
    ::usleep(pause);
    JobAnswer a = poll(*job);
    if (a.done) {
      if (!a.payload && error) *error = a.error;
      return a.payload;
    }
    if (nowMs() >= deadline) {
      if (error) *error = "the drive did not answer";
      return std::nullopt;
    }
  }
}

std::vector<std::string> helperCommand(const std::string& helperPath, const std::string& appImage, bool isRoot,
                                       const std::string& pkexec) {
  if (isRoot) return {helperPath};
  if (!appImage.empty()) return {pkexec, appImage, "--helper"};
  return {pkexec, helperPath};
}

std::map<std::string, uint64_t> parseRapl(const std::string& payload) {
  std::map<std::string, uint64_t> out;
  for (const auto& w : words(payload)) {
    const size_t eq = w.find('=');
    if (eq == std::string::npos || eq == 0) continue;
    if (auto v = number(w.substr(eq + 1))) out[w.substr(0, eq)] = *v;
  }
  return out;
}

}  // namespace lhw::priv
