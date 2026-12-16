#include "Report.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <sstream>

#include "Format.h"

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

class Renderer {
 public:
  Renderer(const Report& report, const ReportOptions& options) : report_(report), options_(options) {}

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

  // The value as written out: hidden, or with stray MAC addresses masked.
  std::string shown(const std::string& value, bool sensitive) const {
    if (hides(sensitive)) return options_.hidden;
    return options_.privacy ? redactMacAddresses(value, options_.hidden) : value;
  }

  void textSection(std::ostringstream& out, const ReportSection& s, int depth) {
    if (s.empty()) return;
    out << '\n' << s.title << '\n' << std::string(displayWidth(s.title), depth == 0 ? '-' : '~') << '\n';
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
    return escapeHtml(shown(value, false));
  }

  void htmlSection(std::ostringstream& out, const ReportSection& s, int level) {
    if (s.empty()) return;
    const int h = std::min(level, 4);
    out << "<section";
    if (level == 2) out << " id=\"" << escapeHtml(s.key) << "\"";
    out << ">\n<h" << h << ">" << escapeHtml(s.title) << "</h" << h << ">\n";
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

  std::string jsonString(const std::string& value) const {
    return "\"" + escapeJson(options_.privacy ? redactMacAddresses(value, options_.hidden) : value) + "\"";
  }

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
        << in1 << "\"title\": \"" << escapeJson(s.title) << "\"";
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

std::string redactMacAddresses(const std::string& text, const std::string& replacement) {
  // Six hex pairs with one separator kind, not inside a longer run of hex
  // digits or separators (IPv6 addresses use single colons between groups
  // of up to four digits, so "fe80::1" never matches).
  constexpr size_t kLen = 17;
  if (text.size() < kLen) return text;
  std::string out;
  size_t i = 0;
  while (i < text.size()) {
    bool mac = false;
    if (i + kLen <= text.size() && (i == 0 || (!isHex(text[i - 1]) && text[i - 1] != ':' && text[i - 1] != '-'))) {
      const char sep = text[i + 2];
      mac = sep == ':' || sep == '-';
      for (size_t k = 0; mac && k < 6; k++) {
        const size_t at = i + k * 3;
        mac = isHex(text[at]) && isHex(text[at + 1]) && (k == 5 || text[at + 2] == sep);
      }
      if (mac && i + kLen < text.size()) {
        const char next = text[i + kLen];
        mac = !isHex(next) && next != ':' && next != '-';
      }
    }
    if (mac) {
      out += replacement;
      i += kLen;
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
