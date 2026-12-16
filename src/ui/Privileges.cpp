#include "Privileges.h"

#include <unistd.h>

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QPointer>
#include <QTimer>
#include <thread>

#include "Privileged.h"
#include "SysFs.h"

namespace {

// lhwmon-helper next to the binary (build tree, AppImage) or in libexec
// (system packages, where the polkit action names it).
QString helperPath() {
  const QDir dir(QCoreApplication::applicationDirPath());
  for (const QString& rel : {QStringLiteral("lhwmon-helper"), QStringLiteral("../libexec/lhwmon-helper"),
                             QStringLiteral("../lib/lhwmon/lhwmon-helper")}) {
    const QFileInfo f(dir.filePath(rel));
    if (f.isFile() && f.isExecutable()) return f.canonicalFilePath();
  }
  return {};
}

QString pkexecPath() {
  for (const char* p : {"/usr/bin/pkexec", "/bin/pkexec", "/usr/local/bin/pkexec", "/run/wrappers/bin/pkexec"}) {
    if (QFileInfo(QString::fromLatin1(p)).isExecutable()) return QString::fromLatin1(p);
  }
  return {};
}

}  // namespace

Privileges::Privileges(QObject* parent)
    : QObject(parent), client_(std::make_shared<lhw::priv::HelperClient>()), root_(::geteuid() == 0) {
  ping_ = new QTimer(this);
  ping_->setInterval(3000);
  connect(ping_, &QTimer::timeout, this, &Privileges::keepAlive);
  // Already root: no password to ask for, so start right away.
  if (root_) QTimer::singleShot(0, this, &Privileges::unlock);
}

Privileges::~Privileges() { client_->stop(); }

void Privileges::setState(State s) {
  if (s == state_) return;
  state_ = s;
  if (s == State::Elevated)
    ping_->start();
  else
    ping_->stop();
  emit stateChanged(s);
}

bool Privileges::available() { return !lhw::SysFs::inFlatpak(); }

QString Privileges::unavailableReason() {
  return tr(
      "Administrator access is not available in the Flatpak version: the sandbox does not allow it. For fan "
      "control and the sensors that need root, use the AppImage.");
}

void Privileges::unlock() {
  if (state_ != State::Standard) return;
  if (!available()) {
    emit failed(unavailableReason());
    return;
  }
  const QString helper = helperPath();
  const QString appImage = qEnvironmentVariable("APPIMAGE");
  if (helper.isEmpty() && appImage.isEmpty()) {
    emit failed(tr("lhwmon-helper is missing from this installation."));
    return;
  }
  const QString pkexec = pkexecPath();
  if (!root_ && pkexec.isEmpty()) {
    emit failed(tr("pkexec (polkit) is not installed: start lhwmon as root for administrator access."));
    return;
  }
  startHelper(lhw::priv::helperCommand(helper.toStdString(), appImage.toStdString(), root_, pkexec.toStdString()));
}

void Privileges::startHelper(std::vector<std::string> argv) {
  if (state_ != State::Standard) return;
  setState(State::Starting);

  // pkexec waits for the password dialog: off the UI thread. The client is
  // shared, so it outlives this object if the window closes meanwhile.
  QPointer<Privileges> self(this);
  std::thread([self, client = client_, argv = std::move(argv)] {
    std::string error;
    const bool ok = client->start(argv, 5 * 60 * 1000, &error);
    QMetaObject::invokeMethod(QCoreApplication::instance(), [self, ok, error] {
      if (self) self->finishStart(ok, QString::fromStdString(error));
    });
  }).detach();
}

void Privileges::finishStart(bool ok, const QString& error) {
  if (ok) {
    setState(State::Elevated);
    return;
  }
  setState(State::Standard);
  // The two pkexec outcomes users actually meet, in their language.
  QString reason = error;
  if (error == QLatin1String("authorization was dismissed"))
    reason = tr("the request was dismissed");
  else if (error.startsWith(QLatin1String("not authorized")))
    reason = tr("wrong password, or no polkit authentication agent is running");
  emit failed(tr("Administrator access not granted: %1").arg(reason));
}

void Privileges::lock() {
  if (state_ != State::Elevated) return;
  client_->stop();
  setState(State::Standard);
}

void Privileges::keepAlive() {
  std::string error;
  if (client_->running() && client_->request("ping", 2000, &error)) return;
  client_->stop();
  setState(State::Standard);
  emit failed(tr("The administrator helper stopped."));
}
