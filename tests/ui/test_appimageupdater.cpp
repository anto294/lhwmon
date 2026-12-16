// The AppImage replacing itself, against a small web server on this
// machine. The "AppImages" are shell scripts that say a version.
#include <unistd.h>

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QMap>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>

#include "AppImageUpdater.h"
#include "UiTestSupport.h"

namespace {

using State = AppImageUpdater::State;

const QByteArray kOld = "#!/bin/sh\necho \"lhwmon 0.7.0\"\n";
const QByteArray kGood = "#!/bin/sh\necho \"lhwmon 9.9.9\"\n";

// The release 9.9.9, signed by openssl with a key made for these tests and
// thrown away: changing a script means signing the list again.
const char* const kList =
    "# lhwmon 9.9.9\n"
    "275239824e00e61b0a220e61a41791c7e9b4bd726f8b0c27077a338f8131c9dc  broken.AppImage\n"
    "8146434afb1e952e6360be7c03182787c4149a3bcc67a4d4350f193361cae23a  good.AppImage\n"
    "da30bf6533e3fee993aea765d58d7c1d67fd32d65172681ce873ccc71b9a3688  older.AppImage\n"
    "3ea4b20d8350838cf6fe47b362bbd8f793508573fd1719f99886b1791eff2739  unpacked.AppImage\n";
const char* const kSignature =
    "ye+FL2LPx5lKaKHp34MHVW2eznZ0ZVaOdXFXrqzjw3o2lUb/Va1+suWwQfcwUVHPeF367zYMVLNdRL/NO4YjDA==\n";
constexpr lhw::Ed25519Key kKey{0xee, 0x7a, 0xe7, 0xb6, 0x6c, 0xf9, 0x18, 0x7a, 0x26, 0xbd, 0x2d,
                               0xe9, 0x75, 0xfa, 0x00, 0x95, 0x01, 0x8d, 0xd9, 0x3b, 0xbe, 0x65,
                               0x10, 0xee, 0x69, 0x4d, 0xda, 0xbe, 0x92, 0xcb, 0xb5, 0x37};

// Answers GET with the files it is given; `stall` leaves one half sent.
class Server : public QTcpServer {
 public:
  Server() {
    files = {
        {"/SHA256SUMS", kList},
        {"/SHA256SUMS.sig", kSignature},
        {"/good.AppImage", kGood},
        {"/broken.AppImage", "#!/bin/sh\nexit 1\n"},
        {"/unpacked.AppImage", "#!/bin/sh\n[ \"$APPIMAGE_EXTRACT_AND_RUN\" = 1 ] || exit 127\necho \"lhwmon 9.9.9\"\n"},
        {"/older.AppImage", "#!/bin/sh\necho \"lhwmon 9.9.8\"\n"}};
    listen(QHostAddress::LocalHost);
    connect(this, &QTcpServer::newConnection, this, [this] {
      QTcpSocket* s = nextPendingConnection();
      connect(s, &QTcpSocket::disconnected, s, &QObject::deleteLater);
      connect(s, &QTcpSocket::readyRead, this, [this, s] {
        if (!s->peek(65536).contains("\r\n\r\n")) return;
        const QByteArray path = s->readAll().split(' ').value(1);
        asked << path;
        const bool known = files.contains(path);
        const QByteArray body = files.value(path);
        s->write(QByteArray("HTTP/1.1 ") + (known ? "200 OK" : "404 Not Found") +
                 "\r\nConnection: close\r\nContent-Length: " + QByteArray::number(body.size()) + "\r\n\r\n");
        if (path == stall) {
          s->write(body.left(body.size() / 2));
          return;
        }
        s->write(body);
        s->disconnectFromHost();
      });
    });
  }
  QMap<QByteArray, QByteArray> files;
  QByteArray stall;
  QList<QByteArray> asked;
};

struct Setup {
  Setup() {
    path = QDir(folder.path()).filePath(QStringLiteral("My lhwmon.AppImage"));
    QFile f(path);
    CHECK(f.open(QIODevice::WriteOnly) && f.write(kOld) == kOld.size());
    f.setPermissions(QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner | QFile::ReadGroup);
    f.close();
    watch(std::make_unique<AppImageUpdater>(path, kKey));
  }
  void watch(std::unique_ptr<AppImageUpdater> u) {
    updater = std::move(u);
    QObject::connect(updater.get(), &AppImageUpdater::ready, updater.get(), [this] { ready = true; });
    QObject::connect(updater.get(), &AppImageUpdater::failed, updater.get(), [this](const QString& r) { failure = r; });
  }
  void start(const std::string& file, const QString& version = QStringLiteral("9.9.9")) const {
    const std::string base = "http://127.0.0.1:" + std::to_string(server.serverPort()) + "/";
    updater->start(version,
                   {{file, base + file}, {"SHA256SUMS", base + "SHA256SUMS"}, {"sig", base + "SHA256SUMS.sig"}});
  }
  // Runs an update to its end; true when the new file is ready.
  bool run(const std::string& file, const QString& version = QStringLiteral("9.9.9")) {
    start(file, version);
    CHECK(test::waitFor([this] { return ready || !failure.isEmpty(); }, 20000));
    return ready;
  }
  static QByteArray read(const QString& file) {
    QFile f(file);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
  }
  // The folder holds the old file, as it was, and nothing else.
  bool untouched() const {
    return QDir(folder.path()).entryList(QDir::Files | QDir::Hidden).size() == 1 && read(path) == kOld;
  }

