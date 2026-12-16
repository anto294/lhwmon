#include "SensorLog.h"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <ctime>
#include <filesystem>
#include <system_error>

namespace fs = std::filesystem;

namespace lhw {

namespace {

std::tm localTm(double seconds, int* millis = nullptr) {
  double whole = std::floor(seconds);
  int ms = static_cast<int>(std::lround((seconds - whole) * 1000));
  if (ms >= 1000) {
    whole += 1;
    ms -= 1000;
  }
  if (millis) *millis = ms;
  const std::time_t t = static_cast<std::time_t>(whole);
  std::tm tm{};
  localtime_r(&t, &tm);
  return tm;
}

int localDay(double seconds) {
  const std::tm tm = localTm(seconds);
  return (tm.tm_year + 1900) * 1000 + tm.tm_yday;
}

const char* extension(LogFormat f) { return f == LogFormat::Csv ? ".csv" : ".jsonl"; }

// to_chars ignores the locale (Qt sets the user's, which may use a comma).
std::string number(double v, int decimals) {
  char buf[64];
  const auto r = std::to_chars(buf, buf + sizeof buf, v, std::chars_format::fixed, std::clamp(decimals, 0, 9));
  std::string s(buf, r.ptr);
  if (s.find_first_not_of("-0.") == std::string::npos) s = decimals > 0 ? "0." + std::string(decimals, '0') : "0";
  return s;
}

std::string csvField(const std::string& s) {
  if (s.find_first_of(",\"\n\r") == std::string::npos) return s;
  std::string out = "\"";
  for (char c : s) {
    if (c == '"') out += '"';
    out += c;
  }
  return out + '"';
}

std::string jsonString(const std::string& s) {
  std::string out = "\"";
  for (unsigned char c : s) {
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
        if (c < 0x20) {
          char buf[8];
          std::snprintf(buf, sizeof buf, "\\u%04x", c);
          out += buf;
        } else {
          out += static_cast<char>(c);
        }
    }
  }
  return out + '"';
}

// "prefix-YYYY-MM-DD_HH-MM-SS" then optionally "-N", then the extension.
bool isLogName(const std::string& name, const std::string& prefix, const std::string& ext) {
  if (name.size() < prefix.size() + 1 + 19 + ext.size()) return false;
  if (name.compare(0, prefix.size(), prefix) != 0 || name[prefix.size()] != '-') return false;
  if (name.compare(name.size() - ext.size(), ext.size(), ext) != 0) return false;
  const std::string stamp = name.substr(prefix.size() + 1, 19);
  static const char pattern[] = "dddd-dd-dd_dd-dd-dd";
  for (size_t i = 0; i < 19; i++) {
    const bool digit = stamp[i] >= '0' && stamp[i] <= '9';
    if (pattern[i] == 'd' ? !digit : stamp[i] != pattern[i]) return false;
  }
  const std::string rest = name.substr(prefix.size() + 20, name.size() - prefix.size() - 20 - ext.size());
  if (rest.empty()) return true;
  return rest.size() >= 2 && rest.size() <= 10 && rest[0] == '-' &&
         rest.find_first_not_of("0123456789", 1) == std::string::npos;
}

}  // namespace

std::string isoLocalTime(double seconds) {
  int ms = 0;
  const std::tm tm = localTm(seconds, &ms);
  char date[32];
  std::strftime(date, sizeof date, "%Y-%m-%dT%H:%M:%S", &tm);
  const long off = tm.tm_gmtoff / 60;
  char out[64];
  std::snprintf(out, sizeof out, "%s.%03d%c%02ld:%02ld", date, ms, off < 0 ? '-' : '+', std::labs(off) / 60,
                std::labs(off) % 60);
  return out;
}

std::string logFileName(const std::string& prefix, double seconds, LogFormat format) {
  const std::tm tm = localTm(seconds);
  char stamp[32];
  std::strftime(stamp, sizeof stamp, "%Y-%m-%d_%H-%M-%S", &tm);
  return prefix + "-" + stamp + extension(format);
}

std::vector<std::string> logFiles(const std::string& directory, const std::string& prefix, LogFormat format) {
  std::vector<std::string> out;
  std::error_code ec;
  for (fs::directory_iterator it(directory, ec), end; !ec && it != end; it.increment(ec)) {
    const std::string name = it->path().filename().string();
    if (it->is_regular_file(ec) && isLogName(name, prefix, extension(format))) out.push_back(it->path().string());
  }
  // The stamp sorts in time order; then "", "-2", "-3"... "-10".
  const size_t stampEnd = prefix.size() + 20;
  const auto key = [&](const std::string& p) {
    const std::string stem = fs::path(p).stem().string();
    const std::string n = stem.size() > stampEnd ? stem.substr(stampEnd + 1) : std::string();
    return std::make_pair(stem.substr(0, stampEnd), n.empty() ? 1L : std::stol(n));
  };
  std::sort(out.begin(), out.end(), [&](const std::string& a, const std::string& b) { return key(a) < key(b); });
  return out;
}

