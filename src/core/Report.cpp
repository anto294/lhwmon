#include "Report.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <sstream>
#include <utility>

#include "Format.h"
#include "SysFs.h"

namespace lhw {

bool ReportSection::empty() const {
  if (!fields.empty()) return false;
  for (const auto& t : tables)
    if (!t.rows.empty()) return false;
  return std::all_of(sections.begin(), sections.end(), [](const ReportSection& s) { return s.empty(); });
}

namespace {

bool isHex(char c) { return std::isxdigit(static_cast<unsigned char>(c)) != 0; }

// Characters as people count them: UTF-8 lead bytes only.
size_t displayWidth(const std::string& s) {
  size_t n = 0;
  for (const char c : s)
    if ((static_cast<unsigned char>(c) & 0xC0U) != 0x80U) n++;
  return n;
}

std::string pad(const std::string& s, size_t width, bool right = false) {
  const size_t w = displayWidth(s);
  if (w >= width) return s;
  const std::string fill(width - w, ' ');
  return right ? fill + s : s + fill;
}

bool isAlnum(char c) { return std::isalnum(static_cast<unsigned char>(c)) != 0; }

std::string lower(std::string s) {
  std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
  return s;
}

// The sensitive values of a report, to be masked wherever else they stand:
// firmware lists drives by serial number, folders carry a disk's label.
class Secrets {
 public:
  Secrets(const Report& report, bool wanted) {
    if (!wanted) return;
    for (const auto& s : report.sections) collect(s);
    // The longest first: one may be part of another.
    std::sort(values_.begin(), values_.end(), [](const std::string& a, const std::string& b) {
      return a.size() != b.size() ? a.size() > b.size() : a < b;
    });
    values_.erase(std::unique(values_.begin(), values_.end()), values_.end());
  }

  std::string mask(const std::string& text, const std::string& replacement) const {
    std::string out = text, low = lower(text);
    for (const std::string& v : values_) {
      for (size_t at = 0; (at = low.find(v, at)) != std::string::npos;) {
        const size_t end = at + v.size();
        // A whole word, not a piece of another number.
        if ((at > 0 && isAlnum(low[at - 1])) || (end < low.size() && isAlnum(low[end]))) {
          at++;
          continue;
        }
        out.replace(at, v.size(), replacement);
        low.replace(at, v.size(), std::string(replacement.size(), ' '));
        at += replacement.size();
      }
    }
    return out;
  }

 private:
  void collect(const ReportSection& s) {
    for (const auto& f : s.fields)
      if (f.sensitive) add(f.value);
    for (const auto& t : s.tables) {
      for (size_t c = 0; c < t.columns.size(); c++) {
        if (!t.columns[c].sensitive) continue;
        for (const auto& row : t.rows)
          if (c < row.size()) add(row[c]);
      }
    }
    for (const auto& sub : s.sections) collect(sub);
  }

  // Only what cannot be an ordinary word or number: long enough, in one
  // piece, with a digit, and not one character over and over.
  void add(const std::string& value) {
    std::istringstream parts(value);
    for (std::string v; std::getline(parts, v, ',');) {
      v = lower(trim(v));
      if (v.size() < 8 || v.find_first_of(" \t\n") != std::string::npos) continue;
      if (v.find_first_of("0123456789") == std::string::npos) continue;
      if (v.find_first_not_of(v.front()) == std::string::npos) continue;
      values_.push_back(std::move(v));
    }
  }

  std::vector<std::string> values_;  // lower case
};

class Renderer {
 public:
  Renderer(const Report& report, const ReportOptions& options)
      : report_(report), options_(options), secrets_(report, options.privacy) {}

  std::string text() {
    std::ostringstream out;
    out << report_.title << '\n' << std::string(displayWidth(report_.title), '=') << '\n';
    out << report_.generator << '\n';
    if (!report_.created.empty()) out << report_.createdLabel << ": " << report_.created << '\n';
    if (options_.privacy && !options_.privacyNote.empty()) out << options_.privacyNote << '\n';
    for (const auto& s : report_.sections) textSection(out, s, 0);
    return out.str();
  }

