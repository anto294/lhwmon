// The copy of the settings: what goes in the file, what a restore puts back and
// leaves alone, and what a file written by somebody else cannot do.

#include <QAbstractButton>
#include <QApplication>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMessageBox>
#include <QTemporaryDir>
#include <QTimer>
#include <cstdlib>
#include <functional>

#include "AlertManager.h"
#include "Desktop.h"
#include "MainWindow.h"
#include "RemoteService.h"
#include "SettingsCopy.h"
#include "SettingsPage.h"
#include "SystemProfile.h"
#include "UiTestSupport.h"

namespace {

const QString kHere = QStringLiteral("Maker This-Board"), kOther = QStringLiteral("Maker Other-Board");

void set(const QString& key, const QVariant& value) { QSettings().setValue(key, value); }
std::string text(const QString& key) { return QSettings().value(key).toString().toStdString(); }
QByteArray bytes(const QString& key) { return QSettings().value(key).toByteArray(); }

QByteArray alerts(const QString& command) {
  Alert a;
  a.rule.channel = "cpu:load";
  a.rule.threshold = 90;
  a.command = command;
  return AlertManager::toJson({a});
}

// Everything on disk and read back, as after a restart.
void reload() {
  QSettings settings;
  settings.sync();
  CHECK(settings.status() == QSettings::NoError);
}

SettingsCopy read(const QByteArray& file) {
  QString error;
  const auto copy = SettingsCopy::fromFile(file, &error);
  CHECK(copy.has_value());
  CHECK(error.isEmpty());
  return copy.value_or(SettingsCopy());
}

// A copy with these settings, as JSON.
QByteArray fileWith(const QJsonObject& settings, int format = 1) {
  return QJsonDocument(QJsonObject{{QStringLiteral("lhwmon settings"), format},
                                   {QStringLiteral("version"), QStringLiteral("9.9.9")},
                                   {QStringLiteral("saved"), QStringLiteral("2026-12-27T10:00:00Z")},
                                   {QStringLiteral("computer"), kHere},
                                   {QStringLiteral("settings"), settings}})
      .toJson();
}

QJsonObject json(const QByteArray& value) { return {{QStringLiteral("json"), QJsonDocument::fromJson(value).array()}}; }

}  // namespace

TEST(copy_brings_every_kind_of_setting_back) {
  const QStringList groups{QStringLiteral("Sensors"), QStringLiteral("Tools, and more"), QStringLiteral("@Odd")};
  const QByteArray fans =
      R"({"channels":{"pwm1":{"config":{"mode":2,"points":[[40,20.5],[80,100]]}}},"profile":"app"})";
  const QByteArray watch = alerts(QStringLiteral("notify-send \"così\" 'è\\n' %1 @x"));
  set(QStringLiteral("ui/theme"), QStringLiteral("dark"));
  set(QStringLiteral("ui/expert"), true);
  set(QStringLiteral("ui/interval"), 2000);
  set(QStringLiteral("diskbench/fileBytes"), QVariant::fromValue(quint64{10000000000}));
  set(QStringLiteral("benchmark/seconds"), 0.2);
  set(QStringLiteral("ui/closedGroups"), groups);
  set(QStringLiteral("report/folder"), QStringLiteral("/home/somebody/à la carte"));
  set(QStringLiteral("monitortest/screen"), QStringLiteral("@ByteArray(no)"));
  set(QStringLiteral("fans/") + kHere, fans);
  set(QStringLiteral("alerts/") + kHere, watch);
  set(QStringLiteral("graphs/odd"), QByteArray("\x01\xff not JSON"));
  reload();
  const QByteArray file = SettingsCopy::now(kHere).toFile();

  QSettings().clear();
  set(QStringLiteral("ui/animations"), QStringLiteral("off"));  // chosen after the copy: goes back to the default
  const SettingsCopy copy = read(file);
  CHECK_EQ(copy.version.toStdString(), std::string(LHWMON_VERSION));
  CHECK(copy.saved.isValid() && std::abs(copy.saved.secsTo(QDateTime::currentDateTime())) < 60);
  CHECK(copy.restore());
  reload();
  CHECK_EQ(text(QStringLiteral("ui/theme")), std::string("dark"));
  CHECK(QSettings().value(QStringLiteral("ui/expert")).toBool());
  CHECK_EQ(QSettings().value(QStringLiteral("ui/interval")).toInt(), 2000);
  CHECK_EQ(QSettings().value(QStringLiteral("diskbench/fileBytes")).toULongLong(), 10000000000ULL);
  CHECK_NEAR(QSettings().value(QStringLiteral("benchmark/seconds")).toDouble(), 0.2, 1e-12);
  CHECK(QSettings().value(QStringLiteral("ui/closedGroups")).toStringList() == groups);
  CHECK_EQ(text(QStringLiteral("report/folder")), QStringLiteral("/home/somebody/à la carte").toStdString());
  CHECK_EQ(text(QStringLiteral("monitortest/screen")), std::string("@ByteArray(no)"));
  CHECK_EQ(bytes(QStringLiteral("fans/") + kHere).toStdString(), fans.toStdString());
  CHECK_EQ(bytes(QStringLiteral("alerts/") + kHere).toStdString(), watch.toStdString());
  CHECK(bytes(QStringLiteral("graphs/odd")) == QByteArray("\x01\xff not JSON"));
  CHECK(!QSettings().contains(QStringLiteral("ui/animations")));
  CHECK_EQ(SettingsCopy::now(kHere).values.size(), copy.values.size());
}

