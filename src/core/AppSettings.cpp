#include "AppSettings.h"

#include <algorithm>
#include <cstdlib>
#include <system_error>
#include <utility>

#include "SysFs.h"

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

namespace {
const std::string kOwnEntry = "X-lhwmon-AppImage=true";
}

std::string menuEntry(const std::string& packaged, const std::vector<std::string>& command, const std::string& icon) {
  std::string exec;
  for (const auto& arg : command) {
    if (!exec.empty()) exec += ' ';
    exec += quoteExecArg(arg);
  }
  std::string out;
  for (const std::string& line : splitLines(packaged)) {
    if (startsWith(line, "Exec=")) {
      out += "Exec=" + escapeString(exec) + '\n';
      if (!command.empty()) out += "TryExec=" + escapeString(command.front()) + '\n';
    } else if (startsWith(line, "Icon=")) {
      out += "Icon=" + escapeString(icon) + '\n';
    } else if (!line.empty()) {
      out += line + '\n';
    }
  }
  return out + kOwnEntry + '\n';
}

bool ownMenuEntry(const std::string& entry) {
  const auto lines = splitLines(entry);
  return std::find(lines.begin(), lines.end(), kOwnEntry) != lines.end();
}

namespace {

// The words of an entry's Exec line, the program first.
std::vector<std::string> execWords(const std::string& entry) {
  std::vector<std::string> words;
  for (const std::string& line : splitLines(entry)) {
    if (!startsWith(line, "Exec=")) continue;
    // Both escapes undone: the entry's own, then those of a quoted argument.
    std::string text;
    for (size_t i = 5; i < line.size(); i++) {
      if (line[i] == '\\' && i + 1 < line.size()) {
        const char c = line[++i];
        text += c == 'n' ? '\n' : c == 't' ? '\t' : c == 'r' ? '\r' : c;
      } else {
        text += line[i];
      }
    }
    for (size_t i = 0; i < text.size(); i++) {
      if (text[i] == ' ') continue;
      const bool quoted = text[i] == '"';
      std::string word;
      for (i += quoted ? 1 : 0; i < text.size(); i++) {
        if (quoted ? text[i] == '"' : text[i] == ' ') break;
        const bool more = i + 1 < text.size();
        if (more && ((quoted && text[i] == '\\') || (text[i] == '%' && text[i + 1] == '%'))) i++;
        word += text[i];
      }
      words.push_back(std::move(word));
    }
    break;
  }
  return words;
}

}  // namespace

std::string entryProgram(const std::string& entry) {
  const auto words = execWords(entry);
  return words.empty() ? std::string() : words.front();
}

std::string startedProgram(const std::string& entry) {
  const auto words = execWords(entry);
  size_t i = 0;
  if (!words.empty() && (words[0] == "env" || words[0] == "/usr/bin/env"))
    for (i = 1; i < words.size() && words[i][0] != '/' && words[i].find('=') != std::string::npos;) i++;
  return i < words.size() ? words[i] : std::string();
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
