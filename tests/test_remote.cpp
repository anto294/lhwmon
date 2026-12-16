#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <sys/resource.h>
#include <sys/socket.h>
#include <unistd.h>

#include <chrono>
#include <cmath>
#include <ctime>
#include <string>
#include <thread>
#include <vector>

#include "Remote.h"
#include "TestSupport.h"

using namespace lhw;

namespace {

// Sends `raw` to 127.0.0.1:port and returns everything the server answers.
std::string exchange(uint16_t port, const std::string& raw, bool shutdownWrite = true) {
  const int fd = ::socket(AF_INET, SOCK_STREAM | SOCK_CLOEXEC, 0);
  if (fd < 0) return "socket failed";
  sockaddr_in a{};
  a.sin_family = AF_INET;
  a.sin_port = htons(port);
  a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  if (::connect(fd, reinterpret_cast<sockaddr*>(&a), sizeof a) != 0) {
    ::close(fd);
    return "connect failed";
  }
  size_t sent = 0;
  while (sent < raw.size()) {
    const ssize_t n = ::send(fd, raw.data() + sent, raw.size() - sent, MSG_NOSIGNAL);
    if (n <= 0) break;
    sent += static_cast<size_t>(n);
  }
  if (shutdownWrite) ::shutdown(fd, SHUT_WR);
  timeval tv{5, 0};
  ::setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv);
  std::string out;
  char buf[4096];
  for (;;) {
    const ssize_t n = ::recv(fd, buf, sizeof buf, 0);
    if (n <= 0) break;
    out.append(buf, static_cast<size_t>(n));
  }
  ::close(fd);
  return out;
}

const std::string kToken = "0123456789abcdef0123456789abcdef";

}  // namespace

TEST(remote_parse_request) {
  HttpRequest r;
  CHECK(parseHttpRequest("GET /metrics HTTP/1.1\r\nHost: x\r\n", r) == HttpParse::Incomplete);
  CHECK(parseHttpRequest("GET /metrics?a=1 HTTP/1.1\r\nHost: x\r\nAuthorization:  Bearer abc \r\n\r\n", r) ==
        HttpParse::Complete);
  CHECK_EQ(r.method, std::string("GET"));
  CHECK_EQ(r.path, std::string("/metrics"));
  CHECK_EQ(r.query, std::string("a=1"));
  CHECK_EQ(r.header("authorization"), std::string("Bearer abc"));
  CHECK_EQ(r.header("host"), std::string("x"));
  // Bare line feeds too.
  CHECK(parseHttpRequest("HEAD / HTTP/1.0\nX-A: 1\nx-a: 2\n\n", r) == HttpParse::Complete);
  CHECK_EQ(r.header("x-a"), std::string("1, 2"));
  CHECK(parseHttpRequest("GET metrics HTTP/1.1\r\n\r\n", r) == HttpParse::Bad);
  CHECK(parseHttpRequest("GET / HTTP/2\r\n\r\n", r) == HttpParse::Bad);
  CHECK(parseHttpRequest("GET  / HTTP/1.1\r\n\r\n", r) == HttpParse::Bad);
  CHECK(parseHttpRequest("GET / HTTP/1.1\r\nNoColon\r\n\r\n", r) == HttpParse::Bad);
  CHECK(parseHttpRequest("GET / HTTP/1.1\r\nBad Name: 1\r\n\r\n", r) == HttpParse::Bad);
  CHECK(parseHttpRequest(std::string(100, 'a'), r, 64) == HttpParse::TooLarge);
}

TEST(remote_response) {
  HttpResponse r{401, "text/plain", "no\n", {{"WWW-Authenticate", "Basic realm=\"lhwmon\""}}};
  const std::string s = serializeHttpResponse(r, false);
  CHECK(s.rfind("HTTP/1.1 401 Unauthorized\r\n", 0) == 0);
  CHECK(s.find("Content-Length: 3\r\n") != std::string::npos);
  CHECK(s.find("WWW-Authenticate: Basic realm=\"lhwmon\"\r\n") != std::string::npos);
  CHECK(s.size() >= 3 && s.compare(s.size() - 7, 7, "\r\n\r\nno\n") == 0);
  const std::string h = serializeHttpResponse(r, true);
  CHECK(h.find("Content-Length: 3\r\n") != std::string::npos);
  CHECK(h.compare(h.size() - 4, 4, "\r\n\r\n") == 0);
}

