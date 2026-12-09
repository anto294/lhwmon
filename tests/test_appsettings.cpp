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
  r.put("/data/bench/runs.json", "[]");
  r.put("/data/disk.json", "{}");
  r.put("/keep/log.csv", "t,v");
  // A link inside the data must go, not what it points to.
  std::filesystem::create_symlink(root / "keep", root / "data/link");

  CHECK(diskUsage(root / "data") == 6);  // "[]\n" + "{}\n"
  CHECK(diskUsage(root / "missing") == 0);
  CHECK(diskUsage(root / "config/lhwmon.conf") == 17);

  const RemoveOutcome out = removePaths({root / "config/lhwmon.conf", root / "data", root / "missing", {}});
  CHECK_EQ(out.removed, 2);
  CHECK(out.failed.empty());
  CHECK(!std::filesystem::exists(root / "config/lhwmon.conf"));
  CHECK(std::filesystem::exists(root / "config"));
  CHECK(!std::filesystem::exists(root / "data"));
  CHECK(std::filesystem::exists(root / "keep/log.csv"));
}
