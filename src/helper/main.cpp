// lhwmon-helper: the only part of lhwmon that runs as root. Started by the
// app through pkexec (or directly when the app is already root), it serves
// the fixed request set of lhw::priv::Executor on stdin/stdout and puts
// every fan it touched back to its saved state when the app goes away, and
// when it crashes itself.
#include <fcntl.h>
#include <unistd.h>

#include <cerrno>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#include "Privileged.h"

namespace {

volatile std::sig_atomic_t g_stop = 0;

void onSignal(int) { g_stop = 1; }

const lhw::priv::Executor* g_executor = nullptr;

// A bug here must not leave a fan at the speed of that moment, with nobody
// looking at the temperature. Then the signal again, for its default action
// (SA_RESETHAND).
void onCrash(int sig) {
  if (g_executor) g_executor->rescue();
  ::raise(sig);
}

// With the memory full the kernel must look for something else to end:
// this process is tiny, and the fans depend on it. Needs root.
void spareFromOomKiller() {
  const int fd = ::open("/proc/self/oom_score_adj", O_WRONLY | O_CLOEXEC);
  if (fd < 0) return;
  [[maybe_unused]] const ssize_t n = ::write(fd, "-1000", 5);
  ::close(fd);
}

}  // namespace

int main(int argc, char* argv[]) {
  std::string root;
  int watchdogMs = 10000;
  for (int i = 1; i < argc; i++) {
    const std::string a = argv[i];
    if (a == "--root" && i + 1 < argc) {
      // Test trees only: as root this would let the caller redirect writes.
      if (::geteuid() == 0) {
        std::fprintf(stderr, "lhwmon-helper: --root is refused when running as root\n");
        return 2;
      }
      root = argv[++i];
    } else if (a == "--watchdog-ms" && i + 1 < argc) {
      // 1 s to 1 min: fans left as the app set them never longer than that
      // after it stops asking.
      char* end = nullptr;
      errno = 0;
      const long ms = std::strtol(argv[++i], &end, 10);
      if (errno != 0 || end == argv[i] || *end != '\0' || ms < 1000 || ms > 60000) {
        std::fprintf(stderr, "lhwmon-helper: --watchdog-ms takes 1000 to 60000\n");
        return 2;
      }
      watchdogMs = static_cast<int>(ms);
    } else {
      std::fprintf(stderr, "usage: lhwmon-helper (started by lhwmon, speaks on stdin/stdout)\n");
      return 2;
    }
  }

  // No SA_RESTART: poll() returns EINTR and the loop sees the flag.
  struct sigaction sa{};
  sa.sa_handler = onSignal;
  sigemptyset(&sa.sa_mask);
  for (int sig : {SIGTERM, SIGINT, SIGHUP}) sigaction(sig, &sa, nullptr);
  std::signal(SIGPIPE, SIG_IGN);

  spareFromOomKiller();
  lhw::priv::Executor executor{lhw::SysFs(root)};
  g_executor = &executor;
  // On a stack of its own: the crash may be the stack's end.
  static char crashStack[64 * 1024];
  stack_t alternate{};
  alternate.ss_sp = crashStack;
  alternate.ss_size = sizeof crashStack;
  ::sigaltstack(&alternate, nullptr);
  struct sigaction crash{};
  crash.sa_handler = onCrash;
  crash.sa_flags = SA_RESETHAND | SA_NODEFER | SA_ONSTACK;
  sigemptyset(&crash.sa_mask);
  for (int sig : {SIGSEGV, SIGBUS, SIGILL, SIGFPE, SIGABRT}) sigaction(sig, &crash, nullptr);

  lhw::priv::ServeOptions options;
  options.watchdogMs = watchdogMs;
  options.stop = &g_stop;
  lhw::priv::serve(STDIN_FILENO, STDOUT_FILENO, executor, options);
  // The fans are back as they were. At once: a request a drive never
  // answered may still be waiting in its thread.
  ::_exit(0);
}