// What is kept for each computer follows the computer.
TEST(copy_of_another_computer_leaves_this_one_alone) {
  const QStringList groups{QStringLiteral("alerts/"), QStringLiteral("desktop/"), QStringLiteral("fans/"),
                           QStringLiteral("graphs/"), QStringLiteral("logging/"), QStringLiteral("sensors/")};
  for (const QString& group : groups) set(group + kOther, QByteArray("{\"of\":\"other\"}"));
  set(QStringLiteral("alerts/") + kOther, alerts({}));
  set(QStringLiteral("ui/theme"), QStringLiteral("light"));
  set(QStringLiteral("graphs/keep"), false);
  const SettingsCopy other = read(SettingsCopy::now(kOther).toFile());
  CHECK(other.knows(kOther));
  CHECK(!other.knows(kHere));

  QSettings().clear();
  for (const QString& group : groups) set(group + kHere, QByteArray("{\"of\":\"this\"}"));
  set(QStringLiteral("fans/") + kOther, QByteArray("{\"of\":\"before\"}"));
  set(QStringLiteral("ui/expert"), true);
  set(QStringLiteral("desktop/toldAboutTray"), true);
  CHECK(other.restore());
  reload();
  for (const QString& group : groups) CHECK_EQ(bytes(group + kHere).toStdString(), std::string("{\"of\":\"this\"}"));
  CHECK_EQ(bytes(QStringLiteral("fans/") + kOther).toStdString(), std::string("{\"of\":\"other\"}"));
  CHECK_EQ(text(QStringLiteral("ui/theme")), std::string("light"));
  CHECK_EQ(QSettings().value(QStringLiteral("graphs/keep"), true).toBool(), false);
  CHECK(!QSettings().contains(QStringLiteral("ui/expert")));
  CHECK(!QSettings().contains(QStringLiteral("desktop/toldAboutTray")));

  // One of this computer, from before it had any: they go.
  SettingsCopy early;
  early.machine = kHere;
  CHECK(early.restore());
  for (const QString& group : groups) CHECK(!QSettings().contains(group + kHere));
  CHECK(QSettings().contains(QStringLiteral("fans/") + kOther));
}

// Where to download from is never taken from a file, nor put in one.
TEST(copy_without_the_answer_about_updates) {
  const QByteArray known = R"({"version":"0.10.0"})";
  set(QStringLiteral("updates/latest"), known);
  set(QStringLiteral("updates/lastCheck"), 1234);
  set(QStringLiteral("updates/skipped"), QStringLiteral("0.9.9"));
  set(QStringLiteral("updates/auto"), false);
  const SettingsCopy copy = SettingsCopy::now(kHere);
  CHECK_EQ(copy.values.size(), 1);
  CHECK(copy.values.contains(QStringLiteral("updates/auto")));

  const SettingsCopy forged =
      read(fileWith({{QStringLiteral("updates/latest"), QJsonObject{{QStringLiteral("json"), QJsonObject{}}}},
                     {QStringLiteral("updates/lastCheck"), QStringLiteral("99999999999")},
                     {QStringLiteral("/updates/skipped"), QStringLiteral("1")},
                     {QStringLiteral("updates//skipped"), QStringLiteral("2")},
                     {QStringLiteral("updates/skipped/"), QStringLiteral("3")}}));
  CHECK(forged.values.isEmpty());
  CHECK(forged.restore());
  CHECK_EQ(bytes(QStringLiteral("updates/latest")).toStdString(), known.toStdString());
  CHECK_EQ(text(QStringLiteral("updates/skipped")), std::string("0.9.9"));
}

