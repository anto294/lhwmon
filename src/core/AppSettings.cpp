#include "AppSettings.h"

#include <algorithm>
#include <cstdlib>
#include <system_error>

namespace lhw {

const char* uiLanguageId(UiLanguage language) {
  switch (language) {
    case UiLanguage::English:
      return "en";
    case UiLanguage::Italian:
      return "it";
    case UiLanguage::System:
      break;
  }
  return "system";
}

std::optional<UiLanguage> parseUiLanguage(const std::string& id) {
  for (const UiLanguage l : {UiLanguage::System, UiLanguage::English, UiLanguage::Italian})
    if (id == uiLanguageId(l)) return l;
  return std::nullopt;
}

std::optional<std::string> uiLanguageTranslation(UiLanguage language) {
  switch (language) {
    case UiLanguage::English:
      return std::string();
    case UiLanguage::Italian:
      return std::string("it");
    case UiLanguage::System:
      break;
  }
  return std::nullopt;
}

const std::vector<int>& refreshIntervals() {
  static const std::vector<int> kIntervals{250, 500, 1000, 2000, 5000};
  return kIntervals;
}

int nearestRefreshInterval(int ms) {
  const auto& all = refreshIntervals();
  int best = kDefaultRefreshMs;
  long bestGap = -1;
  for (const int v : all) {
    const long gap = std::labs(static_cast<long>(v) - ms);
    if (bestGap < 0 || gap < bestGap) {
      best = v;
      bestGap = gap;
    }
  }
  return best;
}

std::string quoteExecArg(const std::string& arg) {
  // Reserved characters force quoting; inside quotes ", `, $ and \ are
  // escaped with a backslash.
  static const std::string kReserved = " \t\n\"'\\><~|&;$*?#()`";
  const bool quote = arg.empty() || arg.find_first_of(kReserved) != std::string::npos;
  std::string out;
  if (quote) out += '"';
  for (const char ch : arg) {
    if (ch == '%') {
      out += "%%";
      continue;
    }
    if (quote && (ch == '"' || ch == '`' || ch == '$' || ch == '\\')) out += '\\';
    out += ch;
  }
  if (quote) out += '"';
  return out;
}

namespace {

// Values of other keys: no newlines (each key is one line).
std::string oneLine(std::string s) {
  std::replace(s.begin(), s.end(), '\n', ' ');
  std::replace(s.begin(), s.end(), '\r', ' ');
  return s;
}

// The string escapes every value of a desktop entry goes through before
// Exec's own quoting is read: a backslash is written twice, so a literal
// one in a quoted argument ends up as four, as the specification says.
std::string escapeString(const std::string& s) {
  std::string out;
  for (const char ch : s) {
    if (ch == '\\')
      out += "\\\\";
    else if (ch == '\n')
      out += "\\n";
    else if (ch == '\t')
      out += "\\t";
    else if (ch == '\r')
      out += "\\r";
    else
      out += ch;
  }
  return out;
}

}  // namespace

std::string autostartEntry(const std::vector<std::string>& command, const std::string& name, const std::string& comment,
                           const std::string& icon) {
  std::string exec;
  for (const auto& arg : command) {
    if (!exec.empty()) exec += ' ';
    exec += quoteExecArg(arg);
  }
  return "[Desktop Entry]\n"
         "Type=Application\n"
         "Name=" +
         oneLine(name) +
         "\n"
         "Comment=" +
         oneLine(comment) +
         "\n"
         "Icon=" +
         oneLine(icon) +
         "\n"
         "Exec=" +
         escapeString(exec) +
         "\n"
         "Terminal=false\n"
         "X-GNOME-Autostart-enabled=true\n";
}

std::vector<std::string> relaunchCommand(const LaunchContext& context) {
  if (!context.flatpakId.empty()) return {"flatpak-spawn", "lhwmon"};
  if (!context.appImage.empty()) return {context.appImage};
  if (!context.executable.empty()) return {context.executable};
  return {};
}

std::vector<std::string> autostartCommand(const LaunchContext& context) {
  if (!context.flatpakId.empty()) return {};
  if (!context.appImage.empty()) return {context.appImage};
  if (!context.executable.empty()) return {context.executable};
  return {};
}

bool appOwnedPath(const std::filesystem::path& path) {
  if (!path.is_absolute()) return false;
  const std::filesystem::path p = path.lexically_normal();
  std::vector<std::string> parts;
  for (const auto& part : p.relative_path())
    if (!part.empty()) parts.push_back(part.string());
  if (parts.size() < 2) return false;
  const auto named = [](const std::string& s) { return s.find("lhwmon") != std::string::npos; };
  return named(parts.back()) || named(parts[parts.size() - 2]);
}

RemoveOutcome removePaths(const std::vector<std::filesystem::path>& paths) {
  RemoveOutcome out;
  for (const auto& p : paths) {
    if (p.empty()) continue;
    // A last guard against a wrong location ($HOME, /, a relative path):
    // only what is named after the app, or sits in a folder that is.
    if (!appOwnedPath(p)) {
      out.failed.push_back(p.string() + ": not a location of lhwmon's, left alone");
      continue;
    }
    std::error_code ec;
    const auto status = std::filesystem::symlink_status(p, ec);
    if (ec || !std::filesystem::exists(status)) continue;
    // A link is removed itself, never what it points to.
    const auto n = std::filesystem::remove_all(p, ec);
    if (ec) {
      out.failed.push_back(p.string() + ": " + ec.message());
      continue;
    }
    if (n > 0) out.removed++;
  }
  return out;
}

uint64_t diskUsage(const std::filesystem::path& path) {
  std::error_code ec;
  const auto status = std::filesystem::symlink_status(path, ec);
  if (ec) return 0;
  if (std::filesystem::is_regular_file(status)) {
    const auto size = std::filesystem::file_size(path, ec);
    return ec ? 0 : size;
  }
  if (!std::filesystem::is_directory(status)) return 0;
  uint64_t total = 0;
  for (auto it = std::filesystem::recursive_directory_iterator(
           path, std::filesystem::directory_options::skip_permission_denied, ec);
       !ec && it != std::filesystem::recursive_directory_iterator(); it.increment(ec)) {
    std::error_code fec;
    if (it->is_regular_file(fec) && !it->is_symlink(fec)) {
      const auto size = it->file_size(fec);
      if (!fec) total += size;
    }
  }
  return total;
}

}  // namespace lhw