  std::string html() {
    std::ostringstream out;
    out << "<!DOCTYPE html>\n<html lang=\"" << escapeHtml(options_.language) << "\">\n<head>\n"
        << "<meta charset=\"utf-8\">\n<meta name=\"viewport\" content=\"width=device-width, initial-scale=1\">\n"
        << "<meta name=\"generator\" content=\"" << escapeHtml(report_.generator) << "\">\n"
        << "<title>" << escapeHtml(report_.title) << "</title>\n<style>\n"
        << kCss << "</style>\n</head>\n<body>\n"
        << "<header>\n<h1>" << escapeHtml(report_.title) << "</h1>\n<p class=\"meta\">"
        << escapeHtml(report_.generator);
    if (!report_.created.empty())
      out << " · " << escapeHtml(report_.createdLabel) << ": <time datetime=\"" << escapeHtml(report_.created) << "\">"
          << escapeHtml(report_.created) << "</time>";
    out << "</p>\n";
    if (options_.privacy && !options_.privacyNote.empty())
      out << "<p class=\"note\">" << escapeHtml(options_.privacyNote) << "</p>\n";
    out << "<nav>\n<ul>\n";
    for (const auto& s : report_.sections) {
      if (s.empty()) continue;
      out << "<li><a href=\"#" << escapeHtml(s.key) << "\">" << escapeHtml(s.title) << "</a></li>\n";
    }
    out << "</ul>\n</nav>\n</header>\n<main>\n";
    for (const auto& s : report_.sections) htmlSection(out, s, 2);
    out << "</main>\n</body>\n</html>\n";
    return out.str();
  }

  std::string json() {
    std::ostringstream out;
    out << "{\n  \"title\": \"" << escapeJson(report_.title) << "\",\n  \"generator\": \""
        << escapeJson(report_.generator) << "\",\n  \"created\": \"" << escapeJson(report_.created)
        << "\",\n  \"private\": " << (options_.privacy ? "true" : "false") << ",\n  \"sections\": ";
    jsonSections(out, report_.sections, 1);
    out << "\n}\n";
    return out.str();
  }

 private:
  static constexpr const char* kCss =
      ":root { color-scheme: light dark; --fg: #1d2330; --muted: #667085; --line: #d9dee7; --head: #f3f5f9;"
      " --accent: #2f6fde; }\n"
      "@media (prefers-color-scheme: dark) { :root { --fg: #e6e9ef; --muted: #98a2b3; --line: #2e3442;"
      " --head: #1b202b; --accent: #6ea2ff; } body { background: #12151c; } }\n"
      "body { font: 14px/1.45 system-ui, sans-serif; color: var(--fg); margin: 0 auto; max-width: 1100px;"
      " padding: 24px; }\n"
      "h1 { font-size: 26px; margin: 0 0 4px; }\n"
      "h2 { font-size: 20px; margin: 36px 0 12px; padding-bottom: 6px; border-bottom: 2px solid var(--accent); }\n"
      "h3 { font-size: 16px; margin: 22px 0 8px; }\n"
      "h4 { font-size: 14px; margin: 16px 0 6px; color: var(--muted); }\n"
      ".meta, .note { color: var(--muted); margin: 2px 0; }\n"
      "nav ul { list-style: none; padding: 0; display: flex; flex-wrap: wrap; gap: 6px 14px; }\n"
      "a { color: var(--accent); text-decoration: none; }\n"
      "table { border-collapse: collapse; margin: 6px 0 10px; }\n"
      "th, td { text-align: left; vertical-align: top; padding: 4px 10px; border-bottom: 1px solid var(--line); }\n"
      "thead th { background: var(--head); }\n"
      "table.fields th { font-weight: normal; color: var(--muted); white-space: nowrap; }\n"
      "td.num { text-align: right; font-variant-numeric: tabular-nums; }\n"
      "td { white-space: pre-wrap; }\n"
      ".hidden { color: var(--muted); font-style: italic; }\n"
      ".scroll { overflow-x: auto; }\n";

  bool hides(bool sensitive) const { return options_.privacy && sensitive; }

  // The value as written out: hidden, or with stray identifiers masked.
  std::string shown(const std::string& value, bool sensitive = false) const {
    if (hides(sensitive)) return options_.hidden;
    if (!options_.privacy) return value;
    return redactIdentifiers(secrets_.mask(value, options_.hidden), options_.hidden);
  }

