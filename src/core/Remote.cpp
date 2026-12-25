#include "Remote.h"

#include <arpa/inet.h>
#include <fcntl.h>
#include <netdb.h>
#include <netinet/in.h>
#include <poll.h>
#include <sys/random.h>
#include <sys/socket.h>
#include <unistd.h>

#include <algorithm>
#include <cctype>
#include <cerrno>
#include <charconv>
#include <chrono>
#include <cmath>
#include <cstring>

#include "Format.h"
#include "Report.h"
#include "SysFs.h"

namespace lhw {

namespace {

std::string lower(std::string s) {
  for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  return s;
}

std::string trim(std::string_view s) {
  size_t a = 0, b = s.size();
  while (a < b && (s[a] == ' ' || s[a] == '\t')) a++;
  while (b > a && (s[b - 1] == ' ' || s[b - 1] == '\t')) b--;
  return std::string(s.substr(a, b - a));
}

bool tokenChar(char c) {
  // RFC 9110 tchar. strchr() finds the end of the list too: not a NUL.
  return std::isalnum(static_cast<unsigned char>(c)) != 0 ||
         (c != '\0' && std::strchr("!#$%&'*+-.^_`|~", c) != nullptr);
}

}  // namespace

// ---- HTTP ----

std::string HttpRequest::header(const std::string& lowerName) const {
  const auto it = headers.find(lowerName);
  return it == headers.end() ? std::string() : it->second;
}

HttpParse parseHttpRequest(std::string_view data, HttpRequest& out, size_t limit) {
  size_t end = data.find("\r\n\r\n");
  // Bare LF line ends, as some hand-typed clients send.
  if (end == std::string_view::npos) end = data.find("\n\n");
  if (end == std::string_view::npos) return data.size() > limit ? HttpParse::TooLarge : HttpParse::Incomplete;
  if (end > limit) return HttpParse::TooLarge;

  HttpRequest r;
  std::vector<std::string_view> lines;
  std::string_view head = data.substr(0, end);
  while (!head.empty()) {
    const size_t nl = head.find('\n');
    std::string_view line = head.substr(0, nl);
    if (!line.empty() && line.back() == '\r') line.remove_suffix(1);
    lines.push_back(line);
    if (nl == std::string_view::npos) break;
    head.remove_prefix(nl + 1);
  }
  if (lines.empty()) return HttpParse::Bad;

  // Request line: METHOD SP target SP HTTP/x.y
  const std::string_view rl = lines[0];
  const size_t s1 = rl.find(' ');
  const size_t s2 = s1 == std::string_view::npos ? s1 : rl.find(' ', s1 + 1);
  if (s1 == std::string_view::npos || s2 == std::string_view::npos || rl.find(' ', s2 + 1) != std::string_view::npos)
    return HttpParse::Bad;
  r.method = std::string(rl.substr(0, s1));
  r.target = std::string(rl.substr(s1 + 1, s2 - s1 - 1));
  r.version = std::string(rl.substr(s2 + 1));
  if (r.method.empty() || !std::all_of(r.method.begin(), r.method.end(), tokenChar)) return HttpParse::Bad;
  if (r.target.empty() || r.target[0] != '/') return HttpParse::Bad;
  for (const char c : r.target)
    if (static_cast<unsigned char>(c) <= 0x20U || c == 0x7f) return HttpParse::Bad;
  if (r.version != "HTTP/1.1" && r.version != "HTTP/1.0") return HttpParse::Bad;
  const size_t q = r.target.find('?');
  r.path = r.target.substr(0, q);
  if (q != std::string::npos) r.query = r.target.substr(q + 1);

  for (size_t i = 1; i < lines.size(); i++) {
    const std::string_view l = lines[i];
    const size_t colon = l.find(':');
    if (colon == 0 || colon == std::string_view::npos) return HttpParse::Bad;
    const std::string_view name = l.substr(0, colon);
    if (!std::all_of(name.begin(), name.end(), tokenChar)) return HttpParse::Bad;
    std::string key = lower(std::string(name));
    std::string value = trim(l.substr(colon + 1));
    auto it = r.headers.find(key);
    if (it == r.headers.end())
      r.headers.emplace(std::move(key), std::move(value));
    else
      it->second += ", " + value;
  }
  out = std::move(r);
  return HttpParse::Complete;
}

const char* httpReason(int status) {
  switch (status) {
    case 200:
      return "OK";
    case 204:
      return "No Content";
    case 400:
      return "Bad Request";
    case 401:
      return "Unauthorized";
    case 404:
      return "Not Found";
    case 405:
      return "Method Not Allowed";
    case 408:
      return "Request Timeout";
    case 413:
      return "Content Too Large";
    case 431:
      return "Request Header Fields Too Large";
    case 429:
      return "Too Many Requests";
    case 500:
      return "Internal Server Error";
    case 503:
      return "Service Unavailable";
    default:
      return "Unknown";
  }
}

std::string serializeHttpResponse(const HttpResponse& response, bool head) {
  std::string out = "HTTP/1.1 " + std::to_string(response.status) + " " + httpReason(response.status) + "\r\n";
  out += "Content-Type: " + response.contentType + "\r\n";
  out += "Content-Length: " + std::to_string(response.body.size()) + "\r\n";
  out += "Cache-Control: no-store\r\n";
  out += "X-Content-Type-Options: nosniff\r\n";
  for (const auto& [k, v] : response.headers) {
    out += k;
    out += ": ";
    out += v;
    out += "\r\n";
  }
  out += "Connection: close\r\n\r\n";
  if (!head) out += response.body;
  return out;
}

// ---- Access ----

std::string generateToken() {
  unsigned char bytes[32];
  size_t got = 0;
  while (got < sizeof bytes) {
    const ssize_t n = ::getrandom(bytes + got, sizeof bytes - got, 0);
    if (n < 0) {
      if (errno == EINTR) continue;
      return {};
    }
    got += static_cast<size_t>(n);
  }
  static const char* hex = "0123456789abcdef";
  std::string out;
  for (const unsigned char b : bytes) {
    out += hex[b >> 4U];
    out += hex[b & 15U];
  }
  return out;
}

bool validToken(const std::string& token) {
  if (token.size() < 16 || token.size() > 256) return false;
  return std::all_of(token.begin(), token.end(), [](char c) { return c > 0x20 && c < 0x7f; });
}

bool constantTimeEquals(const std::string& a, const std::string& b) {
  // The length is not secret (tokens have a fixed one), the content is.
  unsigned diff = a.size() == b.size() ? 0U : 1U;
  const size_t n = std::max(a.size(), b.size());
  for (size_t i = 0; i < n; i++) {
    const auto x = static_cast<unsigned char>(i < a.size() ? a[i] : 0);
    const auto y = static_cast<unsigned char>(i < b.size() ? b[i] : 0);
    diff |= static_cast<unsigned>(x ^ y);
  }
  return diff == 0;
}

namespace {
const char* kB64 = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
}

std::string base64Encode(std::string_view data) {
  std::string out;
  size_t i = 0;
  for (; i + 2 < data.size(); i += 3) {
    const auto byte = [&data](size_t k) { return static_cast<unsigned>(static_cast<unsigned char>(data[k])); };
    const unsigned v = (byte(i) << 16U) | (byte(i + 1) << 8U) | byte(i + 2);
    out += kB64[(v >> 18U) & 63U];
    out += kB64[(v >> 12U) & 63U];
    out += kB64[(v >> 6U) & 63U];
    out += kB64[v & 63U];
  }
  const size_t rest = data.size() - i;
  if (rest > 0) {
    unsigned v = static_cast<unsigned>(static_cast<unsigned char>(data[i])) << 16U;
    if (rest == 2) v |= static_cast<unsigned>(static_cast<unsigned char>(data[i + 1])) << 8U;
    out += kB64[(v >> 18U) & 63U];
    out += kB64[(v >> 12U) & 63U];
    out += rest == 2 ? kB64[(v >> 6U) & 63U] : '=';
    out += '=';
  }
  return out;
}

std::string base64Decode(std::string_view text) {
  if (text.size() % 4 != 0) return {};
  std::string out;
  for (size_t i = 0; i < text.size(); i += 4) {
    unsigned v = 0;
    int pad = 0;
    for (size_t j = 0; j < 4; j++) {
      const char c = text[i + j];
      v <<= 6U;
      if (c == '=') {
        // Padding only at the very end, in the last two places.
        if (i + 4 != text.size() || j < 2) return {};
        pad++;
        continue;
      }
      if (pad > 0) return {};
      const char* p = std::strchr(kB64, c);
      if (c == '\0' || p == nullptr) return {};
      v |= static_cast<unsigned>(p - kB64);
    }
    out += static_cast<char>((v >> 16U) & 255U);
    if (pad < 2) out += static_cast<char>((v >> 8U) & 255U);
    if (pad < 1) out += static_cast<char>(v & 255U);
  }
  return out;
}

bool requestAuthorized(const HttpRequest& request, const std::string& token) {
  if (!validToken(token)) return false;
  const std::string auth = request.header("authorization");
  const size_t sp = auth.find(' ');
  if (sp == std::string::npos) return false;
  const std::string scheme = lower(auth.substr(0, sp));
  const std::string value = trim(std::string_view(auth).substr(sp + 1));
  if (scheme == "bearer") return constantTimeEquals(value, token);
  if (scheme == "basic") {
    const std::string decoded = base64Decode(value);
    const size_t colon = decoded.find(':');
    if (colon == std::string::npos) return false;
    return constantTimeEquals(decoded.substr(colon + 1), token);
  }
  return false;
}

bool parseListenAddress(const std::string& text, ListenAddress& out) {
  std::string host, port;
  if (!text.empty() && text[0] == '[') {
    const size_t close = text.find(']');
    if (close == std::string::npos || close + 1 >= text.size() || text[close + 1] != ':') return false;
    host = text.substr(1, close - 1);
    port = text.substr(close + 2);
    if (host.empty()) return false;
  } else {
    const size_t colon = text.rfind(':');
    if (colon == std::string::npos) {
      port = text;
    } else {
      host = text.substr(0, colon);
      port = text.substr(colon + 1);
      if (host.empty() || host.find(':') != std::string::npos) return false;  // bare IPv6 needs brackets
    }
  }
  if (port.empty() || port.size() > 5 || !std::all_of(port.begin(), port.end(), ::isdigit)) return false;
  const int p = std::stoi(port);
  if (p < 1 || p > 65535) return false;
  for (const char c : host)
    if (std::isalnum(static_cast<unsigned char>(c)) == 0 && c != '.' && c != '-' && c != ':' && c != '%') return false;
  out.host = host;
  out.port = static_cast<uint16_t>(p);
  return true;
}

// ---- Metrics ----

MetricFamily& MetricSet::family(const std::string& name, const std::string& help, const std::string& type) {
  for (auto& f : families_)
    if (f.name == name) return f;
  families_.push_back({name, help, type, {}});
  return families_.back();
}

void MetricSet::add(const std::string& name, const std::string& help, double value,
                    std::vector<std::pair<std::string, std::string>> labels, const std::string& type) {
  MetricFamily& f = family(name, help, type);
  if (std::isnan(value)) return;
  f.samples.push_back({std::move(labels), value});
}

std::string sanitizeMetricName(const std::string& name) {
  std::string out;
  for (const char c : name) out += std::isalnum(static_cast<unsigned char>(c)) != 0 || c == '_' ? c : '_';
  if (out.empty() || std::isdigit(static_cast<unsigned char>(out[0])) != 0) out.insert(out.begin(), '_');
  return out;
}

std::string escapeLabelValue(const std::string& value) {
  std::string out;
  for (const char c : validUtf8(value)) {
    if (c == '\\')
      out += "\\\\";
    else if (c == '"')
      out += "\\\"";
    else if (c == '\n')
      out += "\\n";
    else
      out += c;
  }
  return out;
}

std::string formatMetricValue(double value) {
  if (std::isnan(value)) return "NaN";
  if (std::isinf(value)) return value > 0 ? "+Inf" : "-Inf";
  char buf[64];
  const auto r = std::to_chars(buf, buf + sizeof buf, value);
  return std::string(buf, r.ptr);
}

namespace {
std::string escapeHelp(const std::string& text) {
  std::string out;
  for (const char c : text) {
    if (c == '\\')
      out += "\\\\";
    else if (c == '\n')
      out += "\\n";
    else
      out += c;
  }
  return out;
}
}  // namespace

std::string renderPrometheus(const std::vector<MetricFamily>& families) {
  std::string out;
  for (const auto& f : families) {
    if (f.samples.empty()) continue;
    const std::string name = sanitizeMetricName(f.name);
    out += "# HELP " + name + " " + escapeHelp(f.help) + "\n";
    out += "# TYPE " + name + " " + f.type + "\n";
    for (const auto& s : f.samples) {
      out += name;
      if (!s.labels.empty()) {
        out += '{';
        bool first = true;
        for (const auto& [k, v] : s.labels) {
          if (!first) out += ',';
          first = false;
          out += sanitizeMetricName(k) + "=\"" + escapeLabelValue(v) + "\"";
        }
        out += '}';
      }
      out += ' ' + formatMetricValue(s.value) + '\n';
    }
  }
  return out;
}

std::string jsonNumber(double value) {
  if (!std::isfinite(value)) return "null";
  return formatMetricValue(value);
}

std::string renderMetricsJson(const std::vector<MetricFamily>& families, int64_t msecsSinceEpoch) {
  std::string out = "{\"time\":" + std::to_string(msecsSinceEpoch) + ",\"metrics\":[";
  bool firstFamily = true;
  for (const auto& f : families) {
    if (f.samples.empty()) continue;
    if (!firstFamily) out += ',';
    firstFamily = false;
    out += "{\"name\":\"" + escapeJson(sanitizeMetricName(f.name)) + "\",\"help\":\"" + escapeJson(f.help) +
           "\",\"type\":\"" + escapeJson(f.type) + "\",\"samples\":[";
    bool first = true;
    for (const auto& s : f.samples) {
      if (!first) out += ',';
      first = false;
      out += "{\"labels\":{";
      bool firstLabel = true;
      for (const auto& [k, v] : s.labels) {
        if (!firstLabel) out += ',';
        firstLabel = false;
        out += "\"" + escapeJson(k) + "\":\"" + escapeJson(v) + "\"";
      }
      out += "},\"value\":" + jsonNumber(s.value) + "}";
    }
    out += "]}";
  }
  out += "]}\n";
  return out;
}

// ---- Server ----

HttpServer::~HttpServer() { stop(); }

namespace {

int bindTo(const sockaddr* addr, socklen_t len, int family, bool dualStack, std::string* error) {
  const int fd = ::socket(family, SOCK_STREAM | SOCK_CLOEXEC | SOCK_NONBLOCK, 0);
  if (fd < 0) {
    if (error) *error = lhw::errnoText(errno);
    return -1;
  }
  const int one = 1;
  ::setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &one, sizeof one);
  if (family == AF_INET6) {
    const int v6only = dualStack ? 0 : 1;
    ::setsockopt(fd, IPPROTO_IPV6, IPV6_V6ONLY, &v6only, sizeof v6only);
  }
  if (::bind(fd, addr, len) != 0 || ::listen(fd, 64) != 0) {
    if (error) *error = lhw::errnoText(errno);
    ::close(fd);
    return -1;
  }
  return fd;
}

std::string hostOf(const sockaddr_storage& ss) {
  char buf[INET6_ADDRSTRLEN] = {};
  if (ss.ss_family == AF_INET)
    ::inet_ntop(AF_INET, &reinterpret_cast<const sockaddr_in*>(&ss)->sin_addr, buf, sizeof buf);
  else if (ss.ss_family == AF_INET6)
    ::inet_ntop(AF_INET6, &reinterpret_cast<const sockaddr_in6*>(&ss)->sin6_addr, buf, sizeof buf);
  return buf;
}

bool has(short events, int flags) { return (static_cast<unsigned>(events) & static_cast<unsigned>(flags)) != 0U; }

int64_t nowMs() {
  return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch())
      .count();
}

}  // namespace

