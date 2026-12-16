#pragma once

#include <QByteArray>
#include <QCryptographicHash>
#include <QFile>
#include <QObject>
#include <QString>
#include <QUrl>
#include <functional>

#include "Updates.h"

class QNetworkAccessManager;
class QNetworkReply;
class QProcess;

// Replaces the running AppImage with a newer one, when told to:
//
//   1. the signed list of checksums of the release is downloaded and its
//      signature checked;
//   2. the new file is downloaded next to the old one and must match it;
//   3. the new file is run once, to say its version: one that does not
//      start on this system never takes the place of one that does;
//   4. install() puts it in place in one step and keeps the old one as
//      "<file>.old".
//
// Anything that goes wrong before the last step leaves the old file as it
// was. Starting the new copy is the caller's, who knows when it is a good
// moment.
class AppImageUpdater : public QObject {
  Q_OBJECT
 public:
  enum class State { Idle, Downloading, Testing, Ready };

  // `appImage`: the file to replace ($APPIMAGE), or a link to it.
  AppImageUpdater(const QString& appImage, const lhw::Ed25519Key& key, QObject* parent = nullptr);
  ~AppImageUpdater() override;

  // Why this AppImage cannot be replaced, to be shown; empty when it can.
  QString obstacle() const;
  const QString& file() const { return path_; }
  QString backup() const { return path_ + QStringLiteral(".old"); }

  void start(const QString& version, const lhw::SelfUpdate& update);
  void cancel();

  State state() const { return state_; }
  const QString& version() const { return version_; }
  int percent() const { return percent_; }  // of the download; -1: not known yet

  // With state Ready: puts the new file in place. On failure the old one is
  // still there, and the update is over.
  bool install(QString* error);
  // The new file only ran unpacked (no FUSE here): start it that way too.
  bool extractAndRun() const { return extract_; }

 signals:
  void changed();
  void ready();
  void failed(const QString& reason);

 private:
  void fetch(const std::string& url, qint64 limit, const std::function<void(const QByteArray&)>& done);
  void onChecksums(const QByteArray& list, const QByteArray& signature);
  void download();
  void onDownloaded();
  void test(bool extract);
  void onTested(bool extract);
  void setState(State state);
  void fail(const QString& reason);
  void reset();  // drops what is under way and the new file

  QString path_;
  lhw::Ed25519Key key_;
  State state_ = State::Idle;
  QString version_;
  lhw::SelfUpdate update_;
  QString expected_;  // SHA-256 of the new file, from the signed list
  int percent_ = -1;
  bool extract_ = false;
  QNetworkAccessManager* network_ = nullptr;
  QNetworkReply* reply_ = nullptr;
  QProcess* trial_ = nullptr;
  QFile new_;
  QCryptographicHash hash_{QCryptographicHash::Sha256};
};
