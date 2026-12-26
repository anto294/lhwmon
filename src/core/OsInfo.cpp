#include "OsInfo.h"

#include <sys/timex.h>
#include <utmp.h>

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <sstream>

namespace lhw {

namespace {

std::string text(const SysFs& fs, const std::string& path, size_t maxBytes = 64 * 1024) {
  return trim(fs.readText(path, maxBytes).value_or(""));
}

std::vector<std::string> split(const std::string& s, char sep) {
  std::vector<std::string> out;
  std::string cur;
  for (char c : s) {
    if (c == sep) {
      if (!trim(cur).empty()) out.push_back(trim(cur));
      cur.clear();
    } else {
      cur += c;
    }
  }
  if (!trim(cur).empty()) out.push_back(trim(cur));
  return out;
}

bool isFlagWord(const std::string& w) {
  if (w.empty()) return false;
  return std::all_of(w.begin(), w.end(),
                     [](char c) { return (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_'; });
}

// The text between the '(' at `open` and its matching ')'; `end` gets the
// position after the ')'.
std::string balanced(const std::string& s, size_t open, size_t* end) {
  int depth = 0;
  for (size_t i = open; i < s.size(); i++) {
    if (s[i] == '(') depth++;
    if (s[i] == ')' && --depth == 0) {
      *end = i + 1;
      return s.substr(open + 1, i - open - 1);
    }
  }
  *end = s.size();
  return s.substr(open + 1);
}

}  // namespace

// --- Kernel --------------------------------------------------------------

std::string KernelBuild::preemption() const {
  std::istringstream in(flags);
  std::vector<std::string> words;
  for (std::string w; in >> w;) words.push_back(w);
  for (const char* want : {"PREEMPT_RT", "PREEMPT_DYNAMIC", "PREEMPT_LAZY", "PREEMPT"})
    if (std::find(words.begin(), words.end(), want) != words.end()) return want;
  return {};
}

KernelBuild parseProcVersion(const std::string& textIn) {
  KernelBuild b;
  const std::string s = trim(textIn);
  size_t pos = s.find("version ");
  if (pos == std::string::npos) return b;
  pos = s.find(' ', pos + 8);  // after the release
  if (pos == std::string::npos) return b;
  while (pos < s.size() && s[pos] == ' ') pos++;
  if (pos < s.size() && s[pos] == '(') {
    b.builder = balanced(s, pos, &pos);
    while (pos < s.size() && s[pos] == ' ') pos++;
  }
  if (pos < s.size() && s[pos] == '(') {
    const std::string tools = balanced(s, pos, &pos);
    // Split at the top-level ", ": compiler, then linker.
    int depth = 0;
    size_t cut = std::string::npos;
    for (size_t i = 0; i + 1 < tools.size(); i++) {
      if (tools[i] == '(') depth++;
      if (tools[i] == ')') depth--;
      if (depth == 0 && tools[i] == ',' && tools[i + 1] == ' ') {
        cut = i;
        break;
      }
    }
    b.compiler = trim(tools.substr(0, cut));
    if (cut != std::string::npos) b.linker = trim(tools.substr(cut + 2));
  }
  const size_t hash = s.find('#', pos);
  if (hash == std::string::npos) return b;
  std::istringstream in(s.substr(hash + 1));
  in >> b.number;
  std::vector<std::string> flags;
  std::string w;
  std::string rest;
  while (in >> w) {
    if (isFlagWord(w)) {
      flags.push_back(w);
      continue;
    }
    std::getline(in, rest);
    rest = trim(w + rest);
    break;
  }
  for (size_t i = 0; i < flags.size(); i++) b.flags += (i ? " " : "") + flags[i];
  b.date = rest;
  return b;
}

std::vector<std::string> splitCommandLine(const std::string& line) {
  std::vector<std::string> out;
  std::string cur;
  bool quoted = false, any = false;
  for (char c : line) {
    if (c == '"') {
      quoted = !quoted;
      any = true;
    } else if ((c == ' ' || c == '\n' || c == '\t') && !quoted) {
      if (any) out.push_back(cur);
      cur.clear();
      any = false;
    } else {
      cur += c;
      any = true;
    }
  }
  if (any) out.push_back(cur);
  return out;
}

std::vector<int> taintBits(uint64_t mask) {
  std::vector<int> out;
  for (int bit = 0; bit < 64; bit++)
    if ((mask >> static_cast<unsigned>(bit)) & 1U) out.push_back(bit);
  return out;
}

char taintLetter(int bit) {
  static const char kLetters[] = "PFSRMBUDAWCIOELKXTNJZ";
  if (bit < 0 || bit >= static_cast<int>(sizeof(kLetters) - 1)) return '?';
  return kLetters[bit];
}

KernelSecurity readKernelSecurity(const SysFs& fs) {
  KernelSecurity k;
  const std::string lockdown = text(fs, "/sys/kernel/security/lockdown");
  const size_t open = lockdown.find('['), close = lockdown.find(']');
  if (open != std::string::npos && close != std::string::npos && close > open)
    k.lockdown = lockdown.substr(open + 1, close - open - 1);
  k.lsms = split(text(fs, "/sys/kernel/security/lsm"), ',');
  return k;
}

// --- Modules -------------------------------------------------------------

std::vector<KernelModule> parseProcModules(const std::string& textIn) {
  std::vector<KernelModule> out;
  for (const std::string& line : splitLines(textIn)) {
    std::istringstream in(line);
    KernelModule m;
    std::string deps, offset;
    if (!(in >> m.name >> m.size >> m.useCount >> deps >> m.state)) continue;
    in >> offset;
    std::string taint;
    if (in >> taint && taint.size() > 2 && taint.front() == '(' && taint.back() == ')')
      m.taint = taint.substr(1, taint.size() - 2);
    if (deps != "-") m.usedBy = split(deps, ',');
    out.push_back(std::move(m));
  }
  return out;
}

std::vector<KernelModule> readModules(const SysFs& fs) {
  auto mods = parseProcModules(fs.readText("/proc/modules", 1024 * 1024).value_or(""));
  for (auto& m : mods) {
    const std::string dir = "/sys/module/" + m.name + "/";
    m.version = text(fs, dir + "version");
    if (m.taint.empty()) m.taint = text(fs, dir + "taint");
  }
  std::sort(mods.begin(), mods.end(), [](const KernelModule& a, const KernelModule& b) { return a.name < b.name; });
  return mods;
}

// --- Init, packages, desktop ---------------------------------------------

std::string systemdVersionFromLibrary(const std::string& fileName) {
  const std::string prefix = "libsystemd-shared-";
  if (!startsWith(fileName, prefix)) return {};
  std::string v = fileName.substr(prefix.size());
  const size_t so = v.find(".so");
  if (so == std::string::npos) return {};
  v = v.substr(0, so);
  const size_t dash = v.find('-');
  if (dash != std::string::npos) v = v.substr(0, dash);
  return v;
}

InitSystem readInitSystem(const SysFs& fs) {
  InitSystem i;
  // In a sandbox pid 1 is the sandbox's own (bwrap), not the host's init.
  const std::string comm = fs.sandboxed() ? std::string() : text(fs, "/proc/1/comm");
  if (comm == "systemd" || fs.isDir("/run/systemd/system")) {
    i.name = "systemd";
    for (const char* dir : {"/usr/lib/systemd", "/lib/systemd", "/usr/lib64/systemd",
                            "/usr/lib/x86_64-linux-gnu/systemd", "/usr/lib/aarch64-linux-gnu/systemd"}) {
      for (const std::string& f : fs.list(dir)) {
        i.version = systemdVersionFromLibrary(f);
        if (!i.version.empty()) return i;
      }
    }
    return i;
  }
  if (comm == "openrc-init" || fs.isDir("/run/openrc"))
    i.name = "openrc";
  else if (comm == "runit" || comm == "runit-init")
    i.name = "runit";
  else if (startsWith(comm, "s6"))
    i.name = "s6";
  else if (comm == "dinit")
    i.name = "dinit";
  else if (comm == "init")
    i.name = "sysvinit";
  else
    i.name = comm;
  return i;
}

std::vector<PackageCount> readPackageCounts(const SysFs& fs, const std::string& home) {
  std::vector<PackageCount> out;
  const auto add = [&out](const char* manager, int count) {
    if (count > 0) out.push_back({manager, count});
  };
  int pacman = 0;
  for (const std::string& e : fs.list("/var/lib/pacman/local"))
    if (e != "ALPM_DB_VERSION") pacman++;
  add("pacman", pacman);

  int dpkg = 0;
  for (const std::string& line : splitLines(fs.readText("/var/lib/dpkg/status", 64 * 1024 * 1024).value_or("")))
    if (line == "Status: install ok installed") dpkg++;
  add("dpkg", dpkg);

  int apk = 0;
  for (const std::string& line : splitLines(fs.readText("/lib/apk/db/installed", 64 * 1024 * 1024).value_or("")))
    if (startsWith(line, "P:")) apk++;
  add("apk", apk);

  int flatpak = static_cast<int>(fs.list("/var/lib/flatpak/app").size());
  if (!home.empty()) flatpak += static_cast<int>(fs.list(home + "/.local/share/flatpak/app").size());
  add("flatpak", flatpak);

  int snap = 0;
  for (const std::string& e : fs.list("/snap"))
    if (e != "bin" && e != "README") snap++;
  add("snap", snap);
  return out;
}

std::string readDesktopVersion(const SysFs& fs, const std::string& desktop) {
  std::string lower;
  for (char c : desktop) lower += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  const auto firstRelease = [&fs](const std::string& path) -> std::string {
    const std::string xml = fs.readText(path, 1024 * 1024).value_or("");
    const size_t r = xml.find("<release ");
    if (r == std::string::npos) return {};
    const size_t v = xml.find("version=\"", r);
    if (v == std::string::npos) return {};
    const size_t e = xml.find('"', v + 9);
    return e == std::string::npos ? std::string() : xml.substr(v + 9, e - v - 9);
  };
  for (const std::string& part : split(lower, ':')) {
    if (part == "kde") return firstRelease("/usr/share/metainfo/org.kde.plasmashell.metainfo.xml");
    if (part == "gnome") {
      const std::string xml = fs.readText("/usr/share/gnome/gnome-version.xml").value_or("");
      const auto tag = [&xml](const std::string& name) {
        const size_t a = xml.find("<" + name + ">");
        const size_t b = xml.find("</" + name + ">");
        if (a == std::string::npos || b == std::string::npos || b < a) return std::string();
        return trim(xml.substr(a + name.size() + 2, b - a - name.size() - 2));
      };
      std::string v = tag("platform");
      if (!v.empty() && !tag("minor").empty()) v += "." + tag("minor");
      if (v.empty()) v = firstRelease("/usr/share/metainfo/org.gnome.Shell.metainfo.xml");
      return v;
    }
  }
  return {};
}

std::string readTimezone(const SysFs& fs) {
  const std::string target = fs.linkTarget("/etc/localtime");
  const size_t z = target.find("zoneinfo/");
  if (z != std::string::npos) return target.substr(z + 9);
  return text(fs, "/etc/timezone");
}

// --- Boots ---------------------------------------------------------------

std::vector<BootRecord> parseWtmp(const std::vector<uint8_t>& data, int64_t bootTime, size_t limit) {
  struct Event {
    int64_t time;
    int kind;  // 0 boot, 1 shutdown, 2 anything else (a login: the system was alive)
    std::string kernel;
  };
  std::vector<Event> events;
  const size_t n = data.size() / sizeof(utmp);
  events.reserve(n);
  for (size_t i = 0; i < n; i++) {
    utmp u{};
    std::memcpy(&u, data.data() + i * sizeof(utmp), sizeof(utmp));
    const int64_t t = u.ut_tv.tv_sec;
    if (t <= 0) continue;
    const std::string user(u.ut_user, strnlen(u.ut_user, sizeof(u.ut_user)));
    if (u.ut_type == BOOT_TIME) {
      events.push_back({t, 0, std::string(u.ut_host, strnlen(u.ut_host, sizeof(u.ut_host)))});
    } else if (u.ut_type == RUN_LVL && user == "shutdown") {
      events.push_back({t, 1, {}});
    } else {
      events.push_back({t, 2, {}});
    }
  }
  std::vector<BootRecord> boots;
  for (size_t i = 0; i < events.size(); i++) {
    if (events[i].kind != 0) continue;
    BootRecord b;
    b.start = events[i].time;
    b.kernel = events[i].kernel;
    int64_t lastSeen = b.start;
    bool ended = false, next = false;
    for (size_t j = i + 1; j < events.size(); j++) {
      if (events[j].kind == 0) {
        next = true;
        break;
      }
      lastSeen = std::max(lastSeen, events[j].time);
      if (events[j].kind == 1) {
        b.end = events[j].time;
        b.how = BootRecord::End::Clean;
        ended = true;
        break;
      }
    }
    if (!ended) {
      const bool current = !next && bootTime > 0 && b.start >= bootTime - 120 && b.start <= bootTime + 120;
      if (current) {
        b.how = BootRecord::End::Running;
        b.end = 0;
      } else {
        b.how = BootRecord::End::Unclean;
        b.end = lastSeen;
      }
    }
    boots.push_back(std::move(b));
  }
  std::reverse(boots.begin(), boots.end());
  if (boots.size() > limit) boots.resize(limit);
  return boots;
}

std::vector<BootRecord> readBootHistory(const SysFs& fs, int64_t bootTime, size_t limit) {
  // wtmp only grows (until log rotation): read its last 4 MiB, record aligned.
  std::ifstream in(fs.resolve("/var/log/wtmp"), std::ios::binary | std::ios::ate);
  if (!in) return {};
  const auto size = static_cast<int64_t>(in.tellg());
  const int64_t window = 4 * 1024 * 1024;
  int64_t from = std::max<int64_t>(0, size - window);
  from -= from % static_cast<int64_t>(sizeof(utmp));
  in.seekg(from);
  std::vector<uint8_t> data(static_cast<size_t>(size - from));
  in.read(reinterpret_cast<char*>(data.data()), static_cast<std::streamsize>(data.size()));
  data.resize(static_cast<size_t>(in.gcount()));
  return parseWtmp(data, bootTime, limit);
}

std::optional<int64_t> readBootTime(const SysFs& fs) {
  for (const std::string& line : splitLines(fs.readText("/proc/stat", 1024 * 1024).value_or(""))) {
    if (!startsWith(line, "btime ")) continue;
    const int64_t v = std::strtoll(line.c_str() + 6, nullptr, 10);
    if (v > 0) return v;
  }
  return std::nullopt;
}

SuspendStats readSuspendStats(const SysFs& fs) {
  SuspendStats s;
  if (auto v = fs.readInt("/sys/power/suspend_stats/success")) s.success = static_cast<int>(*v);
  if (auto v = fs.readInt("/sys/power/suspend_stats/fail")) s.failed = static_cast<int>(*v);
  s.lastFailedDevice = text(fs, "/sys/power/suspend_stats/last_failed_dev");
  return s;
}

std::optional<bool> clockSynchronized() {
  timex t{};
  const int state = adjtimex(&t);
  if (state < 0) return std::nullopt;
  return (static_cast<unsigned>(t.status) & static_cast<unsigned>(STA_UNSYNC)) == 0;
}

}  // namespace lhw