bool HttpServer::start(const ListenAddress& address, Handler handler, std::string* error) {
  stop();
  int fd = -1;
  std::string why;
  if (address.host.empty()) {
    // Every interface: IPv6 with IPv4 mapped in, or IPv4 alone where
    // IPv6 is turned off.
    sockaddr_in6 a6{};
    a6.sin6_family = AF_INET6;
    a6.sin6_addr = in6addr_any;
    a6.sin6_port = htons(address.port);
    fd = bindTo(reinterpret_cast<sockaddr*>(&a6), sizeof a6, AF_INET6, true, &why);
    if (fd < 0) {
      sockaddr_in a4{};
      a4.sin_family = AF_INET;
      a4.sin_addr.s_addr = htonl(INADDR_ANY);
      a4.sin_port = htons(address.port);
      fd = bindTo(reinterpret_cast<sockaddr*>(&a4), sizeof a4, AF_INET, false, &why);
    }
  } else {
    addrinfo hints{};
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_flags = AI_PASSIVE | AI_NUMERICSERV;
    addrinfo* res = nullptr;
    const std::string port = std::to_string(address.port);
    const int rc = ::getaddrinfo(address.host.c_str(), port.c_str(), &hints, &res);
    if (rc != 0) {
      if (error) *error = address.host + ": " + ::gai_strerror(rc);
      return false;
    }
    for (addrinfo* ai = res; ai != nullptr && fd < 0; ai = ai->ai_next)
      fd = bindTo(ai->ai_addr, ai->ai_addrlen, ai->ai_family, false, &why);
    ::freeaddrinfo(res);
  }
  if (fd < 0) {
    if (error) *error = why;
    return false;
  }
  sockaddr_storage ss{};
  socklen_t len = sizeof ss;
  ::getsockname(fd, reinterpret_cast<sockaddr*>(&ss), &len);
  port_ = ntohs(ss.ss_family == AF_INET6 ? reinterpret_cast<sockaddr_in6*>(&ss)->sin6_port
                                         : reinterpret_cast<sockaddr_in*>(&ss)->sin_port);
  boundHost_ = hostOf(ss);
  if (::pipe2(wakeFds_, O_CLOEXEC | O_NONBLOCK) != 0) {
    if (error) *error = lhw::errnoText(errno);
    ::close(fd);
    return false;
  }
  listenFd_ = fd;
  handler_ = std::move(handler);
  stopping_ = false;
  thread_ = std::thread([this] { run(); });
  return true;
}