  void textSection(std::ostringstream& out, const ReportSection& s, int depth) {
    if (s.empty()) return;
    const std::string title = shown(s.title);
    out << '\n' << title << '\n' << std::string(displayWidth(title), depth == 0 ? '-' : '~') << '\n';
    size_t width = 0;
    for (const auto& f : s.fields) width = std::max(width, displayWidth(f.label));
    for (const auto& f : s.fields) {
      std::string value = shown(f.value, f.sensitive);
      // Continuation lines line up under the value.
      std::string indent(width + 2, ' ');
      size_t at = 0;
      while ((at = value.find('\n', at)) != std::string::npos) {
        value.insert(at + 1, indent);
        at += indent.size() + 1;
      }
      out << pad(f.label, width) << "  " << value << '\n';
    }
    for (const auto& sub : s.sections) textSection(out, sub, depth + 1);
    for (const auto& t : s.tables) textTable(out, t);
  }

  void textTable(std::ostringstream& out, const ReportTable& t) {
    if (t.rows.empty()) return;
    out << '\n';
    if (!t.title.empty()) out << t.title << ":\n";
    std::vector<std::vector<std::string>> cells;
    std::vector<size_t> width(t.columns.size(), 0);
    for (size_t c = 0; c < t.columns.size(); c++) width[c] = displayWidth(t.columns[c].label);
    for (const auto& row : t.rows) {
      std::vector<std::string> line;
      for (size_t c = 0; c < t.columns.size(); c++) {
        std::string v = c < row.size() ? shown(row[c], t.columns[c].sensitive) : std::string();
        std::replace(v.begin(), v.end(), '\n', ' ');
        width[c] = std::max(width[c], displayWidth(v));
        line.push_back(std::move(v));
      }
      cells.push_back(std::move(line));
    }
    auto writeLine = [&](const std::vector<std::string>& line, bool header) {
      std::string s = "  ";
      for (size_t c = 0; c < line.size(); c++) {
        const bool last = c + 1 == line.size();
        const bool right = !header && t.columns[c].numeric;
        s += last && !right ? line[c] : pad(line[c], width[c], right);
        if (!last) s += "  ";
      }
      while (!s.empty() && s.back() == ' ') s.pop_back();
      out << s << '\n';
    };
    std::vector<std::string> header;
    header.reserve(t.columns.size());
    for (const auto& col : t.columns) header.push_back(col.label);
    writeLine(header, true);
    std::vector<std::string> rule;
    rule.reserve(width.size());
    for (size_t c = 0; c < width.size(); c++) rule.emplace_back(width[c], '-');
    writeLine(rule, true);
    for (const auto& line : cells) writeLine(line, false);
  }

  std::string htmlValue(const std::string& value, bool sensitive) const {
    if (hides(sensitive)) return "<span class=\"hidden\">" + escapeHtml(options_.hidden) + "</span>";
    return escapeHtml(shown(value));
  }

  void htmlSection(std::ostringstream& out, const ReportSection& s, int level) {
    if (s.empty()) return;
    const int h = std::min(level, 4);
    out << "<section";
    if (level == 2) out << " id=\"" << escapeHtml(s.key) << "\"";
    out << ">\n<h" << h << ">" << escapeHtml(shown(s.title)) << "</h" << h << ">\n";
    if (!s.fields.empty()) {
      out << "<table class=\"fields\">\n";
      for (const auto& f : s.fields)
        out << "<tr><th>" << escapeHtml(f.label) << "</th><td>" << htmlValue(f.value, f.sensitive) << "</td></tr>\n";
      out << "</table>\n";
    }
    for (const auto& sub : s.sections) htmlSection(out, sub, level + 1);
    for (const auto& t : s.tables) {
      if (t.rows.empty()) continue;
      if (!t.title.empty()) out << "<h4>" << escapeHtml(t.title) << "</h4>\n";
      out << "<div class=\"scroll\"><table>\n<thead><tr>";
      for (const auto& c : t.columns) out << "<th>" << escapeHtml(c.label) << "</th>";
      out << "</tr></thead>\n<tbody>\n";
      for (const auto& row : t.rows) {
        out << "<tr>";
        for (size_t c = 0; c < t.columns.size(); c++) {
          out << (t.columns[c].numeric ? "<td class=\"num\">" : "<td>")
              << htmlValue(c < row.size() ? row[c] : std::string(), t.columns[c].sensitive) << "</td>";
        }
        out << "</tr>\n";
      }
      out << "</tbody>\n</table></div>\n";
    }
    out << "</section>\n";
  }