  QTemporaryDir folder;
  Server server;
  QString path;
  std::unique_ptr<AppImageUpdater> updater;
  bool ready = false;
  QString failure;
};

}  // namespace

TEST(appimage_update_replaces_the_file_and_keeps_the_old_one) {
  Setup s;
  CHECK_EQ(s.updater->obstacle().toStdString(), std::string());
  CHECK(s.run("good.AppImage"));
  CHECK(s.updater->state() == State::Ready);
  CHECK(Setup::read(s.path) == kOld);  // nothing moves before it is told to
  QString error;
  CHECK(s.updater->install(&error));
  CHECK(s.updater->state() == State::Idle);
  CHECK(!s.updater->extractAndRun());
  CHECK(Setup::read(s.path) == kGood);
  CHECK(Setup::read(s.updater->backup()) == kOld);
  CHECK(QFileInfo(s.path).permission(QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner | QFile::ReadGroup));
  CHECK(!QFileInfo(s.path).permission(QFile::ReadOther));
  CHECK_EQ(QDir(s.folder.path()).entryList(QDir::Files | QDir::Hidden).size(), 2);
  CHECK(!s.updater->install(&error));  // only once
  // The next update takes the place of the backup too.
  s.ready = false;
  CHECK(s.run("good.AppImage"));
  CHECK(s.updater->install(&error));
  CHECK(Setup::read(s.updater->backup()) == kGood);
}

TEST(appimage_update_through_a_link_replaces_what_it_points_to) {
  Setup s;
  const QString link = QDir(s.folder.path()).filePath(QStringLiteral("link"));
  CHECK(QFile::link(s.path, link));
  s.watch(std::make_unique<AppImageUpdater>(link, kKey));
  CHECK(s.run("good.AppImage"));
  CHECK(s.updater->install(nullptr));
  CHECK(QFileInfo(link).isSymLink());
  CHECK(Setup::read(s.path) == kGood);
}

TEST(appimage_update_refuses_what_is_not_signed) {
  {
    Setup s;  // another file under the same name
    s.server.files["/good.AppImage"] = "#!/bin/sh\ntouch \"$0.ran\"\necho \"lhwmon 9.9.9\"\n";
    CHECK(!s.run("good.AppImage"));
    CHECK(s.untouched());  // nor was it ever run
  }
  {
    Setup s;  // a list changed to match it
    s.server.files["/SHA256SUMS"].replace("8146434a", "00000000");
    CHECK(!s.run("good.AppImage"));
    CHECK(!s.server.asked.contains("/good.AppImage"));
    CHECK(s.untouched());
  }
  {
    Setup s;  // an old release announced as a new one
    CHECK(!s.run("good.AppImage", QStringLiteral("10.0.0")));
    CHECK(!s.server.asked.contains("/good.AppImage"));
    CHECK(s.untouched());
  }
  {
    Setup s;  // signed with another key: this is the real one
    s.watch(std::make_unique<AppImageUpdater>(s.path, lhw::updateKey()));
    CHECK(!s.run("good.AppImage"));
    CHECK(s.untouched());
  }
  {
    Setup s;
    s.server.files["/other.AppImage"] = kGood;
    CHECK(!s.run("other.AppImage"));
    CHECK(s.untouched());
  }
}

