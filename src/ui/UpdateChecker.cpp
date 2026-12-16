#include "UpdateChecker.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QSettings>
#include <QSysInfo>
#include <QTimer>
#include <optional>

#include "AppControl.h"

namespace {

constexpr qint64 kMaxAnswer = 4 * 1024 * 1024;

// GitHub's description of a release, and the part of it kept in the
// settings (toJson) so that the sign is there at the next start too.
std::optional<lhw::Release> fromJson(const QByteArray& json) {
  const QJsonObject o = QJsonDocument::fromJson(json).object();
  lhw::Release r;
  r.version = o.value(QStringLiteral("tag_name")).toString().toStdString();
  if (!r.version.empty() && r.version[0] == 'v') r.version.erase(0, 1);
  r.page = o.value(QStringLiteral("html_url")).toString().toStdString();
  if (!lhw::compareVersions(r.version, r.version) || !lhw::trustedReleaseUrl(r.page)) return std::nullopt;
  for (const auto& v : o.value(QStringLiteral("assets")).toArray()) {
    const QJsonObject a = v.toObject();
    lhw::ReleaseAsset asset{a.value(QStringLiteral("name")).toString().toStdString(),
                            a.value(QStringLiteral("browser_download_url")).toString().toStdString()};
    if (!asset.name.empty() && lhw::trustedReleaseUrl(asset.url)) r.assets.push_back(std::move(asset));
  }
  return r;
}

QByteArray toJson(const lhw::Release& r) {
  QJsonArray assets;
  for (const auto& a : r.assets)
    assets.append(QJsonObject{{QStringLiteral("name"), QString::fromStdString(a.name)},
                              {QStringLiteral("browser_download_url"), QString::fromStdString(a.url)}});
  return QJsonDocument(QJsonObject{{QStringLiteral("tag_name"), QString::fromStdString(r.version)},
                                   {QStringLiteral("html_url"), QString::fromStdString(r.page)},
                                   {QStringLiteral("assets"), assets}})
      .toJson(QJsonDocument::Compact);
}

}  // namespace

UpdateChecker::UpdateChecker(lhw::OsRelease os, QObject* parent)
    : QObject(parent), os_(std::move(os)), kind_(lhw::installKind(app::launchContext())) {
  const QSettings s;
  automatic_ = s.value(QStringLiteral("updates/auto"), true).toBool();
  skipped_ = s.value(QStringLiteral("updates/skipped")).toString();
  lastCheck_ = s.value(QStringLiteral("updates/lastCheck"), 0).toLongLong();
  if (auto known = fromJson(s.value(QStringLiteral("updates/latest")).toByteArray())) latest_ = std::move(*known);
}

void UpdateChecker::start() {
  if (started_) return;
  started_ = true;
  // Not among everything else that happens at start; then a look every
  // hour at whether a day has gone by (also how a failed check is tried
  // again).
  QTimer::singleShot(10000, this, &UpdateChecker::checkIfDue);
  auto* hourly = new QTimer(this);
  connect(hourly, &QTimer::timeout, this, &UpdateChecker::checkIfDue);
  hourly->start(60 * 60 * 1000);
}

void UpdateChecker::setAutomatic(bool on) {
  if (automatic_ == on) return;
  automatic_ = on;
  QSettings().setValue(QStringLiteral("updates/auto"), on);
  checkIfDue();
}

void UpdateChecker::checkIfDue() {
  if (started_ && automatic_ && lhw::updateCheckDue(lastCheck_, QDateTime::currentSecsSinceEpoch())) check();
}

void UpdateChecker::check() {
  if (reply_) return;
  if (!network_) network_ = new QNetworkAccessManager(this);
  QNetworkRequest request(QUrl(QStringLiteral("https://api.github.com/repos/anto294/lhwmon/releases/latest")));
  request.setRawHeader("Accept", "application/vnd.github+json");
  // Qt would send the user's language and its own idea of a browser.
  request.setRawHeader("Accept-Language", "en");
  request.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("lhwmon"));
  request.setTransferTimeout(20000);
  reply_ = network_->get(request);
  connect(reply_, &QNetworkReply::downloadProgress, this, [this](qint64 received) {
    if (reply_ && received > kMaxAnswer) reply_->abort();
  });
  connect(reply_, &QNetworkReply::finished, this, &UpdateChecker::onReply);
  emit changed();
}

void UpdateChecker::onReply() {
  QNetworkReply* reply = reply_;
  reply_ = nullptr;
  reply->deleteLater();
  error_.clear();
  const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
  if (status != 0 && status != 200) {
    error_ = QStringLiteral("HTTP %1").arg(status);
  } else if (reply->error() != QNetworkReply::NoError) {
    error_ = reply->errorString();
  } else if (auto release = fromJson(reply->readAll())) {
    latest_ = std::move(*release);
    lastCheck_ = QDateTime::currentSecsSinceEpoch();
    QSettings s;
    s.setValue(QStringLiteral("updates/latest"), toJson(latest_));
    s.setValue(QStringLiteral("updates/lastCheck"), lastCheck_);
  } else {
    error_ = tr("unexpected answer");
  }
  emit changed();
  emit finished();
}

bool UpdateChecker::newer() const {
  return lhw::compareVersions(latest_.version, QCoreApplication::applicationVersion().toStdString()).value_or(0) > 0;
}

void UpdateChecker::skip() {
  skipped_ = version();
  QSettings().setValue(QStringLiteral("updates/skipped"), skipped_);
  emit changed();
}

QString UpdateChecker::fileName() const {
  const auto* a = lhw::updateAsset(latest_, kind_, os_, QSysInfo::buildCpuArchitecture().toStdString());
  return a ? QString::fromStdString(a->name) : QString();
}

QString UpdateChecker::fileUrl() const {
  const auto* a = lhw::updateAsset(latest_, kind_, os_, QSysInfo::buildCpuArchitecture().toStdString());
  return a ? QString::fromStdString(a->url) : QString();
}

QString UpdateChecker::command() const { return QString::fromStdString(lhw::updateCommand(lhw::SysFs(), kind_)); }

std::optional<lhw::SelfUpdate> UpdateChecker::selfUpdate() const {
  return lhw::selfUpdate(latest_, kind_, QSysInfo::buildCpuArchitecture().toStdString());
}
