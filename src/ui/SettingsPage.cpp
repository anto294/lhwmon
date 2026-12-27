#include "SettingsPage.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDateTime>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLocale>
#include <QMessageBox>
#include <QPushButton>
#include <QSaveFile>
#include <QSettings>
#include <QShowEvent>
#include <QSignalBlocker>
#include <QStandardPaths>
#include <QUrl>
#include <QVBoxLayout>
#include <functional>
#include <utility>

#include "AppControl.h"
#include "Format.h"
#include "HistoryKeeper.h"
#include "Motion.h"
#include "SensorLogger.h"
#include "SensorPrefs.h"
#include "SettingsCopy.h"
#include "Theme.h"
#include "UpdateChecker.h"
#include "Widgets.h"

namespace {

QLabel* faintLabel(const QString& text = {}) {
  auto* l = new QLabel(text);
  l->setWordWrap(true);
  l->setStyleSheet(QStringLiteral("color: %1;").arg(theme::colors().faint.name()));
  return l;
}

QGridLayout* formGrid() {
  auto* g = new QGridLayout;
  g->setContentsMargins(0, 0, 0, 0);
  g->setHorizontalSpacing(12);
  g->setVerticalSpacing(10);
  g->setColumnStretch(1, 1);
  return g;
}

QLabel* fieldLabel(const QString& text) {
  auto* l = new QLabel(text);
  l->setStyleSheet(QStringLiteral("color: %1;").arg(theme::colors().muted.name()));
  return l;
}

// "~/.config/lhwmon/lhwmon.conf"
QString home(const QString& path) {
  const QString h = QDir::homePath();
  return path.startsWith(h + QLatin1Char('/')) ? QStringLiteral("~") + path.mid(h.size()) : path;
}

void openFolder(const QString& path) {
  const QFileInfo info(path);
  QString folder = info.isDir() ? path : info.absolutePath();
  QDir().mkpath(folder);
  QDesktopServices::openUrl(QUrl::fromLocalFile(folder));
}

// A command to be judged by reading it: what would not show, or would change the
// order of the rest, is written out. A long word can be broken.
QString plain(const QString& command) {
  QString out;
  int word = 0;
  for (const char32_t c : command.toStdU32String()) {
    const QChar::Category kind = QChar::category(c);
    word = QChar::isSpace(c) ? 0 : word + 1;
    if (c == U'\n')
      out += QStringLiteral(" ⏎ ");
    else if (kind == QChar::Other_Control || kind == QChar::Other_Format || kind == QChar::Separator_Line ||
             kind == QChar::Separator_Paragraph)
      out += QStringLiteral("\\u%1").arg(static_cast<uint>(c), 4, 16, QLatin1Char('0'));
    else
      out += QChar::fromUcs4(c);
    if (word > 0 && word % 30 == 0) out += QChar(0x200b);
  }
  return out;
}

}  // namespace