  static std::string indent(int depth) { return std::string(static_cast<size_t>(depth) * 2, ' '); }

  std::string jsonString(const std::string& value) const { return "\"" + escapeJson(shown(value)) + "\""; }

  void jsonSections(std::ostringstream& out, const std::vector<ReportSection>& sections, int depth) {
    std::vector<const ReportSection*> list;
    for (const auto& s : sections)
      if (!s.empty()) list.push_back(&s);
    if (list.empty()) {
      out << "[]";
      return;
    }
    out << "[\n";
    for (size_t i = 0; i < list.size(); i++) {
      jsonSection(out, *list[i], depth + 1);
      out << (i + 1 < list.size() ? ",\n" : "\n");
    }
    out << indent(depth) << "]";
  }

  void jsonSection(std::ostringstream& out, const ReportSection& s, int depth) {
    const std::string in = indent(depth), in1 = indent(depth + 1), in2 = indent(depth + 2);
    out << in << "{\n"
        << in1 << "\"key\": \"" << escapeJson(s.key) << "\",\n"
        << in1 << "\"title\": " << jsonString(s.title);
    std::vector<const ReportField*> fields;
    for (const auto& f : s.fields)
      if (!hides(f.sensitive)) fields.push_back(&f);
    if (!fields.empty()) {
      out << ",\n" << in1 << "\"fields\": {\n";
      for (size_t i = 0; i < fields.size(); i++)
        out << in2 << "\"" << escapeJson(fields[i]->key) << "\": " << jsonString(fields[i]->value)
            << (i + 1 < fields.size() ? ",\n" : "\n");
      out << in1 << "}";
    }
    std::vector<const ReportTable*> tables;
    for (const auto& t : s.tables)
      if (!t.rows.empty()) tables.push_back(&t);
    if (!tables.empty()) {
      out << ",\n" << in1 << "\"tables\": {\n";
      for (size_t i = 0; i < tables.size(); i++) {
        const auto& t = *tables[i];
        out << in2 << "\"" << escapeJson(t.key) << "\": [\n";
        for (size_t r = 0; r < t.rows.size(); r++) {
          out << indent(depth + 3) << "{";
          bool first = true;
          for (size_t c = 0; c < t.columns.size(); c++) {
            if (hides(t.columns[c].sensitive)) continue;
            out << (first ? "" : ", ") << "\"" << escapeJson(t.columns[c].key)
                << "\": " << jsonString(c < t.rows[r].size() ? t.rows[r][c] : std::string());
            first = false;
          }
          out << "}" << (r + 1 < t.rows.size() ? ",\n" : "\n");
        }
        out << in2 << "]" << (i + 1 < tables.size() ? ",\n" : "\n");
      }
      out << in1 << "}";
    }
    if (std::any_of(s.sections.begin(), s.sections.end(), [](const ReportSection& x) { return !x.empty(); })) {
      out << ",\n" << in1 << "\"sections\": ";
      jsonSections(out, s.sections, depth + 1);
    }
    out << "\n" << in << "}";
  }

