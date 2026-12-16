#include "AppImageUpdater.h"

#include <fcntl.h>
#include <unistd.h>

#include <QDir>
#include <QFileInfo>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QProcess>
#include <QProcessEnvironment>
#include <QTimer>
#include <cerrno>
#include <cstdio>
#include <cstring>

namespace {

constexpr qint64 kMaxList = 64LL * 1024;
constexpr qint64 kMaxFile = 512LL * 1024 * 1024;
// The first start of an AppImage, on a slow disk, unpacked.
constexpr int kTrialMs = 60000;

QString systemError() { return QString::fromLocal8Bit(std::strerror(errno)); }

// What a file name must survive: a power cut right after the update.
void syncFolder(const QString& folder) {
  const int fd = ::open(QFile::encodeName(folder).constData(), O_RDONLY | O_DIRECTORY | O_CLOEXEC);
  if (fd < 0) return;
  ::fsync(fd);
  ::close(fd);
}

}  // namespace

AppImageUpdater::AppImageUpdater(const QString& appImage, const lhw::Ed25519Key& key, QObject* parent)
    : QObject(parent), path_(QFileInfo(appImage).canonicalFilePath()), key_(key) {}

AppImageUpdater::~AppImageUpdater() { reset(); }

QString AppImageUpdater::obstacle() const {
  const QFileInfo info(path_);
  if (path_.isEmpty() || !info.isFile()) return tr("The AppImage is no longer where it was started from.");
  if (!QFileInfo(info.absolutePath()).isWritable())
    return tr("%1 cannot be written to: download the new version by hand.")
        .arg(QDir::toNativeSeparators(info.absolutePath()));
  return {};
}

void AppImageUpdater::setState(State state) {
  state_ = state;
  emit changed();
}

void AppImageUpdater::reset() {
  if (reply_) {
    reply_->disconnect(this);
    reply_->abort();
    reply_->deleteLater();
    reply_ = nullptr;
  }
  if (trial_) {
    trial_->disconnect(this);
    trial_->kill();
    trial_->waitForFinished(2000);
    trial_->deleteLater();
    trial_ = nullptr;
  }
  if (new_.isOpen()) new_.close();
  if (!new_.fileName().isEmpty()) {
    new_.remove();
    new_.setFileName({});
  }
  percent_ = -1;
}

void AppImageUpdater::fail(const QString& reason) {
  reset();
  setState(State::Idle);
  emit failed(reason);
}

void AppImageUpdater::cancel() {
  if (state_ == State::Idle) return;
  reset();
  setState(State::Idle);
}

void AppImageUpdater::start(const QString& version, const lhw::SelfUpdate& update) {
  if (state_ != State::Idle) return;
  version_ = version;
  update_ = update;
  extract_ = false;
  if (const QString why = obstacle(); !why.isEmpty()) return fail(why);
  setState(State::Downloading);
  fetch(update_.checksums.url, kMaxList, [this](const QByteArray& list) {
    fetch(update_.signature.url, kMaxList, [this, list](const QByteArray& signature) { onChecksums(list, signature); });
  });
}

void AppImageUpdater::fetch(const std::string& url, qint64 limit, const std::function<void(const QByteArray&)>& done) {
  if (!network_) network_ = new QNetworkAccessManager(this);
  QNetworkRequest request(QUrl(QString::fromStdString(url)));
  request.setRawHeader("Accept-Language", "en");
  request.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("lhwmon"));
  request.setTransferTimeout(30000);  // without a single byte
  reply_ = network_->get(request);
  connect(reply_, &QNetworkReply::downloadProgress, this, [this, limit](qint64 received, qint64) {
    if (received > limit) fail(tr("The download is larger than it should be."));
  });
  connect(reply_, &QNetworkReply::finished, this, [this, done] {
    QNetworkReply* reply = reply_;
    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    if (status != 0 && status != 200) return fail(tr("Download failed: %1").arg(QStringLiteral("HTTP %1").arg(status)));
    if (reply->error() != QNetworkReply::NoError) return fail(tr("Download failed: %1").arg(reply->errorString()));
    const QByteArray data = reply->readAll();
    reply_ = nullptr;
    reply->deleteLater();
    done(data);
  });
}

void AppImageUpdater::onChecksums(const QByteArray& list, const QByteArray& signature) {
  using Status = lhw::SignedChecksum::Status;
  const auto answer = lhw::signedChecksum(list.toStdString(), QByteArray::fromBase64(signature.trimmed()).toStdString(),
                                          key_, version_.toStdString(), update_.file.name);
  switch (answer.status) {
    case Status::Ok:
      break;
    case Status::BadSignature:
      return fail(tr("The signature of the new version is not lhwmon's: it was not installed."));
    case Status::OtherVersion:
      return fail(tr("The signed files are of another version: they were not installed."));
    case Status::NotListed:
      return fail(tr("The new version has no signed checksum: it was not installed."));
  }
  expected_ = QString::fromStdString(answer.sha256);
  download();
}

