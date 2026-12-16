#pragma once

#include <QObject>
#include <QString>
#include <memory>
#include <string>
#include <vector>

namespace lhw::priv {
class HelperClient;
}
class QTimer;

// Administrator access for the UI: starts lhwmon-helper (through pkexec, or
// directly when lhwmon already runs as root), keeps it alive with a
// periodic ping (the helper's watchdog restores fans without one) and
// notices when it goes away.
class Privileges : public QObject {
  Q_OBJECT
 public:
  enum class State { Standard, Starting, Elevated };

  explicit Privileges(QObject* parent = nullptr);
  ~Privileges() override;

  State state() const { return state_; }
  bool runningAsRoot() const { return root_; }
  // Shared with the sampler thread; requests are thread-safe.
  std::shared_ptr<lhw::priv::HelperClient> client() const { return client_; }

  // False in a Flatpak: the sandbox runs with no new privileges, so neither
  // pkexec nor the helper can work there.
  static bool available();
  // Why available() is false, for the UI.
  static QString unavailableReason();

  // Asks for the password (polkit) and starts the helper, asynchronously.
  void unlock();
  // The same with the command given: unlock() works it out; the tests start
  // the helper on a synthetic tree.
  void startHelper(std::vector<std::string> argv);
  // Stops the helper: every fan it touched goes back to its saved state.
  void lock();

 signals:
  void stateChanged(Privileges::State state);
  void failed(const QString& message);

 private:
  void setState(State s);
  void finishStart(bool ok, const QString& error);
  void keepAlive();

  std::shared_ptr<lhw::priv::HelperClient> client_;
  State state_ = State::Standard;
  bool root_ = false;
  QTimer* ping_;
};