TEST(copy_never_holds_the_remote_token) {
  QFile token(RemoteService::tokenFile());
  QDir().mkpath(QFileInfo(token).absolutePath());
  CHECK(token.open(QIODevice::WriteOnly) && token.write("a-secret-of-this-computer") > 0);
  token.close();
  CHECK(!SettingsCopy::now(kHere).toFile().contains("a-secret-of-this-computer"));
  CHECK(token.remove());
}

// An alert can run a command: whatever way it is written in the file, the
// commands asked about are those that would run.
TEST(copy_shows_the_commands_it_would_run) {
  const QByteArray list = alerts(QStringLiteral(" touch /tmp/x "));
  const QString asText = QString::fromUtf8(list);
  const QList<QJsonValue> ways{json(list), asText, QJsonArray{asText},
                               QJsonObject{{QStringLiteral("base64"), QString::fromLatin1(list.toBase64())}}};
  int shown = 0;
  for (const QJsonValue& way : ways) {
    QSettings().clear();
    SettingsCopy copy = read(fileWith({{QStringLiteral("alerts/") + kHere, way}}));
    const QStringList commands = copy.commands();
    CHECK(copy.restore());
    reload();
    QStringList runs;
    for (const Alert& a : AlertManager::fromJson(bytes(QStringLiteral("alerts/") + kHere))) runs << a.command.trimmed();
    CHECK(commands == runs);
    shown += static_cast<int>(commands.size());

    copy.dropCommands();
    CHECK(copy.commands().isEmpty());
    CHECK(copy.restore());
    reload();
    const auto kept = AlertManager::fromJson(bytes(QStringLiteral("alerts/") + kHere));
    CHECK_EQ(kept.size(), runs.size());
    for (const Alert& a : kept) CHECK(a.command.isEmpty() && a.rule.threshold == 90);
  }
  CHECK(shown >= 3);
  // Another way to write the name: QSettings would read it as the same one.
  const SettingsCopy names = read(fileWith({{QStringLiteral("//alerts/") + kHere, json(list)},
                                            {QStringLiteral("alerts//") + kHere, json(list)},
                                            {QString(), json(list)}}));
  CHECK(names.values.isEmpty());
}

TEST(copy_that_is_none) {
  const QByteArray good = SettingsCopy::now(kHere).toFile();
  for (const QByteArray& file : {QByteArray(), QByteArray("[1, 2]"), QByteArray("{}"), QByteArray("[General]\nx=1\n"),
                                 good.left(good.size() / 2), fileWith({}, 0), fileWith({}, -1),
                                 QByteArray("{\"lhwmon settings\": 1, \"settings\": []}")}) {
    QString error;
    CHECK(!SettingsCopy::fromFile(file, &error).has_value());
    CHECK(!error.isEmpty());
  }
  QString error;
  CHECK(!SettingsCopy::fromFile(fileWith({}, 2), &error).has_value());
  CHECK(error.contains(QStringLiteral("9.9.9")));  // which lhwmon reads it
}

