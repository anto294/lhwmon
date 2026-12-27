// The AppImage in the desktop's menu and among what starts at login, in
// folders of the tests' own (test_ui_main.cpp).

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>

#include "AppControl.h"
#include "AppSettings.h"
#include "UiTestSupport.h"

namespace {

std::string text(const QString& file) {
  QFile f(file);
  return f.open(QIODevice::ReadOnly) ? f.readAll().toStdString() : std::string();
}

void put(const QString& file, const QByteArray& content) {
  QDir().mkpath(QFileInfo(file).absolutePath());
  QFile f(file);
  CHECK(f.open(QIODevice::WriteOnly) && f.write(content) == content.size());
}

// lhwmon as an AppImage that is that file.
struct AsAppImage {
  explicit AsAppImage(const QString& file) {
    put(file, "an AppImage");
    qputenv("APPIMAGE", file.toLocal8Bit());
  }
  ~AsAppImage() {
    qunsetenv("APPIMAGE");
    QFile::remove(app::menuEntryFile());
    QFile::remove(app::autostartFile());
  }
};

}  // namespace

TEST(app_menu_entry_of_an_appimage) {
  CHECK(!app::menuEntryAvailable());  // not one: the packages have theirs
  QString error;
  CHECK(!app::setMenuEntry(true, &error));
  CHECK(!error.isEmpty());
  CHECK(!QFileInfo::exists(app::menuEntryFile()));

  const QTemporaryDir home;
  const QString first = home.filePath(QStringLiteral("Downloads/lhwmon (1).AppImage"));
  const AsAppImage run(first);
  CHECK(app::menuEntryAvailable());
  CHECK(!app::menuEntryEnabled());
  CHECK(app::setMenuEntry(true, &error));
  CHECK(app::menuEntryEnabled());
  const std::string entry = text(app::menuEntryFile());
  CHECK_EQ(lhw::entryProgram(entry), first.toStdString());
  CHECK(entry.find("\nComment[it]=") != std::string::npos);  // the packages' own, translations included
  CHECK(app::resetPaths({}).contains(app::menuEntryFile()));

  CHECK(app::setMenuEntry(false, &error));
  CHECK(!app::menuEntryEnabled());
  CHECK(!QFileInfo::exists(app::menuEntryFile()));
  CHECK(app::setMenuEntry(false, &error));  // twice is fine
}

TEST(app_entries_follow_a_moved_appimage) {
  const QTemporaryDir home;
  const QString before = home.filePath(QStringLiteral("a/lhwmon.AppImage")),
                now = home.filePath(QStringLiteral("b/new.AppImage"));
  const AsAppImage run(before);
  CHECK(app::setMenuEntry(true, nullptr));
  CHECK(app::setAutostart(true, nullptr));

  // A second copy, started while the first is still there: they stay as they are.
  put(now, "another AppImage");
  qputenv("APPIMAGE", now.toLocal8Bit());
  app::followAppImage();
  CHECK_EQ(lhw::entryProgram(text(app::menuEntryFile())), before.toStdString());
  CHECK_EQ(lhw::entryProgram(text(app::autostartFile())), before.toStdString());

  CHECK(QFile::remove(before));
  app::followAppImage();
  CHECK_EQ(lhw::entryProgram(text(app::menuEntryFile())), now.toStdString());
  CHECK_EQ(lhw::entryProgram(text(app::autostartFile())), now.toStdString());

  // Turned off, nothing comes back by itself.
  CHECK(app::setMenuEntry(false, nullptr));
  CHECK(app::setAutostart(false, nullptr));
  app::followAppImage();
  CHECK(!QFileInfo::exists(app::menuEntryFile()));
  CHECK(!QFileInfo::exists(app::autostartFile()));
}

