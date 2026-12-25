#pragma once

#include <string>
#include <vector>

// A report of the whole machine: sections of named values and tables,
// written out as HTML, plain text or JSON. The UI fills it (in the user's
// language); this part only lays it out, and leaves out what identifies
// the machine when asked to.
namespace lhw {

// One value. `key` is stable and English (JSON uses it); `label` is what
// people read. Sensitive values (serial numbers, MAC addresses, UUIDs,
// addresses, names of networks and names people give) go when the report is
// private.
struct ReportField {
  std::string key, label, value;
  bool sensitive = false;
};

struct ReportColumn {
  std::string key, label;
  bool sensitive = false;
  bool numeric = false;  // right-aligned in HTML and text
};

struct ReportTable {
  std::string key, title;
  std::vector<ReportColumn> columns;
  std::vector<std::vector<std::string>> rows;  // one cell per column
};

// Written out as its fields, then its nested sections, then its tables.
struct ReportSection {
  std::string key, title;
  std::vector<ReportField> fields;
  std::vector<ReportTable> tables;
  std::vector<ReportSection> sections;  // nested: one per drive, per GPU, ...
  bool empty() const;
};

struct Report {
  std::string title;      // "lhwmon report"
  std::string generator;  // "lhwmon 0.5.0"
  std::string created;    // ISO 8601 with offset
  std::string createdLabel;
  std::vector<ReportSection> sections;
};

enum class ReportFormat { Html, Text, Json };

struct ReportOptions {
  bool privacy = true;
  std::string hidden = "(hidden)";  // what HTML and text show in place of a hidden value
  std::string privacyNote;          // a line saying identifiers were left out
  std::string language = "en";      // HTML lang attribute
};

std::string renderReport(const Report& report, ReportFormat format, const ReportOptions& options);

// "html", "htm" -> Html; "txt", "text" -> Text; "json" -> Json; false when unknown.
bool reportFormatFromExtension(const std::string& extension, ReportFormat* format);

// Replaces what identifies a machine or its owner wherever it stands in free
// text: MAC addresses ("aa:bb:cc:dd:ee:ff", also with '-' or '_'), network
// interfaces named after one ("enx001122334455"), UUIDs, and the folder names
// under /home and /media. The safety net for values not marked sensitive that
// still quote one; a private report also masks every sensitive value (a
// drive's serial number) that turns up in another place.
std::string redactIdentifiers(const std::string& text, const std::string& replacement);

// For tests and other writers.
std::string escapeHtml(const std::string& text);
std::string escapeJson(const std::string& text);

}  // namespace lhw