void HttpServer::stop() {
  if (thread_.joinable()) {
    stopping_ = true;
    const char b = 1;
    (void)!::write(wakeFds_[1], &b, 1);
    thread_.join();
  }
  for (int* fd : {&listenFd_, &wakeFds_[0], &wakeFds_[1]}) {
    if (*fd >= 0) ::close(*fd);
    *fd = -1;
  }
}

void HttpServer::run() {
  struct Conn {
    int fd;
    std::string in, out;
    size_t sent = 0;
    bool responding = false;
    int64_t deadline;
  };
  std::vector<Conn> conns;
  int64_t acceptAfter = 0;
  auto respond = [](Conn& c, const HttpResponse& r, bool head) {
    c.out = serializeHttpResponse(r, head);
    c.sent = 0;
    c.responding = true;
    c.in.clear();
    ::shutdown(c.fd, SHUT_RD);
  };
  while (!stopping_) {
    std::vector<pollfd> fds;
    fds.push_back({wakeFds_[0], POLLIN, 0});
    int64_t now = nowMs();
    const bool accepting = conns.size() < maxConnections && now >= acceptAfter;
    fds.push_back({listenFd_, static_cast<short>(accepting ? POLLIN : 0), 0});
    for (const auto& c : conns) fds.push_back({c.fd, static_cast<short>(c.responding ? POLLOUT : POLLIN), 0});
    int timeout = now < acceptAfter ? static_cast<int>(acceptAfter - now) : 1000;
    for (const auto& c : conns) timeout = static_cast<int>(std::clamp<int64_t>(c.deadline - now, 0, timeout));
    if (::poll(fds.data(), fds.size(), timeout) < 0 && errno != EINTR) break;
    if (stopping_) break;
    now = nowMs();

    for (size_t i = 0; i < conns.size(); i++) {
      Conn& c = conns[i];
      const short ev = fds[i + 2].revents;
      if (c.responding) {
        if (has(ev, POLLOUT | POLLERR | POLLHUP)) {
          const ssize_t n = ::send(c.fd, c.out.data() + c.sent, c.out.size() - c.sent, MSG_NOSIGNAL);
          if (n > 0) c.sent += static_cast<size_t>(n);
          if (n < 0 && errno != EAGAIN && errno != EINTR) c.sent = c.out.size();  // gone: drop it
        }
        continue;
      }
      if (!has(ev, POLLIN | POLLERR | POLLHUP)) continue;
      char buf[4096];
      const ssize_t n = ::recv(c.fd, buf, sizeof buf, 0);
      if (n == 0 || (n < 0 && errno != EAGAIN && errno != EINTR)) {
        c.responding = true;  // the client went away: close it
        c.sent = c.out.size();
        continue;
      }
      if (n < 0) continue;
      c.in.append(buf, static_cast<size_t>(n));
      HttpRequest req;
      switch (parseHttpRequest(c.in, req)) {
        case HttpParse::Incomplete:
          break;
        case HttpParse::TooLarge:
          respond(c, {431, "text/plain; charset=utf-8", "Request too large\n", {}}, false);
          break;
        case HttpParse::Bad:
          respond(c, {400, "text/plain; charset=utf-8", "Bad request\n", {}}, false);
          break;
        case HttpParse::Complete: {
          HttpResponse r;
          try {
            r = handler_ ? handler_(req) : HttpResponse{404, "text/plain; charset=utf-8", "Not found\n", {}};
          } catch (...) {
            r = {500, "text/plain; charset=utf-8", "Internal error\n", {}};
          }
          respond(c, r, req.method == "HEAD");
          break;
        }
      }
    }
    // Finished, failed or too slow: close.
    for (size_t i = conns.size(); i-- > 0;) {
      Conn& c = conns[i];
      const bool done = c.responding && c.sent >= c.out.size();
      if (done || now >= c.deadline) {
        ::close(c.fd);
        conns.erase(conns.begin() + static_cast<std::ptrdiff_t>(i));
      }
    }
    if (has(fds[1].revents, POLLIN)) {
      while (conns.size() < maxConnections) {
        const int cfd = ::accept4(listenFd_, nullptr, nullptr, SOCK_CLOEXEC | SOCK_NONBLOCK);
        if (cfd < 0) {
          // Out of files or memory: the client stays in the queue, and poll()
          // would report it again at once, forever. Try again in a moment.
          if (errno == EMFILE || errno == ENFILE || errno == ENOBUFS || errno == ENOMEM) acceptAfter = now + 500;
          break;
        }
        conns.push_back({cfd, {}, {}, 0, false, now + idleTimeoutMs});
      }
    }
    if (has(fds[0].revents, POLLIN)) {
      char b[16];
      while (::read(wakeFds_[0], b, sizeof b) > 0) {
      }
    }
  }
  for (auto& c : conns) ::close(c.fd);
}

}  // namespace lhw
