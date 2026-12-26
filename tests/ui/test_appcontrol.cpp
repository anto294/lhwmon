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

// Some tools put AppImages in the menu by themselves: their entry is theirs.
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
