#include <algorithm>
#include <fstream>

#include "AppSettings.h"
#include "TestSupport.h"

using namespace lhw;

TEST(app_language_ids) {
  for (const UiLanguage l : {UiLanguage::System, UiLanguage::English, UiLanguage::Italian}) {
    const auto parsed = parseUiLanguage(uiLanguageId(l));
    CHECK(parsed.has_value());
    CHECK(parsed.value() == l);
  }
  CHECK(!parseUiLanguage("fr").has_value());
  CHECK(!parseUiLanguage("").has_value());
  CHECK(!uiLanguageTranslation(UiLanguage::System).has_value());
  CHECK_EQ(uiLanguageTranslation(UiLanguage::English).value_or("x"), std::string());
  CHECK_EQ(uiLanguageTranslation(UiLanguage::Italian).value_or("x"), std::string("it"));
}

TEST(app_refresh_intervals) {
  const auto& all = refreshIntervals();
  CHECK(std::find(all.begin(), all.end(), kDefaultRefreshMs) != all.end());
  CHECK(std::is_sorted(all.begin(), all.end()));
  for (const int v : all) CHECK_EQ(nearestRefreshInterval(v), v);
  CHECK_EQ(nearestRefreshInterval(0), 250);
  CHECK_EQ(nearestRefreshInterval(-5), 250);
  CHECK_EQ(nearestRefreshInterval(900), 1000);
  CHECK_EQ(nearestRefreshInterval(1600), 2000);
  CHECK_EQ(nearestRefreshInterval(60000), 5000);
}

TEST(app_autostart_entry) {
  CHECK_EQ(quoteExecArg("/usr/bin/lhwmon"), std::string("/usr/bin/lhwmon"));
  CHECK_EQ(quoteExecArg("/home/a b/lhwmon.AppImage"), std::string("\"/home/a b/lhwmon.AppImage\""));
  CHECK_EQ(quoteExecArg("/x/$HOME\"q\"`c`\\"), std::string("\"/x/\\$HOME\\\"q\\\"\\`c\\`\\\\\""));
  CHECK_EQ(quoteExecArg("/x/100%"), std::string("/x/100%%"));
  CHECK_EQ(quoteExecArg(""), std::string("\"\""));

  const std::string e =
      autostartEntry({"/opt/my apps/lhwmon.AppImage"}, "lhwmon", "Hardware\nmonitor", "io.github.anto294.lhwmon");
  CHECK(e.rfind("[Desktop Entry]\n", 0) == 0);
  CHECK(e.find("\nType=Application\n") != std::string::npos);
  CHECK(e.find("\nExec=\"/opt/my apps/lhwmon.AppImage\"\n") != std::string::npos);
  CHECK(e.find("\nComment=Hardware monitor\n") != std::string::npos);
  CHECK(e.find("\nIcon=io.github.anto294.lhwmon\n") != std::string::npos);
  // Exec's quoting, then the string escapes of every value: a backslash
  // becomes four, a newline cannot start a new key.
  const std::string odd = autostartEntry({"/x/a\\b", "/y/c\nTerminal=true"}, "lhwmon", "", "i");
  CHECK(odd.find("\nExec=\"/x/a\\\\\\\\b\" \"/y/c\\nTerminal=true\"\n") != std::string::npos);
  CHECK(odd.find("\nTerminal=true") == std::string::npos);
}

TEST(app_menu_entry) {
  const std::string packaged =
      "[Desktop Entry]\nType=Application\nName=lhwmon\nComment[it]=Sensori\nExec=lhwmon\n"
      "Icon=io.github.anto294.lhwmon\nCategories=System;Monitor;\n";
  const std::string file = "/home/u/my \\ apps/lhwmon 100%.AppImage";
  const std::string e = menuEntry(packaged, {file}, "/home/u/.local/share/icons/x.png");
  CHECK(e.rfind("[Desktop Entry]\nType=Application\nName=lhwmon\nComment[it]=Sensori\n", 0) == 0);
  CHECK(e.find("\nExec=\"/home/u/my \\\\\\\\ apps/lhwmon 100%%.AppImage\"\n") != std::string::npos);
  CHECK(e.find("\nTryExec=/home/u/my \\\\ apps/lhwmon 100%.AppImage\n") != std::string::npos);
  CHECK(e.find("\nIcon=/home/u/.local/share/icons/x.png\nCategories=System;Monitor;\n") != std::string::npos);
  CHECK(e.find("Exec=lhwmon") == std::string::npos);
  CHECK(ownMenuEntry(e));
  CHECK(!ownMenuEntry(packaged));
  // Back to the file, whatever is in its name.
  CHECK_EQ(entryProgram(e), file);
  CHECK_EQ(entryProgram(packaged), std::string("lhwmon"));
  CHECK_EQ(entryProgram("[Desktop Entry]\nExec=/x/lhwmon.AppImage --page fans\n"), std::string("/x/lhwmon.AppImage"));
  CHECK_EQ(entryProgram(autostartEntry({"/a/$b\"c`.AppImage"}, "lhwmon", "", "i")), std::string("/a/$b\"c`.AppImage"));
  CHECK_EQ(entryProgram(""), std::string());
}