SettingsPage::SettingsPage(SensorPrefs* prefs, SensorLogger* logger, HistoryKeeper* history, UpdateChecker* updates,
                           QString machineKey, QWidget* parent)
    : QWidget(parent), prefs_(prefs), logger_(logger), history_(history), machineKey_(std::move(machineKey)) {
  const auto& c = theme::colors();
  auto* all = new QVBoxLayout(this);
  all->setContentsMargins(0, 0, 0, 0);
  auto* left = new QVBoxLayout;
  left->setSpacing(16);
  auto* right = new QVBoxLayout;
  right->setSpacing(16);

  // Appearance.
  auto* lookCard = new SectionCard(QStringLiteral("contrast"), tr("Appearance"));
  auto* lg = formGrid();
  int row = 0;
  theme_ = new QComboBox;
  theme_->addItem(tr("Follow the desktop"), static_cast<int>(lhw::ThemeChoice::System));
  theme_->addItem(tr("Light"), static_cast<int>(lhw::ThemeChoice::Light));
  theme_->addItem(tr("Dark"), static_cast<int>(lhw::ThemeChoice::Dark));
  theme_->setToolTip(tr("Following the desktop, lhwmon turns light or dark when the desktop does"));
  lg->addWidget(fieldLabel(tr("Theme")), row, 0);
  lg->addWidget(theme_, row++, 1);
  contrast_ = new QComboBox;
  contrast_->addItem(tr("Follow the desktop"), static_cast<int>(lhw::ContrastChoice::System));
  contrast_->addItem(tr("Normal"), static_cast<int>(lhw::ContrastChoice::Normal));
  contrast_->addItem(tr("High"), static_cast<int>(lhw::ContrastChoice::High));
  contrast_->setCurrentIndex(contrast_->findData(static_cast<int>(theme::contrastChoice())));
  contrast_->setToolTip(
      tr("High: sharper text and edges on plain backgrounds, in the light theme and in the dark one"));
  connect(contrast_, &QComboBox::activated, this,
          [this] { theme::setContrastChoice(static_cast<lhw::ContrastChoice>(contrast_->currentData().toInt())); });
  lg->addWidget(fieldLabel(tr("Contrast")), row, 0);
  lg->addWidget(contrast_, row++, 1);
  motion_ = new QComboBox;
  motion_->addItem(tr("Follow the desktop"), static_cast<int>(motion::Choice::System));
  motion_->addItem(tr("On"), static_cast<int>(motion::Choice::On));
  motion_->addItem(tr("Off"), static_cast<int>(motion::Choice::Off));
  motion_->setCurrentIndex(motion_->findData(static_cast<int>(motion::choice())));
  motion_->setToolTip(tr("Things move only in the window in use, and never during a test or a benchmark"));
  connect(motion_, &QComboBox::activated, this,
          [this] { motion::setChoice(static_cast<motion::Choice>(motion_->currentData().toInt())); });
  lg->addWidget(fieldLabel(tr("Animations")), row, 0);
  lg->addWidget(motion_, row++, 1);
  mode_ = new QComboBox;
  mode_->addItem(tr("Basic: the essentials"));
  mode_->addItem(tr("Expert: everything"));
  lg->addWidget(fieldLabel(tr("Mode")), row, 0);
  lg->addWidget(mode_, row++, 1);
  language_ = new QComboBox;
  language_->addItem(tr("The desktop's"), static_cast<int>(lhw::UiLanguage::System));
  language_->addItem(QStringLiteral("English"), static_cast<int>(lhw::UiLanguage::English));
  language_->addItem(QStringLiteral("Italiano"), static_cast<int>(lhw::UiLanguage::Italian));
  lg->addWidget(fieldLabel(tr("Language")), row, 0);
  lg->addWidget(language_, row++, 1);
  // Shown while the chosen language differs from the running one.
  languageNote_ = new QWidget;
  auto* noteRow = new QHBoxLayout(languageNote_);
  noteRow->setContentsMargins(0, 0, 0, 0);
  noteRow->addWidget(faintLabel(tr("The new language applies when lhwmon starts again.")), 1);
  restart_ = new QPushButton(tr("Restart now"));
  restart_->setCursor(Qt::PointingHandCursor);
  noteRow->addWidget(restart_);
  lg->addWidget(languageNote_, row++, 0, 1, 2);
  unit_ = new QComboBox;
  unit_->addItem(tr("Celsius (°C)"), static_cast<int>(lhw::TemperatureUnit::Celsius));
  unit_->addItem(tr("Fahrenheit (°F)"), static_cast<int>(lhw::TemperatureUnit::Fahrenheit));
  lg->addWidget(fieldLabel(tr("Temperatures")), row, 0);
  lg->addWidget(unit_, row++, 1);
  lookCard->body()->addLayout(lg);
  lookCard->body()->addWidget(faintLabel(tr("The mode is also at the bottom of the sidebar.")));
  left->addWidget(lookCard);

  // Readings.
  auto* readCard = new SectionCard(QStringLiteral("clock"), tr("Readings"));
  auto* rg = formGrid();
  interval_ = new QComboBox;
  for (const int ms : lhw::refreshIntervals()) {
    interval_->addItem(ms == 1000 ? tr("Every second") : tr("Every %1 s").arg(QLocale().toString(ms / 1000.0, 'g', 3)),
                       ms);
  }
  rg->addWidget(fieldLabel(tr("Refresh")), 0, 0);
  rg->addWidget(interval_, 0, 1);
  readCard->body()->addLayout(rg);
  readCard->body()->addWidget(
      faintLabel(tr("Values, graphs, alerts and the tray follow this beat. More often costs a little more "
                    "processor time, and shortens the part of the graphs that shows every single reading, as a rule "
                    "the last hour. --interval on the command line overrides it for one run.")));
  keep_ = new WrapCheckBox(tr("Keep the readings of the last seven days for the graphs"));
  keep_->setChecked(HistoryKeeper::keeping());
  connect(keep_, &QCheckBox::toggled, this, &SettingsPage::keepHistory);
  readCard->body()->addWidget(keep_);
  readCard->body()->addWidget(
      faintLabel(tr("On this computer alone: the lowest, the mean and the highest of every minute, about 10 MB in "
                    "all. Without them the graphs begin again each time lhwmon is started.")));
  left->addWidget(readCard);

  // Start.
  auto* startCard = new SectionCard(QStringLiteral("power"), tr("Start"));
  autostart_ = new WrapCheckBox(tr("Start lhwmon when I log in"));
  startCard->body()->addWidget(autostart_);
  inMenu_ = new WrapCheckBox(tr("Show lhwmon in the applications menu"));
  startCard->body()->addWidget(inMenu_);
  autostartNote_ = faintLabel();
  startCard->body()->addWidget(autostartNote_);
  startCard->body()->addWidget(
      faintLabel(tr("Whether it starts in the tray, without the window, is set with the tray.")));
  left->addWidget(startCard);

  // Updates.
  auto* updateCard = new SectionCard(QStringLiteral("bell"), tr("Updates"));
  auto* daily = new WrapCheckBox(tr("Check for a new version once a day"));
  daily->setChecked(updates->automatic());
  connect(daily, &QCheckBox::toggled, updates, &UpdateChecker::setAutomatic);
  updateCard->body()->addWidget(daily);
  updateCard->body()->addWidget(
      faintLabel(tr("lhwmon asks GitHub for the latest release and sends nothing about this computer. When there is "
                    "one, the bell at the bottom of the sidebar lights up; nothing is installed unless you ask.")));
  left->addWidget(updateCard);
  left->addStretch(1);

  // Data.
  auto* dataCard = new SectionCard(QStringLiteral("layers"), tr("Data"));
  dataCard_ = dataCard;
  auto* dg = formGrid();
  row = 0;
  const auto pathRow = [&](const QString& name, QLabel*& value, const std::function<QString()>& path) {
    value = new QLabel;
    value->setWordWrap(true);
    value->setTextInteractionFlags(Qt::TextSelectableByMouse);
    auto* open = new QPushButton(tr("Open"));
    open->setCursor(Qt::PointingHandCursor);
    connect(open, &QPushButton::clicked, this, [path] { openFolder(path()); });
    dg->addWidget(fieldLabel(name), row, 0);
    dg->addWidget(value, row, 1);
    dg->addWidget(open, row++, 2);
  };
  pathRow(tr("Settings"), settingsPath_, [] { return app::settingsFile(); });
  pathRow(tr("Saved results"), resultsPath_, [] { return app::resultsFolder(); });
  pathRow(tr("Recordings"), logsPath_, [this] { return logger_->settings().directory; });
  pathRow(tr("History of the graphs"), historyPath_, [] { return app::historyFolder(); });
  dataCard->body()->addLayout(dg);
  dataCard->body()->addWidget(faintLabel(
      tr("Settings hold everything chosen in lhwmon, per machine where it matters: sensor names and corrections, "
         "graphs, alerts, recording, tray and panel, fan profiles. Saved results are the benchmark and disk "
         "benchmark runs.")));
  right->addWidget(dataCard);

  // A copy of the settings.
  auto* copyCard = new SectionCard(QStringLiteral("save"), tr("Copy of the settings"));
  copyCard->body()->addWidget(faintLabel(
      tr("Everything chosen in lhwmon in one file, sensor names, graphs, alerts and fan profiles included: to take "
         "it up again after a reinstallation, or to go back to it. The saved results, the history of the graphs and "
         "the remote monitoring token stay out of it.")));
  auto* saveButton = new QPushButton(tr("Save a copy…"));
  saveButton->setCursor(Qt::PointingHandCursor);
  auto* restoreButton = new QPushButton(tr("Restore a copy…"));
  restoreButton->setCursor(Qt::PointingHandCursor);
  auto* copyRow = new QHBoxLayout;
  copyRow->addWidget(saveButton);
  copyRow->addWidget(restoreButton);
  copyRow->addStretch(1);
  copyCard->body()->addLayout(copyRow);
  copyNote_ = faintLabel();
  copyNote_->setTextFormat(Qt::PlainText);
  copyNote_->hide();
  copyCard->body()->addWidget(copyNote_);
  right->addWidget(copyCard);
  const auto documents = [] {
    return app::startFolder(QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation));
  };
  connect(saveButton, &QPushButton::clicked, this, [this, documents] {
    const QString name = QStringLiteral("lhwmon-settings-%1.json")
                             .arg(QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd-HHmm")));
    QString file = QFileDialog::getSaveFileName(this, tr("Save a copy of the settings"),
                                                QDir(documents()).filePath(name), tr("JSON files (*.json)"));
    if (file.isEmpty()) return;
    if (QFileInfo(file).suffix().isEmpty()) file += QStringLiteral(".json");
    saveCopy(file);
  });
  connect(restoreButton, &QPushButton::clicked, this, [this, documents] {
    const QString file = QFileDialog::getOpenFileName(this, tr("Restore a copy of the settings"), documents(),
                                                      tr("JSON files (*.json)"));
    if (!file.isEmpty()) restoreCopy(file);
  });

  // Reset.
  auto* resetCard = new SectionCard(QStringLiteral("reset"), tr("Reset app"));
  resetCard->body()->addWidget(faintLabel(
      tr("Puts lhwmon back as it was on its first start: theme, mode, language, sensor names and corrections, "
         "graphs and their history, alerts, recording, tray and panel, fan profiles and the choices of every test. "
         "Fans go back to how the firmware runs them. Recorded files are never touched.")));
  resetResults_ = new WrapCheckBox(tr("Also delete the saved benchmark and disk benchmark results"));
  resetToken_ = new WrapCheckBox(tr("Also delete the remote monitoring token"));
  resetToken_->setToolTip(tr("Prometheus and anything else reading lhwmon --serve will need the new one"));
  resetCard->body()->addWidget(resetResults_);
  resetCard->body()->addWidget(resetToken_);
  auto* resetButton = new QPushButton(tr("Reset and restart…"));
  resetButton->setCursor(Qt::PointingHandCursor);
  resetButton->setStyleSheet(
      QStringLiteral("QPushButton { color: %1; border-color: %1; font-weight: 600; }").arg(c.danger.name()));
  auto* resetRow = new QHBoxLayout;
  resetRow->addWidget(resetButton);
  resetRow->addStretch(1);
  resetCard->body()->addLayout(resetRow);
  right->addWidget(resetCard);
  right->addStretch(1);

  auto* leftBox = new QWidget;
  leftBox->setLayout(left);
  left->setContentsMargins(0, 0, 0, 0);
  auto* rightBox = new QWidget;
  rightBox->setLayout(right);
  right->setContentsMargins(0, 0, 0, 0);
  // Side by side, or one below the other in a narrow window.
  auto* columns = new ResponsiveGrid(400, 2);
  columns->addWidget(leftBox);
  columns->addWidget(rightBox);
  all->addWidget(columns);

  // Current values, then follow changes made elsewhere (the sidebar).
  const auto syncTheme = [this] { theme_->setCurrentIndex(theme_->findData(static_cast<int>(theme::choice()))); };
  syncTheme();
  connect(theme::notifier(), &theme::Notifier::choiceChanged, this, syncTheme);
  connect(theme_, qOverload<int>(&QComboBox::activated), this,
          [this] { theme::setChoice(static_cast<lhw::ThemeChoice>(theme_->currentData().toInt())); });

  connect(mode_, qOverload<int>(&QComboBox::activated), this, [this](int i) { emit expertRequested(i == 1); });

  language_->setCurrentIndex(language_->findData(static_cast<int>(app::language())));
  connect(language_, qOverload<int>(&QComboBox::activated), this, [this] {
    app::setLanguage(static_cast<lhw::UiLanguage>(language_->currentData().toInt()));
    updateLanguageNote();
  });
  connect(restart_, &QPushButton::clicked, this, [this] {
    app::requestRestart();
    emit restartRequested();
  });
  updateLanguageNote();

  const auto syncUnit = [this] {
    unit_->setCurrentIndex(unit_->findData(static_cast<int>(prefs_->temperatureUnit())));
  };
  syncUnit();
  connect(prefs_, &SensorPrefs::temperatureUnitChanged, this, syncUnit);
  connect(unit_, qOverload<int>(&QComboBox::activated), this,
          [this] { prefs_->setTemperatureUnit(static_cast<lhw::TemperatureUnit>(unit_->currentData().toInt())); });

  interval_->setCurrentIndex(interval_->findData(app::refreshInterval()));
  connect(interval_, qOverload<int>(&QComboBox::activated), this, [this] {
    const int ms = interval_->currentData().toInt();
    app::setRefreshInterval(ms);
    emit intervalChanged(ms);
  });

  if (app::autostartAvailable()) {
    autostart_->setChecked(app::autostartEnabled());
    autostartNote_->setVisible(false);
    if (!app::launchContext().appImage.empty()) {
      autostartNote_->setText(
          tr("Both start this AppImage. If you move or rename the file, start it once by hand: they follow it."));
      autostartNote_->setVisible(true);
    }
  } else {
    autostart_->setEnabled(false);
    autostartNote_->setText(tr("In the Flatpak, add lhwmon to the apps started at login in your desktop's settings."));
  }
  connect(autostart_, &QCheckBox::toggled, this, [this](bool on) {
    QString error;
    if (!app::setAutostart(on, &error)) {
      QMessageBox::warning(this, tr("Start at login"), error);
      const QSignalBlocker block(autostart_);
      autostart_->setChecked(app::autostartEnabled());
    }
  });
  // Only an AppImage needs it: the packages have theirs.
  inMenu_->setVisible(app::menuEntryAvailable());
  inMenu_->setChecked(app::menuEntryEnabled());
  connect(inMenu_, &QCheckBox::toggled, this, [this](bool on) {
    QString error;
    if (!app::setMenuEntry(on, &error)) {
      QMessageBox::warning(this, tr("Applications menu"), error);
      const QSignalBlocker block(inMenu_);
      inMenu_->setChecked(app::menuEntryEnabled());
    }
  });
  connect(resetButton, &QPushButton::clicked, this, &SettingsPage::confirmReset);
  updateData();
}