SensorLog::SensorLog(LogOptions options, std::vector<LogColumn> columns)
    : options_(std::move(options)), columns_(std::move(columns)) {}

SensorLog::~SensorLog() { close(); }

bool SensorLog::start(double time, const std::string& note) {
  close();
  error_.clear();
  samples_ = 0;
  files_ = 0;
  return open(time, "start", note);
}

bool SensorLog::open(double time, const char* event, const std::string& text) {
  std::error_code ec;
  fs::create_directories(options_.directory, ec);
  if (!fs::is_directory(options_.directory, ec)) {
    error_ = "cannot create the folder " + options_.directory;
    return false;
  }
  const std::string name = logFileName(options_.prefix, time, options_.format);
  fs::path p = fs::path(options_.directory) / name;
  for (int n = 2; fs::exists(p, ec); n++) {
    p = fs::path(options_.directory) /
        (fs::path(name).stem().string() + "-" + std::to_string(n) + extension(options_.format));
  }
  file_ = std::fopen(p.c_str(), "wx");
  if (!file_) {
    error_ = "cannot create " + p.string();
    return false;
  }
  path_ = p.string();
  bytes_ = 0;
  day_ = localDay(time);
  files_++;
  if (options_.format == LogFormat::Csv && !write(headerLine())) return false;
  if (!this->event(time, event, text)) return false;
  prune();
  return true;
}

std::string SensorLog::headerLine() const {
  std::string line = "time,event";
  for (const auto& c : columns_) line += "," + csvField(c.header);
  return line + "\n";
}

bool SensorLog::write(const std::string& line) {
  if (!file_) return false;
  if (std::fwrite(line.data(), 1, line.size(), file_) != line.size() || std::fflush(file_) != 0) {
    error_ = "cannot write to " + path_;
    std::fclose(file_);
    file_ = nullptr;
    return false;
  }
  bytes_ += line.size();
  return true;
}

bool SensorLog::event(double time, const char* name, const std::string& text) {
  std::string line;
  if (options_.format == LogFormat::Csv) {
    std::string what = name;
    if (!text.empty()) what += ": " + text;
    line = csvField(isoLocalTime(time)) + "," + csvField(what) + std::string(columns_.size(), ',') + "\n";
  } else {
    line = "{\"time\":" + jsonString(isoLocalTime(time)) + ",\"event\":" + jsonString(name);
    if (!text.empty()) line += ",\"text\":" + jsonString(text);
    if (std::string(name) == "start" || std::string(name) == "continued") {
      line += ",\"columns\":[";
      for (size_t i = 0; i < columns_.size(); i++) {
        const auto& c = columns_[i];
        if (i) line += ',';
        line +=
            "{\"id\":" + jsonString(c.id) + ",\"name\":" + jsonString(c.name) + ",\"unit\":" + jsonString(c.unit) + "}";
      }
      line += ']';
    }
    line += "}\n";
  }
  return write(line);
}

bool SensorLog::sample(double time, const std::vector<double>& values) {
  if (!file_) return false;
  if ((options_.maxBytes > 0 && bytes_ >= options_.maxBytes) || (options_.daily && localDay(time) != day_)) {
    close();
    if (!open(time, "continued", {})) return false;
  }
  std::string line;
  const bool csv = options_.format == LogFormat::Csv;
  line = csv ? csvField(isoLocalTime(time)) + "," : "{\"time\":" + jsonString(isoLocalTime(time)) + ",\"values\":{";
  for (size_t i = 0; i < columns_.size(); i++) {
    const auto& c = columns_[i];
    const double v = i < values.size() ? values[i] : std::nan("");
    const std::string text = std::isfinite(v) ? number(v * c.scale + c.offset, c.decimals) : std::string();
    if (csv) {
      line += "," + text;
    } else {
      if (i) line += ',';
      line += jsonString(c.id) + ":" + (text.empty() ? "null" : text);
    }
  }
  line += csv ? "\n" : "}}\n";
  if (!write(line)) return false;
  samples_++;
  return true;
}

bool SensorLog::marker(double time, const std::string& text) { return file_ && event(time, "marker", text); }

void SensorLog::stop(double time) {
  if (!file_) return;
  event(time, "end", {});
  close();
}

void SensorLog::close() {
  if (file_) std::fclose(file_);
  file_ = nullptr;
}

void SensorLog::prune() {
  if (options_.keepFiles <= 0) return;
  auto files = logFiles(options_.directory, options_.prefix, options_.format);
  files.erase(std::remove(files.begin(), files.end(), path_), files.end());
  // The current file counts towards the limit.
  const size_t keep = static_cast<size_t>(options_.keepFiles) - 1;
  if (files.size() <= keep) return;
  std::error_code ec;
  for (size_t i = 0; i < files.size() - keep; i++) fs::remove(files[i], ec);
}

}  // namespace lhw