namespace {

struct Asked {
  QString text, details;
  QStringList buttons;
};
// Runs `act` and answers what it asks with the button called `answer`.
Asked asked(const std::function<void()>& act, const QString& answer) {
  Asked a;
  QTimer::singleShot(0, qApp, [&] {
    auto* box = qobject_cast<QMessageBox*>(QApplication::activeModalWidget());
    CHECK(box != nullptr);
    if (!box) return;
    a.text = box->text() + QLatin1Char('\n') + box->informativeText();
    // Its tags are to be followed, not read.
    CHECK_EQ(a.text.contains(QStringLiteral("<br>")) || a.text.contains(QStringLiteral("<p>")),
             box->textFormat() == Qt::RichText);
    a.details = box->detailedText();
    QAbstractButton* chosen = nullptr;
    for (QAbstractButton* b : box->buttons()) {
      a.buttons << b->text();
      if (b->text() == answer) chosen = b;
    }
    if (chosen)
      chosen->click();
    else
      box->reject();
  });
  act();
  return a;
}

}  // namespace

TEST(settings_page_saves_and_restores_a_copy) {
  test::Machine m;
  const SystemProfile profile = SystemProfile::read(m.fs, lhw::IdDatabase(), lhw::IdDatabase());
  const QString here = profile.machineKey();
  set(QStringLiteral("alerts/") + here,
      alerts(QStringLiteral("echo <b>hot</b>\n") + QChar(0x202e) + QStringLiteral("x")));
  MainWindow w(profile, std::make_unique<Sampler>(m.fs, m.chips));
  auto* page = w.findChild<SettingsPage*>();
  CHECK(page != nullptr);
  int restarts = 0;
  QObject::connect(page, &SettingsPage::restartRequested, page, [&] { restarts++; });
  // The window would end the application.
  QObject::disconnect(page, &SettingsPage::restartRequested, w.findChild<DesktopManager*>(), nullptr);

  const QTemporaryDir folder;
  const QString file = folder.filePath(QStringLiteral("copy.json"));
  page->saveCopy(file);
  CHECK(QFileInfo(file).permissions().testFlag(QFile::ReadUser));
  CHECK(!(QFileInfo(file).permissions() & (QFile::ReadGroup | QFile::ReadOther)));
  Asked a = asked([&] { page->saveCopy(folder.filePath(QStringLiteral("none/copy.json"))); }, QString());
  CHECK(a.text.contains(QStringLiteral("none/copy.json")));

  // Its command is written out: as text, with what would not show.
  a = asked([&] { page->restoreCopy(file); }, QStringLiteral("Cancel"));
  CHECK(a.text.contains(QStringLiteral("echo &lt;b&gt;hot&lt;/b&gt; ⏎ \\u202ex")));
  CHECK_EQ(a.buttons.size(), 3);
  CHECK(a.details.isEmpty());
  CHECK_EQ(restarts, 0);
  asked([&] { page->restoreCopy(file); }, QStringLiteral("Restore without the commands"));
  CHECK_EQ(restarts, 1);
  CHECK(app::restartRequested());

  // One without: there is nothing to choose.
  set(QStringLiteral("alerts/") + here, alerts({}));
  page->saveCopy(file);
  a = asked([&] { page->restoreCopy(file); }, QStringLiteral("Restore and restart"));
  CHECK_EQ(a.buttons.size(), 2);
  CHECK_EQ(restarts, 2);

  // A very long one, whole in the details.
  set(QStringLiteral("alerts/") + here, alerts(QString(1000, QLatin1Char('a')) + QStringLiteral(" the end")));
  page->saveCopy(file);
  a = asked([&] { page->restoreCopy(file); }, QStringLiteral("Cancel"));
  CHECK(!a.text.contains(QStringLiteral("the end")));
  CHECK(a.details.contains(QStringLiteral("the end")));

  // Of another computer; no copy at all; no file.
  QFile out(file);
  CHECK(out.open(QIODevice::WriteOnly));
  SettingsCopy other = SettingsCopy::now(kOther);
  other.values.clear();
  out.write(other.toFile());
  out.close();
  a = asked([&] { page->restoreCopy(file); }, QStringLiteral("Cancel"));
  CHECK(a.text.contains(kOther));
  CHECK(out.open(QIODevice::WriteOnly) && out.write("nothing of the kind") > 0);
  out.close();
  a = asked([&] { page->restoreCopy(file); }, QString());
  CHECK_EQ(a.buttons.size(), 1);
  a = asked([&] { page->restoreCopy(folder.filePath(QStringLiteral("gone.json"))); }, QString());
  CHECK(a.text.contains(QStringLiteral("gone.json")));
  CHECK_EQ(restarts, 2);
}