TEST(remote_tokens) {
  const std::string a = generateToken(), b = generateToken();
  CHECK_EQ(a.size(), size_t(64));
  CHECK(a != b);
  CHECK(validToken(a));
  CHECK(!validToken("short"));
  CHECK(!validToken("has a space in the middle of it"));
  CHECK(!validToken(std::string(300, 'x')));
  CHECK(constantTimeEquals("abc", "abc"));
  CHECK(!constantTimeEquals("abc", "abd"));
  CHECK(!constantTimeEquals("abc", "abcd"));
  CHECK(!constantTimeEquals("", "a"));

  CHECK_EQ(base64Encode("user:pass"), std::string("dXNlcjpwYXNz"));
  CHECK_EQ(base64Encode("a"), std::string("YQ=="));
  CHECK_EQ(base64Encode("ab"), std::string("YWI="));
  CHECK_EQ(base64Decode("dXNlcjpwYXNz"), std::string("user:pass"));
  CHECK_EQ(base64Decode("YQ=="), std::string("a"));
  CHECK_EQ(base64Decode("YWI="), std::string("ab"));
  CHECK_EQ(base64Decode("YQ="), std::string());
  CHECK_EQ(base64Decode("Y=Q="), std::string());
  CHECK_EQ(base64Decode("YQ!="), std::string());

  HttpRequest r;
  CHECK(!requestAuthorized(r, kToken));
  r.headers["authorization"] = "Bearer " + kToken;
  CHECK(requestAuthorized(r, kToken));
  r.headers["authorization"] = "bearer " + kToken;
  CHECK(requestAuthorized(r, kToken));
  r.headers["authorization"] = "Bearer " + kToken + "x";
  CHECK(!requestAuthorized(r, kToken));
  r.headers["authorization"] = "Basic " + base64Encode("anyone:" + kToken);
  CHECK(requestAuthorized(r, kToken));
  r.headers["authorization"] = "Basic " + base64Encode(":" + kToken);
  CHECK(requestAuthorized(r, kToken));
  r.headers["authorization"] = "Basic " + base64Encode("anyone:wrong");
  CHECK(!requestAuthorized(r, kToken));
  r.headers["authorization"] = "Basic " + base64Encode(kToken);
  CHECK(!requestAuthorized(r, kToken));
  // No token configured: nothing gets in.
  r.headers["authorization"] = "Bearer ";
  CHECK(!requestAuthorized(r, ""));
}

TEST(remote_listen_address) {
  ListenAddress a;
  CHECK(parseListenAddress("9100", a));
  CHECK_EQ(a.host, std::string());
  CHECK_EQ(int(a.port), 9100);
  CHECK(parseListenAddress("127.0.0.1:8080", a));
  CHECK_EQ(a.host, std::string("127.0.0.1"));
  CHECK_EQ(int(a.port), 8080);
  CHECK(parseListenAddress("[::1]:9100", a));
  CHECK_EQ(a.host, std::string("::1"));
  CHECK(parseListenAddress("myhost.lan:1", a));
  CHECK(!parseListenAddress("", a));
  CHECK(!parseListenAddress("0", a));
  CHECK(!parseListenAddress("65536", a));
  CHECK(!parseListenAddress("::1:9100", a));
  CHECK(!parseListenAddress("[::1]9100", a));
  CHECK(!parseListenAddress(":9100", a));
  CHECK(!parseListenAddress("host:abc", a));
  CHECK(!parseListenAddress("ho st:80", a));
}

TEST(remote_prometheus) {
  CHECK_EQ(sanitizeMetricName("lhwmon_a.b-c"), std::string("lhwmon_a_b_c"));
  CHECK_EQ(sanitizeMetricName("1x"), std::string("_1x"));
  CHECK_EQ(escapeLabelValue("a\"b\\c\nd"), std::string("a\\\"b\\\\c\\nd"));
  CHECK_EQ(escapeLabelValue("/mnt/\xe9t\xc3\xa9"), std::string("/mnt/\xef\xbf\xbdt\xc3\xa9"));
  CHECK_EQ(formatMetricValue(1024), std::string("1024"));
  CHECK_EQ(formatMetricValue(0.1), std::string("0.1"));
  CHECK_EQ(formatMetricValue(1e21), std::string("1e+21"));
  CHECK_EQ(formatMetricValue(INFINITY), std::string("+Inf"));
  CHECK_EQ(jsonNumber(NAN), std::string("null"));

  MetricSet m;
  m.add("lhwmon_temp_celsius", "Temperature.", 45.5, {{"chip", "k10temp"}, {"sensor", "Tctl \"die\""}});
  m.add("lhwmon_temp_celsius", "Temperature.", NAN, {{"chip", "x"}});
  m.add("lhwmon_empty", "Only NaN.", NAN);
  m.add("lhwmon_rx_bytes_total", "Received.", 12345, {{"interface", "eth0"}}, "counter");
  const std::string text = renderPrometheus(m.families());
  CHECK_EQ(text, std::string("# HELP lhwmon_temp_celsius Temperature.\n"
                             "# TYPE lhwmon_temp_celsius gauge\n"
                             "lhwmon_temp_celsius{chip=\"k10temp\",sensor=\"Tctl \\\"die\\\"\"} 45.5\n"
                             "# HELP lhwmon_rx_bytes_total Received.\n"
                             "# TYPE lhwmon_rx_bytes_total counter\n"
                             "lhwmon_rx_bytes_total{interface=\"eth0\"} 12345\n"));
  const std::string json = renderMetricsJson(m.families(), 1700000000000);
  CHECK_EQ(json, std::string("{\"time\":1700000000000,\"metrics\":["
                             "{\"name\":\"lhwmon_temp_celsius\",\"help\":\"Temperature.\",\"type\":\"gauge\","
                             "\"samples\":[{\"labels\":{\"chip\":\"k10temp\",\"sensor\":\"Tctl \\\"die\\\"\"},"
                             "\"value\":45.5}]},"
                             "{\"name\":\"lhwmon_rx_bytes_total\",\"help\":\"Received.\",\"type\":\"counter\","
                             "\"samples\":[{\"labels\":{\"interface\":\"eth0\"},\"value\":12345}]}]}\n"));
}