// The desktop looks for the icon of the window in the entry it was started from.
TEST(app_is_the_one_of_its_menu_entry) {
  const QByteArray dirs = qgetenv("XDG_DATA_DIRS");
  const QTemporaryDir home, system;  // where lhwmon may be installed for all, too
  qputenv("XDG_DATA_DIRS", system.path().toLocal8Bit());
  const std::string own = "io.github.anto294.lhwmon";
  const auto name = [] { return app::desktopFileName().toStdString(); };
  CHECK_EQ(name(), own);  // no AppImage

  const QString file = home.filePath(QStringLiteral("My apps/lhwmon.appimage"));
  const QDir menu = QFileInfo(app::menuEntryFile()).dir();
  const QString theirs = menu.filePath(QStringLiteral("lhwmon.x.desktop")),
                other = menu.filePath(QStringLiteral("a-first-one.desktop"));
  {
    const AsAppImage run(file);
    CHECK_EQ(name(), own);
    put(other, "[Desktop Entry]\nExec=env A=1 /opt/lhwmon.appimage\n");
    CHECK_EQ(name(), own);
    put(theirs, "[Desktop Entry]\nExec=env DESKTOPINTEGRATION=1 \"" + file.toLocal8Bit() + "\" %U\n");
    CHECK_EQ(name(), std::string("lhwmon.x"));
    // Through a link, too.
    const QString link = home.filePath(QStringLiteral("link.appimage"));
    CHECK(QFile::link(file, link));
    put(theirs, "[Desktop Entry]\nExec=" + link.toLocal8Bit() + "\n");
    CHECK_EQ(name(), std::string("lhwmon.x"));
    // lhwmon's own comes first, of the user or for all; not the one inside.
    CHECK(app::setMenuEntry(true, nullptr));
    CHECK_EQ(name(), own);
    CHECK(app::setMenuEntry(false, nullptr));
    CHECK_EQ(name(), std::string("lhwmon.x"));
    put(system.filePath(QStringLiteral("applications/io.github.anto294.lhwmon.desktop")), "[Desktop Entry]\n");
    CHECK_EQ(name(), own);
    qputenv("APPDIR", system.path().toLocal8Bit());
    CHECK_EQ(name(), std::string("lhwmon.x"));
    qunsetenv("APPDIR");
  }
  CHECK(QFile::remove(theirs) && QFile::remove(other));
  dirs.isEmpty() ? qunsetenv("XDG_DATA_DIRS") : qputenv("XDG_DATA_DIRS", dirs);
}

// Some tools put AppImages in the menu by themselves: their entry is theirs.
// A dialog takes a folder that is not there for the name of a file.
TEST(app_dialogs_start_from_a_folder) {
  const QTemporaryDir dir;
  const QString here = dir.path();
  CHECK(app::startFolder(here) == here);
  CHECK(app::startFolder(here + QStringLiteral("/lhwmon logs")) == here);
  CHECK(app::startFolder(here + QStringLiteral("/a/b/c")) == here);
  QFile file(here + QStringLiteral("/file"));
  CHECK(file.open(QIODevice::WriteOnly));
  CHECK(app::startFolder(file.fileName()) == here);
  CHECK_EQ(app::startFolder(QStringLiteral("/")).toStdString(), std::string("/"));
  CHECK(QFileInfo(app::startFolder(QStringLiteral("/no such folder/at all"))).isRoot());
  CHECK(app::startFolder({}).isEmpty());  // up to the dialog
}

TEST(app_menu_entry_of_someone_else) {
  const QTemporaryDir home;
  const AsAppImage run(home.filePath(QStringLiteral("lhwmon.AppImage")));
  put(app::menuEntryFile(), "[Desktop Entry]\nType=Application\nName=lhwmon\nExec=/opt/lhwmon\n");
  CHECK(!app::menuEntryAvailable());
  CHECK(!app::menuEntryEnabled());
  CHECK(!app::setMenuEntry(true, nullptr));
  CHECK(app::setMenuEntry(false, nullptr));
  CHECK(QFileInfo::exists(app::menuEntryFile()));
}