void SettingsPage::setExpert(bool expert) {
  expert_ = expert;
  mode_->setCurrentIndex(expert ? 1 : 0);
  dataCard_->setVisible(expert);
}

void SettingsPage::showEvent(QShowEvent* e) {
  QWidget::showEvent(e);
  updateData();
}

void SettingsPage::updateLanguageNote() {
  const bool changed = app::language() != app::startedLanguage();
  languageNote_->setVisible(changed);
}

void SettingsPage::updateData() {
  settingsPath_->setText(home(app::settingsFile()));
  const quint64 results = lhw::diskUsage(app::resultsFolder().toStdString());
  resultsPath_->setText(results > 0 ? QStringLiteral("%1  ·  %2").arg(home(app::resultsFolder()), fmt::bytes(results))
                                    : home(app::resultsFolder()));
  logsPath_->setText(home(logger_->settings().directory));
  const quint64 history = lhw::diskUsage(app::historyFolder().toStdString());
  historyPath_->setText(history > 0 ? QStringLiteral("%1  ·  %2").arg(home(app::historyFolder()), fmt::bytes(history))
                                    : home(app::historyFolder()));
}

void SettingsPage::keepHistory(bool on) {
  if (!on && lhw::diskUsage(app::historyFolder().toStdString()) > 0) {
    QMessageBox box(QMessageBox::Question, tr("History of the graphs"), tr("Delete the readings kept so far?"),
                    QMessageBox::Cancel, this);
    box.setInformativeText(tr("The graphs will go back to when lhwmon was started, no further."));
    auto* ok = box.addButton(tr("Delete"), QMessageBox::DestructiveRole);
    box.setDefaultButton(QMessageBox::Cancel);
    box.exec();
    if (box.clickedButton() != ok) {
      const QSignalBlocker block(keep_);
      keep_->setChecked(true);
      return;
    }
  }
  history_->setKeeping(on);
  updateData();
}