TEST(remote_server) {
  HttpServer server;
  std::string error;
  CHECK(server.start(
      {"127.0.0.1", 0},
      [](const HttpRequest& r) {
        if (!requestAuthorized(r, kToken)) return HttpResponse{401, "text/plain", "no\n", {}};
        return HttpResponse{200, "text/plain", "path=" + r.path + "\n", {}};
      },
      &error));
  CHECK(error.empty());
  CHECK(server.port() != 0);
  CHECK_EQ(server.boundHost(), std::string("127.0.0.1"));

  std::string out = exchange(server.port(), "GET /metrics HTTP/1.1\r\nHost: t\r\n\r\n");
  CHECK(out.rfind("HTTP/1.1 401 ", 0) == 0);
  out = exchange(server.port(), "GET /metrics HTTP/1.1\r\nAuthorization: Bearer " + kToken + "\r\n\r\n");
  CHECK(out.rfind("HTTP/1.1 200 OK\r\n", 0) == 0);
  CHECK(out.find("\r\n\r\npath=/metrics\n") != std::string::npos);
  out = exchange(server.port(), "HEAD /x HTTP/1.1\r\nAuthorization: Bearer " + kToken + "\r\n\r\n");
  CHECK(out.find("Content-Length: 8\r\n") != std::string::npos);
  CHECK(out.find("path=") == std::string::npos);
  out = exchange(server.port(), "garbage\r\n\r\n");
  CHECK(out.rfind("HTTP/1.1 400 ", 0) == 0);
  out = exchange(server.port(), "GET / HTTP/1.1\r\nX: " + std::string(20000, 'a'));
  CHECK(out.rfind("HTTP/1.1 431 ", 0) == 0);
  // The request split over several packets, the connection left open.
  out = exchange(server.port(), "GET /slow HTTP/1.1\r\nAuthorization: Bearer " + kToken + "\r\n\r\n", false);
  CHECK(out.find("path=/slow") != std::string::npos);

  // A client that says nothing is dropped after the idle timeout.
  server.stop();
  CHECK(!server.running());
  server.idleTimeoutMs = 200;
  CHECK(server.start({"127.0.0.1", 0}, [](const HttpRequest&) { return HttpResponse{}; }, &error));
  out = exchange(server.port(), "", false);
  CHECK(out.empty());
  server.stop();

  // A port in use.
  HttpServer a, b;
  CHECK(a.start({"127.0.0.1", 0}, {}, &error));
  CHECK(!b.start({"127.0.0.1", a.port()}, {}, &error));
  CHECK(!error.empty());
  CHECK(!b.start({"no-such-host.invalid", 9}, {}, &error));
}

// No file left for a new connection: the server must wait for one, not ask
// for it again without a pause.
TEST(remote_server_out_of_files) {
  HttpServer server;
  std::string error;
  CHECK(server.start({"127.0.0.1", 0}, [](const HttpRequest&) { return HttpResponse{}; }, &error));
  rlimit before{};
  CHECK(::getrlimit(RLIMIT_NOFILE, &before) == 0);
  rlimit low = before;
  low.rlim_cur = 128;
  CHECK(::setrlimit(RLIMIT_NOFILE, &low) == 0);
  std::vector<int> taken;
  const int client = ::socket(AF_INET, SOCK_STREAM | SOCK_CLOEXEC, 0);
  for (int fd = 0; (fd = ::open("/dev/null", O_RDONLY | O_CLOEXEC)) >= 0;) taken.push_back(fd);
  sockaddr_in a{};
  a.sin_family = AF_INET;
  a.sin_port = htons(server.port());
  a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  const bool connected = ::connect(client, reinterpret_cast<sockaddr*>(&a), sizeof a) == 0;
  const std::string request = "GET / HTTP/1.1\r\n\r\n";
  const bool sent = ::send(client, request.data(), request.size(), MSG_NOSIGNAL) > 0;
  const std::clock_t cpu = std::clock();
  std::this_thread::sleep_for(std::chrono::milliseconds(1000));
  const double busy = static_cast<double>(std::clock() - cpu) / CLOCKS_PER_SEC;
  for (const int fd : taken) ::close(fd);
  ::setrlimit(RLIMIT_NOFILE, &before);
  // Served as soon as there is room again.
  timeval tv{5, 0};
  ::setsockopt(client, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv);
  char buf[16] = {};
  const ssize_t n = ::recv(client, buf, sizeof buf - 1, 0);
  ::close(client);
  CHECK(!taken.empty());
  CHECK(connected && sent);
  CHECK(busy < 0.5);
  CHECK(n > 0);
  CHECK_EQ(std::string(buf).substr(0, 8), std::string("HTTP/1.1"));
}