  const Report& report_;
  const ReportOptions& options_;
  const Secrets secrets_;
};

}  // namespace

std::string renderReport(const Report& report, ReportFormat format, const ReportOptions& options) {
  Renderer r(report, options);
  switch (format) {
    case ReportFormat::Html:
      return r.html();
    case ReportFormat::Json:
      return r.json();
    case ReportFormat::Text:
      break;
  }
  return r.text();
}

bool reportFormatFromExtension(const std::string& extension, ReportFormat* format) {
  std::string e = extension;
  if (!e.empty() && e.front() == '.') e.erase(0, 1);
  std::transform(e.begin(), e.end(), e.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
  ReportFormat f{};
  if (e == "html" || e == "htm")
    f = ReportFormat::Html;
  else if (e == "txt" || e == "text")
    f = ReportFormat::Text;
  else if (e == "json")
    f = ReportFormat::Json;
  else
    return false;
  if (format != nullptr) *format = f;
  return true;
}

namespace {

// How long the identifier that starts at `i` is; 0 when there is none.

// Six hex pairs with one kind of separator, not inside a longer run of them
// (IPv6 addresses use single colons between groups of up to four digits, so
// "fe80::1" never matches).
size_t macAt(const std::string& s, size_t i) {
  constexpr size_t kLen = 17;
  if (i + kLen > s.size()) return 0;
  const char sep = s[i + 2];
  if (sep != ':' && sep != '-' && sep != '_') return 0;
  for (size_t k = 0; k < 6; k++) {
    const size_t at = i + k * 3;
    if (!isHex(s[at]) || !isHex(s[at + 1]) || (k < 5 && s[at + 2] != sep)) return 0;
  }
  // "dev_AA_BB_…": there the separator comes before the address too.
  const auto goesOn = [sep](char c) { return isHex(c) || (c == sep && sep != '_'); };
  if (i > 0 && goesOn(s[i - 1])) return 0;
  if (i + kLen < s.size() && goesOn(s[i + kLen])) return 0;
  return kLen;
}

size_t uuidAt(const std::string& s, size_t i) {
  constexpr size_t kLen = 36;
  if (i + kLen > s.size() || (i > 0 && isAlnum(s[i - 1])) || (i + kLen < s.size() && isAlnum(s[i + kLen]))) return 0;
  for (size_t k = 0; k < kLen; k++) {
    const bool dash = k == 8 || k == 13 || k == 18 || k == 23;
    if (dash ? s[i + k] != '-' : !isHex(s[i + k])) return 0;
  }
  return kLen;
}

// The address in "enx001122334455": `i` is just after the "x".
size_t interfaceAddressAt(const std::string& s, size_t i) {
  constexpr size_t kLen = 12;
  if (i < 3 || i + kLen > s.size() || s[i - 1] != 'x' || (i > 3 && isAlnum(s[i - 4]))) return 0;
  const std::string kind = s.substr(i - 3, 2);
  if (kind != "en" && kind != "wl" && kind != "ww" && kind != "sl" && kind != "ib") return 0;
  for (size_t k = 0; k < kLen; k++)
    if (!isHex(s[i + k])) return 0;
  return i + kLen < s.size() && isAlnum(s[i + kLen]) ? 0 : kLen;
}

// The name after "/home/", and all that follows "/media/" (the user, then the
// name of the disk). A list of folders has commas.
size_t folderAt(const std::string& s, size_t i) {
  const auto after = [&s, i](const std::string& prefix) {
    return i >= prefix.size() && s.compare(i - prefix.size(), prefix.size(), prefix) == 0;
  };
  const bool home = after("/home/");
  if (!home && !after("/media/")) return 0;
  const size_t end = s.find_first_of(home ? "/,\n" : ",\n", i);
  return (end == std::string::npos ? s.size() : end) - i;
}

}  // namespace

std::string redactIdentifiers(const std::string& text, const std::string& replacement) {
  std::string out;
  size_t i = 0;
  while (i < text.size()) {
    size_t length = 0;
    for (const auto find : {uuidAt, macAt, interfaceAddressAt, folderAt})
      if (length == 0) length = find(text, i);
    if (length > 0) {
      out += replacement;
      i += length;
    } else {
      out += text[i++];
    }
  }
  return out;
}

std::string escapeHtml(const std::string& text) {
  std::string out;
  out.reserve(text.size());
  for (const char c : text) {
    switch (c) {
      case '&':
        out += "&amp;";
        break;
      case '<':
        out += "&lt;";
        break;
      case '>':
        out += "&gt;";
        break;
      case '"':
        out += "&quot;";
        break;
      case '\'':
        out += "&#39;";
        break;
      default:
        out += c;
    }
  }
  return out;
}

std::string escapeJson(const std::string& text) {
  std::string out;
  out.reserve(text.size());
  for (const char c : validUtf8(text)) {
    const auto u = static_cast<unsigned char>(c);
    switch (c) {
      case '"':
        out += "\\\"";
        break;
      case '\\':
        out += "\\\\";
        break;
      case '\n':
        out += "\\n";
        break;
      case '\r':
        out += "\\r";
        break;
      case '\t':
        out += "\\t";
        break;
      default:
        if (u < 0x20U) {
          char buf[8];
          std::snprintf(buf, sizeof buf, "\\u%04x", u);
          out += buf;
        } else {
          out += c;
        }
    }
  }
  return out;
}

}  // namespace lhw
