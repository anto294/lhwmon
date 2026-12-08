#include "Report.h"
#include "TestSupport.h"

using namespace lhw;

namespace {

bool contains(const std::string& s, const std::string& part) { return s.find(part) != std::string::npos; }

Report sample() {
  Report r;
  r.title = "lhwmon report";
  r.generator = "lhwmon 1.0";
  r.created = "2026-12-08T10:00:00+01:00";
  r.createdLabel = "Created";
  ReportSection net;
  net.key = "network";
  net.title = "Network";
  net.fields.push_back({"host", "Host name", "desk", true});
  net.fields.push_back({"dns", "DNS", "1.1.1.1"});
  net.fields.push_back({"note", "Note", "seen at 0a:1b:2c:3d:4e:5f\nsecond line"});
  ReportTable t;
  t.key = "interfaces";
  t.title = "Interfaces";
  t.columns = {{"name", "Name"}, {"mac", "MAC address", true}, {"speed", "Speed", false, true}};
  t.rows = {{"enp7s0", "aa:bb:cc:dd:ee:ff", "1000"}, {"wlan0", "11:22:33:44:55:66", "866"}};
  net.tables.push_back(t);
  ReportSection drive;
  drive.key = "drive";
  drive.title = "Samsung <SSD> & \"990\"";
  drive.fields.push_back({"serial", "Serial number", "S6B0NX0T123", true});
  net.sections.push_back(drive);
  net.sections.push_back(ReportSection{"blank", "Blank", {}, {}, {}});
  r.sections.push_back(net);
  r.sections.push_back(ReportSection{"empty", "Nothing here", {}, {}, {}});
  return r;
}

}  // namespace

TEST(report_private_text_hides_sensitive_values_and_macs) {
  ReportOptions o;
  o.privacy = true;
  o.hidden = "(hidden)";
  o.privacyNote = "Identifiers left out.";
  const std::string s = renderReport(sample(), ReportFormat::Text, o);
  CHECK(contains(s, "lhwmon report\n============="));
  CHECK(contains(s, "Identifiers left out."));
  CHECK(contains(s, "Host name  (hidden)"));
  CHECK(contains(s, "DNS        1.1.1.1"));
  CHECK(contains(s, "seen at (hidden)\n           second line"));  // continuation lined up
  CHECK(!contains(s, "aa:bb:cc"));
  CHECK(!contains(s, "S6B0NX0T123"));
  CHECK(!contains(s, "desk"));
  CHECK(contains(s, "  Name    MAC address  Speed"));
  CHECK(contains(s, "  enp7s0  (hidden)      1000"));
  CHECK(contains(s, "  wlan0   (hidden)       866"));  // numbers right-aligned
  CHECK(!contains(s, "Nothing here"));                 // empty sections are left out
  CHECK(!contains(s, "Blank"));
}

TEST(report_full_text_keeps_everything) {
  ReportOptions o;
  o.privacy = false;
  o.privacyNote = "Identifiers left out.";
  const std::string s = renderReport(sample(), ReportFormat::Text, o);
  CHECK(!contains(s, "Identifiers left out."));
  CHECK(contains(s, "aa:bb:cc:dd:ee:ff"));
  CHECK(contains(s, "0a:1b:2c:3d:4e:5f"));
  CHECK(contains(s, "S6B0NX0T123"));
  CHECK(contains(s, "Host name  desk"));
}

TEST(report_html_is_escaped_and_marks_hidden_values) {
  ReportOptions o;
  o.language = "it";
  o.hidden = "(nascosto)";
  const std::string s = renderReport(sample(), ReportFormat::Html, o);
  CHECK(s.rfind("<!DOCTYPE html>", 0) == 0);
  CHECK(contains(s, "<html lang=\"it\">"));
  CHECK(contains(s, "Samsung &lt;SSD&gt; &amp; &quot;990&quot;"));
  CHECK(contains(s, "<span class=\"hidden\">(nascosto)</span>"));
  CHECK(contains(s, "<a href=\"#network\">Network</a>"));
  CHECK(!contains(s, "#empty"));
  CHECK(contains(s, "<td class=\"num\">1000</td>"));
  CHECK(!contains(s, "S6B0NX0T123"));
  CHECK(contains(s, "</html>\n"));
}

TEST(report_json_leaves_sensitive_keys_out) {
  ReportOptions o;
  std::string s = renderReport(sample(), ReportFormat::Json, o);
  CHECK(contains(s, "\"private\": true"));
  CHECK(contains(s, "\"dns\": \"1.1.1.1\""));
  CHECK(!contains(s, "\"host\""));
  CHECK(!contains(s, "\"mac\""));
  CHECK(contains(s, "{\"name\": \"enp7s0\", \"speed\": \"1000\"}"));
  CHECK(contains(s, "\"note\": \"seen at (hidden)\\nsecond line\""));
  CHECK(contains(s, "\"title\": \"Samsung <SSD> & \\\"990\\\"\""));
  CHECK(!contains(s, "\"serial\""));
  CHECK(!contains(s, "\"empty\""));
  CHECK(!contains(s, "\"blank\""));

  o.privacy = false;
  s = renderReport(sample(), ReportFormat::Json, o);
  CHECK(contains(s, "\"private\": false"));
  CHECK(contains(s, "\"mac\": \"aa:bb:cc:dd:ee:ff\""));
  CHECK(contains(s, "\"serial\": \"S6B0NX0T123\""));
}

TEST(report_json_of_an_empty_report_is_valid) {
  Report r;
  r.title = "t";
  const std::string s = renderReport(r, ReportFormat::Json, ReportOptions{});
  CHECK(contains(s, "\"sections\": []\n}"));
}

TEST(mac_addresses_are_found_in_free_text) {
  CHECK_EQ(redactMacAddresses("a 00:11:22:AA:bb:cc b", "X"), std::string("a X b"));
  CHECK_EQ(redactMacAddresses("00-11-22-33-44-55", "X"), std::string("X"));
  CHECK_EQ(redactMacAddresses("fe80::1 and 2001:db8::1", "X"), std::string("fe80::1 and 2001:db8::1"));
  CHECK_EQ(redactMacAddresses("00:11:22:33:44:55:66", "X"), std::string("00:11:22:33:44:55:66"));  // longer run
  CHECK_EQ(redactMacAddresses("00:11-22:33:44:55", "X"), std::string("00:11-22:33:44:55"));        // mixed separators
  CHECK_EQ(redactMacAddresses("short", "X"), std::string("short"));
}

TEST(report_format_from_extension) {
  ReportFormat f{};
  CHECK(reportFormatFromExtension("HTML", &f) && f == ReportFormat::Html);
  CHECK(reportFormatFromExtension(".htm", &f) && f == ReportFormat::Html);
  CHECK(reportFormatFromExtension("txt", &f) && f == ReportFormat::Text);
  CHECK(reportFormatFromExtension("json", &f) && f == ReportFormat::Json);
  CHECK(!reportFormatFromExtension("pdf", &f));
}

TEST(json_escapes_control_characters) {
  CHECK_EQ(escapeJson(std::string("a\x01"
                                  "b\t\\")),
           std::string("a\\u0001b\\t\\\\"));
  CHECK_EQ(escapeHtml("<a href='x'>"), std::string("&lt;a href=&#39;x&#39;&gt;"));
}
