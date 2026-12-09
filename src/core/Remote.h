#pragma once

// Remote monitoring: a small HTTP/1.1 server, the token every request must
// carry, and the readings as Prometheus text and JSON. No Qt, so the tests
// can run it on the loopback interface.

#include <atomic>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

namespace lhw {

// ---- HTTP ----

struct HttpRequest {
  std::string method;  // "GET"
  std::string target;  // "/metrics?x=1"
  std::string path;    // "/metrics"
  std::string query;   // "x=1"
  std::string version;
  std::map<std::string, std::string> headers;  // names in lower case
  std::string header(const std::string& lowerName) const;
};

enum class HttpParse { Incomplete, Complete, Bad, TooLarge };
// The request head in `data` (no body: only GET and HEAD are served). At
// most `limit` bytes up to the blank line.
HttpParse parseHttpRequest(std::string_view data, HttpRequest& out, size_t limit = 16384);

struct HttpResponse {
  int status = 200;
  std::string contentType = "text/plain; charset=utf-8";
  std::string body;
  std::vector<std::pair<std::string, std::string>> headers;
};
const char* httpReason(int status);
// Status line, headers (with Content-Length and Connection: close) and,
// unless `head`, the body.
std::string serializeHttpResponse(const HttpResponse& response, bool head);

// ---- Access ----

// 32 random bytes from the kernel, as 64 hex digits; "" if none could be read.
std::string generateToken();
// The token is fine to use: 16 to 256 printable characters, no spaces.
bool validToken(const std::string& token);
// Equal strings, in a time that does not depend on where they differ.
bool constantTimeEquals(const std::string& a, const std::string& b);
// "" for malformed input.
std::string base64Decode(std::string_view text);
std::string base64Encode(std::string_view data);
// "Authorization: Bearer <token>", or Basic with any user name and the
// token as password (what browsers ask for).
bool requestAuthorized(const HttpRequest& request, const std::string& token);

// "9100" (every interface), "127.0.0.1:9100", "[::1]:9100", "host:9100".
struct ListenAddress {
  std::string host;  // "" = every interface
  uint16_t port = 0;
};
bool parseListenAddress(const std::string& text, ListenAddress& out);

// ---- Metrics ----

struct MetricSample {
  std::vector<std::pair<std::string, std::string>> labels;
  double value = 0;
};
struct MetricFamily {
  std::string name;  // "lhwmon_cpu_usage_percent"
  std::string help;
  std::string type = "gauge";  // or "counter"
  std::vector<MetricSample> samples;
};

// Builds families in order; samples with NaN values are left out, and
// families that end up empty are not written.
class MetricSet {
 public:
  MetricFamily& family(const std::string& name, const std::string& help, const std::string& type = "gauge");
  void add(const std::string& name, const std::string& help, double value,
           std::vector<std::pair<std::string, std::string>> labels = {}, const std::string& type = "gauge");
  const std::vector<MetricFamily>& families() const { return families_; }

 private:
  std::vector<MetricFamily> families_;
};

// Letters, digits and '_' only, not starting with a digit.
std::string sanitizeMetricName(const std::string& name);
std::string escapeLabelValue(const std::string& value);
// Shortest text that reads back as the same double; "+Inf", "-Inf".
std::string formatMetricValue(double value);
// The Prometheus text exposition format (version 0.0.4).
std::string renderPrometheus(const std::vector<MetricFamily>& families);
// {"time": ms, "metrics": [{"name", "help", "type", "samples": [{"labels": {...}, "value"}]}]}
std::string renderMetricsJson(const std::vector<MetricFamily>& families, int64_t msecsSinceEpoch);
// A JSON number, "null" for NaN or infinity.
std::string jsonNumber(double value);

// ---- Server ----

// Accepts connections on its own thread and answers one request on each,
// closing the connection after it. The handler runs on that thread.
class HttpServer {
 public:
  using Handler = std::function<HttpResponse(const HttpRequest&)>;
  HttpServer() = default;
  ~HttpServer();
  HttpServer(const HttpServer&) = delete;
  HttpServer& operator=(const HttpServer&) = delete;

  // Port 0 picks a free one (see port()). False with `error` set when the
  // address cannot be used.
  bool start(const ListenAddress& address, Handler handler, std::string* error);
  void stop();
  bool running() const { return thread_.joinable(); }
  uint16_t port() const { return port_; }
  // "0.0.0.0", "::", "127.0.0.1": what the socket is bound to.
  const std::string& boundHost() const { return boundHost_; }

  // Limits, for the tests.
  size_t maxConnections = 64;
  int idleTimeoutMs = 10000;

 private:
  void run();

  int listenFd_ = -1;
  int wakeFds_[2] = {-1, -1};
  uint16_t port_ = 0;
  std::string boundHost_;
  Handler handler_;
  std::thread thread_;
  std::atomic<bool> stopping_{false};
};

}  // namespace lhw
