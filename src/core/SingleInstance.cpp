#include "SingleInstance.h"

#include <fcntl.h>
#include <poll.h>
#include <sys/file.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <unistd.h>

#include <algorithm>
#include <cerrno>
#include <chrono>
#include <cstring>
#include <sstream>
#include <thread>

namespace lhw {

namespace {

std::string oneLine(std::string value) {
  value.erase(std::remove_if(value.begin(), value.end(), [](char ch) { return ch == '\n' || ch == '\r'; }),
              value.end());
  return value;
}

bool fillAddress(const std::string& path, sockaddr_un& addr) {
  std::memset(&addr, 0, sizeof addr);
  addr.sun_family = AF_UNIX;
  if (path.empty() || path.size() >= sizeof addr.sun_path) return false;
  std::memcpy(addr.sun_path, path.c_str(), path.size() + 1);
  return true;
}

constexpr size_t kMaxMessage = 4096;

}  // namespace

std::string encodeInstanceRequest(const InstanceRequest& request) {
  std::string out = "show\n";
  if (!request.page.empty()) out += "page=" + oneLine(request.page) + "\n";
  if (!request.activationToken.empty()) out += "token=" + oneLine(request.activationToken) + "\n";
  return out;
}

InstanceRequest decodeInstanceRequest(const std::string& text) {
  InstanceRequest r;
  std::istringstream in(text);
  std::string line;
  while (std::getline(in, line)) {
    const auto eq = line.find('=');
    if (eq == std::string::npos) continue;
    const std::string key = line.substr(0, eq), value = line.substr(eq + 1);
    if (key == "page")
      r.page = value;
    else if (key == "token")
      r.activationToken = value;
  }
  return r;
}

SingleInstance::SingleInstance(std::string dir, std::string name)
    : lockPath_(dir + "/" + name + ".lock"), socketPath_(dir + "/" + name + ".socket") {}

SingleInstance::~SingleInstance() { release(); }

SingleInstance::Role SingleInstance::start() {
  sockaddr_un addr;
  if (!fillAddress(socketPath_, addr)) return Role::Unavailable;
  lockFd_ = ::open(lockPath_.c_str(), O_RDWR | O_CREAT | O_CLOEXEC, 0600);
  if (lockFd_ < 0) return Role::Unavailable;
  if (::flock(lockFd_, LOCK_EX | LOCK_NB) != 0) {
    const bool held = errno == EWOULDBLOCK;
    ::close(lockFd_);
    lockFd_ = -1;
    return held ? Role::Other : Role::Unavailable;
  }
  // The lock is ours, so any socket file is left from a copy that is gone.
  ::unlink(socketPath_.c_str());
  listenFd_ = ::socket(AF_UNIX, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0);
  if (listenFd_ >= 0) {
    const mode_t old = ::umask(0077);
    const bool bound = ::bind(listenFd_, reinterpret_cast<sockaddr*>(&addr), sizeof addr) == 0;
    ::umask(old);
    if (!bound || ::listen(listenFd_, 8) != 0) {
      ::close(listenFd_);
      listenFd_ = -1;
    }
  }
  // Without the socket the lock still keeps a second copy out; it just
  // cannot bring this window forward.
  return Role::First;
}

bool SingleInstance::send(const std::string& message, int timeoutMs) const {
  sockaddr_un addr;
  if (!fillAddress(socketPath_, addr)) return false;
  const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeoutMs);
  const auto left = [deadline] {
    const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(deadline - std::chrono::steady_clock::now());
    return static_cast<int>(std::max<int64_t>(0, ms.count()));
  };
  for (;;) {
    const int fd = ::socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
    if (fd < 0) return false;
    if (::connect(fd, reinterpret_cast<sockaddr*>(&addr), sizeof addr) == 0) {
      size_t done = 0;
      while (done < message.size()) {
        const ssize_t n = ::send(fd, message.data() + done, message.size() - done, MSG_NOSIGNAL);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) break;
        done += static_cast<size_t>(n);
      }
      // The other copy closes its end once it has read ours: that tells one
      // that runs from one that is frozen, with the message left in the queue.
      ::shutdown(fd, SHUT_WR);
      pollfd p{fd, POLLIN, 0};
      int ready = -1;
      do {
        ready = ::poll(&p, 1, left());
      } while (ready < 0 && errno == EINTR);
      ::close(fd);
      return done == message.size() && ready > 0;
    }
    const int err = errno;
    ::close(fd);
    // Not listening yet: the other copy may still be starting.
    if ((err != ENOENT && err != ECONNREFUSED) || std::chrono::steady_clock::now() >= deadline) return false;
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
  }
}

std::optional<std::string> SingleInstance::receive() const {
  if (listenFd_ < 0) return std::nullopt;
  const int fd = ::accept4(listenFd_, nullptr, nullptr, SOCK_CLOEXEC);
  if (fd < 0) return std::nullopt;
  ucred cred{};
  socklen_t len = sizeof cred;
  if (::getsockopt(fd, SOL_SOCKET, SO_PEERCRED, &cred, &len) != 0 || cred.uid != ::getuid()) {
    ::close(fd);
    return std::nullopt;
  }
  // The other copy writes a few lines and closes; give it half a second.
  std::string message;
  const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(500);
  char buf[512];
  while (message.size() < kMaxMessage) {
    const auto left =
        std::chrono::duration_cast<std::chrono::milliseconds>(deadline - std::chrono::steady_clock::now()).count();
    if (left <= 0) break;
    pollfd p{fd, POLLIN, 0};
    const int ready = ::poll(&p, 1, static_cast<int>(left));
    if (ready < 0 && errno == EINTR) continue;
    if (ready <= 0) break;
    const ssize_t n = ::read(fd, buf, sizeof buf);
    if (n < 0 && errno == EINTR) continue;
    if (n <= 0) break;
    message.append(buf, static_cast<size_t>(n));
  }
  ::close(fd);
  if (message.size() > kMaxMessage) message.resize(kMaxMessage);
  return message;
}

void SingleInstance::release() {
  if (listenFd_ >= 0) {
    ::close(listenFd_);
    listenFd_ = -1;
    ::unlink(socketPath_.c_str());
  }
  if (lockFd_ >= 0) {
    ::close(lockFd_);
    lockFd_ = -1;
  }
}

}  // namespace lhw
