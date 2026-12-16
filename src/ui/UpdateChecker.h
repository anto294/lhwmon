#pragma once

#include <QObject>
#include <QString>
#include <optional>

#include "Updates.h"

class QNetworkAccessManager;
class QNetworkReply;

// Whether a newer lhwmon is out: asks GitHub for the latest release once a
// day while the window runs (a choice in Settings), or when told to. It
// sends nothing about the machine, and downloads or installs nothing: the
// user opens the page or the file in the browser, or has the AppImage
// replace itself (AppImageUpdater).
class UpdateChecker : public QObject {
  Q_OBJECT
 public:
  explicit UpdateChecker(lhw::OsRelease os, QObject* parent = nullptr);

  // Starts the daily checks; until then only check() asks.
  void start();
  bool automatic() const { return automatic_; }
  void setAutomatic(bool on);

  void check();
  bool checking() const { return reply_ != nullptr; }
  // Why the last check failed; empty after one that worked.
  const QString& error() const { return error_; }
  qint64 lastCheck() const { return lastCheck_; }  // seconds since the epoch, 0: never

  // The latest release known is newer than this copy.
  bool newer() const;
  // Newer, and not a version the user chose to skip: worth a sign.
  bool announced() const { return newer() && version() != skipped_; }
  QString version() const { return QString::fromStdString(latest_.version); }
  void skip();

  lhw::InstallKind installKind() const { return kind_; }
  QString pageUrl() const { return QString::fromStdString(latest_.page); }
  // The file that updates this copy; empty when the page has to do.
  QString fileName() const;
  QString fileUrl() const;
  // What to type to update this copy, where the system does it; or empty.
  QString command() const;
  // What the AppImage needs to replace itself, when it can.
  std::optional<lhw::SelfUpdate> selfUpdate() const;

 signals:
  void changed();
  void finished();  // a check ended, well or not

 private:
  void checkIfDue();
  void onReply();

  lhw::OsRelease os_;
  lhw::InstallKind kind_;
  lhw::Release latest_;
  QString skipped_;
  QString error_;
  qint64 lastCheck_ = 0;
  bool automatic_ = true;
  bool started_ = false;
  QNetworkAccessManager* network_ = nullptr;
  QNetworkReply* reply_ = nullptr;
};