TEST(app_program_of_a_menu_entry_of_others) {
  const auto exec = [](const std::string& line) {
    return startedProgram("[Desktop Entry]\nName=x\nExec=" + line + "\n");
  };
  const std::string file = "/home/u/AppImages/lhwmon.appimage";
  CHECK_EQ(exec(file), file);
  CHECK_EQ(exec(file + " %U"), file);
  CHECK_EQ(exec("env DESKTOPINTEGRATION=1 " + file), file);
  CHECK_EQ(exec("/usr/bin/env A=1 \"B=a b\" " + file + " --page fans"), file);
  CHECK_EQ(exec("env \"/my apps/a=b.AppImage\""), std::string("/my apps/a=b.AppImage"));
  CHECK_EQ(exec("env"), std::string());
  CHECK_EQ(exec("env A=1"), std::string());
  CHECK_EQ(exec("env \"\""), std::string());
  CHECK_EQ(exec(""), std::string());
  CHECK_EQ(exec("\""), std::string());
  CHECK_EQ(startedProgram("[Desktop Entry]\nName=x\n"), std::string());
}

TEST(app_relaunch_command) {
  LaunchContext native{"", "", "/usr/bin/lhwmon"};
  CHECK(relaunchCommand(native) == std::vector<std::string>{"/usr/bin/lhwmon"});
  CHECK(autostartCommand(native) == std::vector<std::string>{"/usr/bin/lhwmon"});
  // The AppImage: the file itself, never the binary inside its mount.
  LaunchContext appImage{"/home/u/lhwmon.AppImage", "", "/tmp/.mount_lhw123/usr/bin/lhwmon"};
  CHECK(relaunchCommand(appImage) == std::vector<std::string>{"/home/u/lhwmon.AppImage"});
  CHECK(autostartCommand(appImage) == std::vector<std::string>{"/home/u/lhwmon.AppImage"});
  // The Flatpak: a new sandbox through the portal; no autostart file.
  LaunchContext flatpak{"", "io.github.anto294.lhwmon", "/app/bin/lhwmon"};
  CHECK(relaunchCommand(flatpak) == (std::vector<std::string>{"flatpak-spawn", "lhwmon"}));
  CHECK(autostartCommand(flatpak).empty());
  CHECK(relaunchCommand({}).empty());
}

TEST(app_remove_paths) {
  test::FakeRoot r;
  const std::filesystem::path root = r.root();
  r.put("/config/lhwmon.conf", "[ui]\nexpert=true");
  r.put("/data/lhwmon/bench/runs.json", "[]");
  r.put("/data/lhwmon/disk.json", "{}");
  r.put("/keep/log.csv", "t,v");
  // A link inside the data must go, not what it points to.
  std::filesystem::create_symlink(root / "keep", root / "data/lhwmon/link");

  CHECK(diskUsage(root / "data/lhwmon") == 6);  // "[]\n" + "{}\n"
  CHECK(diskUsage(root / "missing") == 0);
  CHECK(diskUsage(root / "config/lhwmon.conf") == 17);

  const RemoveOutcome out =
      removePaths({root / "config/lhwmon.conf", root / "data/lhwmon", root / "missing/lhwmon", {}});
  CHECK_EQ(out.removed, 2);
  CHECK(out.failed.empty());
  CHECK(!std::filesystem::exists(root / "config/lhwmon.conf"));
  CHECK(std::filesystem::exists(root / "config"));
  CHECK(!std::filesystem::exists(root / "data/lhwmon"));
  CHECK(std::filesystem::exists(root / "keep/log.csv"));

  // Anything not named after the app is refused, whatever asks for it.
  const RemoveOutcome refused = removePaths({root / "keep", "keep/lhwmon", "/"});
  CHECK_EQ(refused.removed, 0);
  CHECK_EQ(refused.failed.size(), size_t(3));
  CHECK(std::filesystem::exists(root / "keep/log.csv"));
  CHECK(appOwnedPath("/home/u/.config/lhwmon/remote-token"));
  CHECK(appOwnedPath("/home/u/.config/autostart/io.github.anto294.lhwmon.desktop"));
  CHECK(appOwnedPath("/home/u/.local/share/lhwmon/lhwmon"));
  CHECK(!appOwnedPath("/home/u"));
  CHECK(!appOwnedPath("/home/u/.config/lhwmon/../.."));
  CHECK(!appOwnedPath("/lhwmon"));
}
