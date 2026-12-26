#pragma once

// One copy of lhwmon per user: the first to start holds a lock and listens
// on a local socket next to it; a later one finds the lock taken, passes
// its request (show the window, which page, the desktop's activation
// token) to the first over the socket and quits. The lock is flock(), so
// the kernel lets it go when the holder exits or crashes: nothing stale is
// left to clean up, and it works across Flatpak sandboxes, whose process
// ids are their own.

#include <optional>
#include <string>

namespace lhw {

// What a later copy asks of the running one.
struct InstanceRequest {
  std::string page;             // a page id, or empty for the current one
  std::string activationToken;  // XDG_ACTIVATION_TOKEN of the later copy
};

// One "key=value" line per field; newlines in values are dropped.
std::string encodeInstanceRequest(const InstanceRequest& request);
InstanceRequest decodeInstanceRequest(const std::string& text);

class SingleInstance {
 public:
  enum class Role { First, Other, Unavailable };

  // `dir` must exist and be the user's own (the runtime directory);
  // `name` is the base of the lock and socket file names.
  SingleInstance(std::string dir, std::string name);
  ~SingleInstance();
  SingleInstance(const SingleInstance&) = delete;
  SingleInstance& operator=(const SingleInstance&) = delete;

  // Takes the lock and listens (First), or finds another copy holding it
  // (Other). Unavailable when the lock file cannot be opened: then this
  // copy just runs.
  Role start();
  // Other: passes `message` to the running copy, waiting up to
  // `timeoutMs` for it to listen (it may be starting up as well) and then to
  // read it. False when it did not: it is still busy starting, or frozen.
  bool send(const std::string& message, int timeoutMs) const;
  // First: the listening socket (non-blocking), to watch for connections.
  int listenFd() const { return listenFd_; }
  // First: accepts one pending connection from this user and reads its
  // message; nullopt if there is none or it is not the same user.
  std::optional<std::string> receive() const;
  // Stops listening and lets the lock go (also done by the destructor), so
  // a copy started from here can be the first.
  void release();

  const std::string& socketPath() const { return socketPath_; }

 private:
  std::string lockPath_, socketPath_;
  int lockFd_ = -1, listenFd_ = -1;
};

}  // namespace lhw