TEST(appimage_update_refuses_what_does_not_start) {
  for (const char* file : {"broken.AppImage", "older.AppImage"}) {
    Setup s;
    CHECK(!s.run(file));
    CHECK(s.updater->state() == State::Idle);
    CHECK(s.untouched());
  }
}

TEST(appimage_update_without_fuse_runs_it_unpacked) {
  Setup s;
  CHECK(s.run("unpacked.AppImage"));
  CHECK(s.updater->extractAndRun());
}

TEST(appimage_update_download_problems) {
  for (const char* missing : {"/SHA256SUMS", "/SHA256SUMS.sig", "/good.AppImage"}) {
    Setup s;
    s.server.files.remove(missing);
    CHECK(!s.run("good.AppImage"));
    CHECK(s.failure.contains(QStringLiteral("404")));
    CHECK(s.untouched());
    // And it can be tried again.
    s.server.files = Server().files;
    s.failure.clear();
    CHECK(s.run("good.AppImage"));
  }
  Setup s;  // the list larger than any list is
  s.server.files["/SHA256SUMS"] = QByteArray(1024 * 1024, 'x');
  CHECK(!s.run("good.AppImage"));
  CHECK(s.untouched());
}

TEST(appimage_update_cancelled_leaves_nothing) {
  Setup s;
  s.server.stall = "/good.AppImage";
  // Some of the new file is on the disk, next to the old one.
  const auto halfway = [&s] {
    for (const QFileInfo& f : QDir(s.folder.path()).entryInfoList(QDir::Files | QDir::Hidden))
      if (f.fileName().startsWith(QLatin1Char('.'))) return s.server.asked.contains(s.server.stall);
    return false;
  };
  s.start("good.AppImage");
  CHECK(test::waitFor(halfway));
  CHECK_EQ(QDir(s.folder.path()).entryList(QDir::Files | QDir::Hidden).size(), 2);
  s.updater->cancel();
  CHECK(s.updater->state() == State::Idle);
  CHECK(s.untouched());
  CHECK(s.failure.isEmpty());
  // Closing lhwmon in the middle of a download, or with it ready.
  s.start("good.AppImage");
  CHECK(test::waitFor(halfway));
  s.updater.reset();
  CHECK(s.untouched());
  s.server.stall.clear();
  s.watch(std::make_unique<AppImageUpdater>(s.path, kKey));
  CHECK(s.run("good.AppImage"));
  s.updater.reset();
  CHECK(s.untouched());
}

TEST(appimage_update_removes_what_a_crash_left) {
  Setup s;
  QFile left(QDir(s.folder.path()).filePath(QStringLiteral(".lhwmon-update-123")));
  CHECK(left.open(QIODevice::WriteOnly));
  left.close();
  CHECK(s.run("good.AppImage"));
  CHECK(!left.exists());
}

TEST(appimage_update_needs_a_folder_it_can_write) {
  Setup s;
  CHECK(!AppImageUpdater(s.path + QStringLiteral(".gone"), kKey).obstacle().isEmpty());
  if (::geteuid() == 0) return;  // root writes everywhere
  const QFile::Permissions before = QFile::permissions(s.folder.path());
  CHECK(QFile::setPermissions(s.folder.path(), QFile::ReadOwner | QFile::ExeOwner));
  const bool told = !s.updater->obstacle().isEmpty();
  s.start("good.AppImage");
  const bool refused = s.updater->state() == State::Idle && !s.failure.isEmpty();
  QFile::setPermissions(s.folder.path(), before);
  CHECK(told);
  CHECK(refused);
}

TEST(appimage_update_that_cannot_take_its_place_changes_nothing) {
  if (::geteuid() == 0) return;
  Setup s;
  CHECK(s.run("good.AppImage"));
  const QFile::Permissions before = QFile::permissions(s.folder.path());
  CHECK(QFile::setPermissions(s.folder.path(), QFile::ReadOwner | QFile::ExeOwner));
  QString error;
  const bool installed = s.updater->install(&error);
  QFile::setPermissions(s.folder.path(), before);
  CHECK(!installed);
  CHECK(!error.isEmpty());
  CHECK(Setup::read(s.path) == kOld);
}