void SettingsPage::saveCopy(const QString& file) {
  const QByteArray copy = SettingsCopy::now(machineKey_).toFile();
  QSaveFile out(file);
  bool ok = out.open(QIODevice::WriteOnly);
  // For the user's eyes, like the settings: a command of an alert can hold a password.
  if (ok) out.setPermissions(QFile::ReadOwner | QFile::WriteOwner);
  ok = ok && out.write(copy) == copy.size() && out.commit();
  if (!ok) {
    QMessageBox::warning(this, tr("Save a copy of the settings"),
                         tr("Could not save %1: %2").arg(file, out.errorString()));
    return;
  }
  copyNote_->setText(tr("Saved as %1.").arg(home(file)));
  copyNote_->show();
}

void SettingsPage::restoreCopy(const QString& file) {
  constexpr qint64 kLargest = qint64{16} * 1024 * 1024;  // hundreds of times what they take
  QString error;
  std::optional<SettingsCopy> copy;
  QFile in(file);
  if (!in.open(QIODevice::ReadOnly))
    error = tr("Could not read %1: %2").arg(file, in.errorString());
  else
    copy = SettingsCopy::fromFile(in.read(kLargest), &error);
  if (copy && !QSettings().isWritable()) {
    error = tr("The current settings cannot be changed: %1 is not writable.").arg(app::settingsFile());
    copy.reset();
  }
  if (!copy) {
    QMessageBox::warning(this, tr("Restore a copy of the settings"), error);
    return;
  }

  QMessageBox box(QMessageBox::Question, tr("Restore these settings?"),
                  tr("lhwmon closes, replaces the current settings with those of the copy and starts again."),
                  QMessageBox::Cancel, this);
  box.setTextFormat(Qt::RichText);
  const QString when = QLocale().toString(copy->saved.toLocalTime(), QLocale::ShortFormat).toHtmlEscaped(),
                version = copy->version.toHtmlEscaped();
  QStringList about;
  about << (copy->machine == machineKey_ ? tr("Saved on this computer on %1, by lhwmon %2.").arg(when, version)
                                         : tr("Saved on another computer, %3, on %1 by lhwmon %2.")
                                               .arg(when, version, copy->machine.toHtmlEscaped()));
  if (!copy->knows(machineKey_))
    about << tr(
        "Sensor names, graphs, alerts, recording, tray, panel and fan profiles are kept for each computer: "
        "those of the copy wait for theirs, and this one keeps its own.");
  about << tr("To be able to go back, save a copy of the current settings first.");
  const QStringList commands = copy->commands();
  if (!commands.isEmpty()) {
    constexpr int kShown = 5, kLong = 200;
    QStringList lines, whole;
    bool all = commands.size() <= kShown;
    for (const QString& command : commands) {
      const QString text = plain(command);
      whole << text;
      if (whole.size() > kShown) continue;
      all = all && text.size() <= kLong;
      lines << QStringLiteral("• <code>%1</code>")
                   .arg((text.size() > kLong ? text.left(kLong) + QChar(0x2026) : text).toHtmlEscaped());
    }
    about << QStringLiteral("<b>%1</b>")
                     .arg(tr("Its alerts run these commands, with your rights. Keep them only if you know them:")) +
                 QStringLiteral("<br>") + lines.join(QStringLiteral("<br>"));
    if (!all) {
      about << tr("The details have them in full.");
      box.setDetailedText(whole.join(QStringLiteral("\n\n")));
    }
  }
  box.setInformativeText(QStringLiteral("<p>") + about.join(QStringLiteral("</p><p>")) + QStringLiteral("</p>"));
  auto* without =
      commands.isEmpty() ? nullptr : box.addButton(tr("Restore without the commands"), QMessageBox::AcceptRole);
  auto* ok = box.addButton(commands.isEmpty() ? tr("Restore and restart") : tr("Restore with the commands"),
                           QMessageBox::AcceptRole);
  box.setDefaultButton(QMessageBox::Cancel);
  box.exec();
  if (without && box.clickedButton() == without)
    copy->dropCommands();
  else if (box.clickedButton() != ok)
    return;
  app::requestRestore(*copy);
  emit restartRequested();
}

void SettingsPage::confirmReset() {
  app::ResetOptions options;
  options.results = resetResults_->isChecked();
  options.token = resetToken_->isChecked();
  QStringList removed;
  for (const QString& p : app::resetPaths(options)) removed << QStringLiteral("• ") + home(p);
  QMessageBox box(QMessageBox::Warning, tr("Reset lhwmon?"),
                  tr("lhwmon closes, removes what it stored and starts again as on its first start."),
                  QMessageBox::Cancel, this);
  box.setInformativeText(tr("Removed:") + QLatin1Char('\n') + removed.join(QLatin1Char('\n')) + QStringLiteral("\n\n") +
                         tr("To be able to go back, save a copy of the current settings first."));
  box.setTextFormat(Qt::PlainText);
  auto* ok = box.addButton(tr("Reset and restart"), QMessageBox::DestructiveRole);
  box.setDefaultButton(QMessageBox::Cancel);
  box.exec();
  if (box.clickedButton() != ok) return;
  app::requestReset(options);
  emit restartRequested();
}