void AppImageUpdater::download() {
  // Next to the old file, as only there can it take its place in one step.
  // Copies left behind by a crash go first.
  QDir folder = QFileInfo(path_).absoluteDir();
  const QString prefix = QStringLiteral(".lhwmon-update-");
  for (const QString& left : folder.entryList({prefix + QLatin1Char('*')}, QDir::Files | QDir::Hidden))
    folder.remove(left);
  new_.setFileName(folder.filePath(prefix + QString::number(::getpid())));
  if (!new_.open(QIODevice::WriteOnly | QIODevice::NewOnly)) {
    const QString why = new_.errorString();
    new_.setFileName({});
    return fail(tr("Cannot write the new version: %1").arg(why));
  }
  hash_.reset();

  const auto take = [this] {
    const QByteArray data = reply_->readAll();
    hash_.addData(data);
    if (new_.write(data) == data.size()) return true;
    fail(tr("Cannot write the new version: %1").arg(new_.errorString()));
    return false;
  };
  fetch(update_.file.url, kMaxFile, [this](const QByteArray& rest) {
    hash_.addData(rest);
    if (new_.write(rest) != rest.size() || !new_.flush() || ::fsync(new_.handle()) != 0)
      return fail(tr("Cannot write the new version: %1").arg(new_.errorString()));
    onDownloaded();
  });
  connect(reply_, &QNetworkReply::readyRead, this, take);
  connect(reply_, &QNetworkReply::downloadProgress, this, [this](qint64 received, qint64 total) {
    const int percent = total > 0 ? static_cast<int>(received * 100 / total) : -1;
    if (state_ != State::Downloading || percent == percent_) return;
    percent_ = percent;
    emit changed();
  });
}

void AppImageUpdater::onDownloaded() {
  if (QString::fromLatin1(hash_.result().toHex()) != expected_)
    return fail(tr("The new version arrived damaged: it was not installed."));
  // As the old one, and runnable: it may have been started through a
  // launcher that does not need the bit.
  const auto permissions = QFileInfo(path_).permissions() | QFile::ReadOwner | QFile::ExeOwner;
  if (!new_.setPermissions(permissions)) return fail(tr("Cannot write the new version: %1").arg(new_.errorString()));
  new_.close();  // a file open for writing cannot be run
  setState(State::Testing);
  test(false);
}

void AppImageUpdater::test(bool extract) {
  trial_ = new QProcess(this);
  // What this copy's own runtime set is not for the new one.
  QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
  for (const char* name : {"APPIMAGE", "APPDIR", "ARGV0", "OWD"}) env.remove(QLatin1String(name));
  if (extract) env.insert(QStringLiteral("APPIMAGE_EXTRACT_AND_RUN"), QStringLiteral("1"));
  trial_->setProcessEnvironment(env);
  trial_->setStandardInputFile(QProcess::nullDevice());
  connect(trial_, &QProcess::finished, this, [this, extract] { onTested(extract); });
  connect(trial_, &QProcess::errorOccurred, this, [this, extract](QProcess::ProcessError e) {
    if (e == QProcess::FailedToStart) onTested(extract);
  });
  QTimer::singleShot(kTrialMs, trial_, &QProcess::kill);
  trial_->start(new_.fileName(), {QStringLiteral("--version")});
}

void AppImageUpdater::onTested(bool extract) {
  QProcess* trial = trial_;
  trial_ = nullptr;
  trial->disconnect(this);
  trial->deleteLater();
  const bool ran = trial->error() != QProcess::FailedToStart && trial->exitStatus() == QProcess::NormalExit &&
                   trial->exitCode() == 0;
  const QString said = QString::fromUtf8(trial->readAllStandardOutput()).trimmed();
  if (ran && said == QStringLiteral("lhwmon %1").arg(version_)) {
    extract_ = extract;
    setState(State::Ready);
    emit ready();
    return;
  }
  // Without FUSE an AppImage runs only unpacked.
  if (!ran && !extract) return test(true);
  fail(tr("The new version does not start on this system: the current one stays."));
}

bool AppImageUpdater::install(QString* error) {
  if (state_ != State::Ready) return false;
  const QByteArray from = QFile::encodeName(new_.fileName()), to = QFile::encodeName(path_),
                   old = QFile::encodeName(backup());
  // The old file gets a second name, then the new one takes the first: at
  // no moment is there no lhwmon. Where a file cannot have two names (a
  // FAT stick), it is moved, and moved back if the second step fails.
  ::unlink(old.constData());
  const bool linked = ::link(to.constData(), old.constData()) == 0;
  const bool moved = !linked && ::rename(to.constData(), old.constData()) == 0;
  if ((!linked && !moved) || ::rename(from.constData(), to.constData()) != 0) {
    const QString why = systemError();
    if (moved) (void)::rename(old.constData(), to.constData());
    if (linked) ::unlink(old.constData());
    if (error) *error = tr("Cannot replace %1: %2").arg(path_, why);
    reset();
    setState(State::Idle);
    return false;
  }
  syncFolder(QFileInfo(path_).absolutePath());
  new_.setFileName({});  // in place now: not ours to remove
  setState(State::Idle);
  return true;
}
