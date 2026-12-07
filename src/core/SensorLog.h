#pragma once

#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

namespace lhw {

// Readings written to files while the app runs: one row (CSV) or one JSON
// object per line (JSON Lines) per sample, with session start, end and
// marker events in between. Files rotate by size and at midnight; the
// oldest are deleted past a limit.
enum class LogFormat { Csv, JsonLines };

struct LogColumn {
  std::string id;      // stable channel id: the key in JSON Lines
  std::string header;  // "AMD CPU · Tctl [°C]": the CSV header
  std::string name;    // "AMD CPU · Tctl"
  std::string unit;    // "°C"
  // The value written is value * scale + offset (°C to °F and the like).
  double scale = 1.0, offset = 0.0;
  int decimals = 2;
};

struct LogOptions {
  std::string directory;
  std::string prefix = "lhwmon";
  LogFormat format = LogFormat::Csv;
  uint64_t maxBytes = 0;  // a new file once the current one passes this (0: no limit)
  bool daily = false;     // a new file when the local date changes
  int keepFiles = 0;      // delete the oldest log files beyond this many (0: keep all)
};

// Local time with milliseconds and the UTC offset:
// "2026-12-08T14:03:05.250+01:00". `seconds` since the Unix epoch.
std::string isoLocalTime(double seconds);
// "lhwmon-2026-12-08_14-03-05.csv": sorts in time order.
std::string logFileName(const std::string& prefix, double seconds, LogFormat format);
// The log files of `prefix` and `format` in `directory`, oldest first. Only
// names logFileName() makes (optionally with "-2", "-3"... before the
// extension) count, so other files are never touched.
std::vector<std::string> logFiles(const std::string& directory, const std::string& prefix, LogFormat format);

class SensorLog {
 public:
  SensorLog(LogOptions options, std::vector<LogColumn> columns);
  ~SensorLog();
  SensorLog(const SensorLog&) = delete;
  SensorLog& operator=(const SensorLog&) = delete;

  // Opens a new file and writes the session start (with `note`, if any).
  // False (and error()) when the folder or the file cannot be created.
  bool start(double time, const std::string& note = {});
  // One value per column, NaN for none. Rotates first when needed.
  bool sample(double time, const std::vector<double>& values);
  bool marker(double time, const std::string& text);
  // Writes the session end and closes the file.
  void stop(double time);

  bool running() const { return file_ != nullptr; }
  const std::string& error() const { return error_; }
  // The file being written (or the last one).
  const std::string& path() const { return path_; }
  uint64_t fileBytes() const { return bytes_; }
  uint64_t samples() const { return samples_; }  // this session, every file
  int filesOpened() const { return files_; }     // this session
  const std::vector<LogColumn>& columns() const { return columns_; }
  const LogOptions& options() const { return options_; }

 private:
  bool open(double time, const char* event, const std::string& text);
  bool write(const std::string& line);
  bool event(double time, const char* name, const std::string& text);
  void close();
  void prune();
  std::string headerLine() const;

  LogOptions options_;
  std::vector<LogColumn> columns_;
  std::FILE* file_ = nullptr;
  std::string path_, error_;
  uint64_t bytes_ = 0, samples_ = 0;
  int files_ = 0;
  int day_ = -1;  // local date of the file (year * 1000 + day of year)
};

}  // namespace lhw
