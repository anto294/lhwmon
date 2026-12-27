#include "DiskBenchmarkPage.h"

#include <unistd.h>

#include <QCheckBox>
#include <QComboBox>
#include <QDateTime>
#include <QDir>
#include <QDoubleSpinBox>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFont>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QHash>
#include <QHeaderView>
#include <QLabel>
#include <QLocale>
#include <QMessageBox>
#include <QProgressBar>
#include <QPushButton>
#include <QSaveFile>
#include <QSettings>
#include <QSignalBlocker>
#include <QStandardPaths>
#include <QTimer>
#include <QTreeWidget>
#include <QVBoxLayout>
#include <algorithm>
#include <cmath>

#include "Format.h"
#include "Icons.h"
#include "Privileged.h"
#include "Privileges.h"
#include "StoragePage.h"
#include "Theme.h"

namespace {

QLabel* label(const QString& text, const QColor& color, bool wrap = true) {
  auto* l = new QLabel(text);
  l->setWordWrap(wrap);
  l->setStyleSheet(QStringLiteral("color: %1;").arg(color.name()));
  return l;
}

QString q(const std::string& s) { return QString::fromStdString(s); }

bool isAccess(const QString& id) { return id == QLatin1String("read.access"); }

// The three kinds the Expert boxes choose, and the tests of each.
const char* const kKindKeys[] = {"sequential", "random", "access"};
int kindOf(const lhw::DiskTestSpec& s) {
  if (s.sequential) return 0;
  return s.block == 0 ? 2 : 1;
}

constexpr int kTitleRole = Qt::UserRole + 1;  // of the drives: their name, plugged in or not
constexpr uint64_t kGiB = uint64_t{1} << 30U;
const uint64_t kFileSizes[] = {kGiB / 4, kGiB, 4 * kGiB, 16 * kGiB};

}  // namespace

DiskBenchmarkPage::DiskBenchmarkPage(const SystemProfile& profile, Privileges* privileges, QWidget* parent)
    : TabbedPage(parent), profile_(profile), privileges_(privileges) {
  loadRuns();
  addTab(QStringLiteral("run"), tr("Run"), buildRun());
  timer_ = new QTimer(this);
  timer_->setInterval(200);
  connect(timer_, &QTimer::timeout, this, &DiskBenchmarkPage::tick);
  if (privileges_)
    connect(privileges_, &Privileges::stateChanged, this, [this] {
      updateAccess();
      updateControls();
    });
  driveChanged();
}

DiskBenchmarkPage::~DiskBenchmarkPage() { runner_.cancel(); }

QString DiskBenchmarkPage::testName(const QString& id) {
  static const QHash<QString, const char*> names = {
      {QStringLiteral("read.seq.q8"), QT_TR_NOOP("Sequential, 1 MiB blocks, 8 at a time")},
      {QStringLiteral("read.seq.q1"), QT_TR_NOOP("Sequential, 1 MiB blocks, one at a time")},
      {QStringLiteral("read.rand.q32"), QT_TR_NOOP("Random, 4 KiB blocks, 32 at a time")},
      {QStringLiteral("read.rand.q1"), QT_TR_NOOP("Random, 4 KiB blocks, one at a time")},
      {QStringLiteral("read.access"), QT_TR_NOOP("Access time")},
      {QStringLiteral("write.seq.q8"), QT_TR_NOOP("Sequential, 1 MiB blocks, 8 at a time")},
      {QStringLiteral("write.seq.q1"), QT_TR_NOOP("Sequential, 1 MiB blocks, one at a time")},
      {QStringLiteral("write.rand.q32"), QT_TR_NOOP("Random, 4 KiB blocks, 32 at a time")},
      {QStringLiteral("write.rand.q1"), QT_TR_NOOP("Random, 4 KiB blocks, one at a time")},
  };
  const auto it = names.constFind(id);
  return it == names.constEnd() ? id : tr(it.value());
}

QString DiskBenchmarkPage::valueText(const QString& id, double value) {
  if (!(value > 0)) return QStringLiteral("—");
  const int decimals = value >= 100 ? 0 : value >= 10 ? 1 : 2;
  return fmt::number(value, decimals) + (isAccess(id) ? QStringLiteral(" ms") : QStringLiteral(" MB/s"));
}

double DiskBenchmarkPage::valueOf(const lhw::DiskTestSpec& spec, const lhw::DiskSample& s) {
  return spec.block == 0 ? s.latency() * 1000 : s.megabytesPerSecond();
}

QWidget* DiskBenchmarkPage::buildRun() {
  const auto& c = theme::colors();
  auto* page = new QWidget;
  auto* v = new QVBoxLayout(page);
  v->setContentsMargins(0, 0, 0, 0);
  v->setSpacing(16);
  QSettings st;

  auto* card = new SectionCard(QStringLiteral("disk"), tr("Disk benchmark"));
  card->body()->addWidget(label(tr("Measures how fast a drive reads and writes, past every cache of the system. "
                                   "Reading never changes anything on the drive. Programs using the drive at the "
                                   "same time lower the results."),
                                c.muted));

  auto* driveRow = new QHBoxLayout;
  driveRow->setSpacing(10);
  driveRow->addWidget(label(tr("Drive"), c.muted, false));
  driveBox_ = new QComboBox;
  driveBox_->setObjectName(QStringLiteral("Drives"));
  driveBox_->setMinimumWidth(320);
  fillDrives();
  connect(driveBox_, &QComboBox::currentIndexChanged, this, [this] {
    if (const lhw::Drive* d = drive()) QSettings().setValue(QStringLiteral("diskbench/drive"), q(d->name));
    driveChanged();
  });
  driveRow->addWidget(driveBox_);
  driveRow->addStretch(1);
  card->body()->addLayout(driveRow);

  // Reading the whole drive needs read access to it.
  accessBanner_ = new QWidget;
  auto* bl = new QHBoxLayout(accessBanner_);
  bl->setContentsMargins(0, 0, 0, 0);
  bl->setSpacing(10);
  auto* lockIcon = new QLabel;
  icons::setLabelIcon(lockIcon, QStringLiteral("lock"), c.warn, 18);
  bl->addWidget(lockIcon);
  accessText_ = label({}, c.muted);
  bl->addWidget(accessText_, 1);
  unlock_ = new QPushButton(tr("Unlock"));
  unlock_->setCursor(Qt::PointingHandCursor);
  if (privileges_) connect(unlock_, &QPushButton::clicked, privileges_, &Privileges::unlock);
  bl->addWidget(unlock_);
  card->body()->addWidget(accessBanner_);

  // Expert: which tests, how long, how big a file to write in.
  settings_ = new QWidget;
  auto* g = new QGridLayout(settings_);
  g->setContentsMargins(0, 4, 0, 0);
  g->setHorizontalSpacing(10);
  g->setVerticalSpacing(8);
  auto* choices = new QHBoxLayout;
  choices->setSpacing(18);
  const QString kindNames[] = {tr("Sequential"), tr("Random"), tr("Access time")};
  for (int i = 0; i < 3; i++) {
    auto* box = new QCheckBox(kindNames[i]);
    const QString key = QStringLiteral("diskbench/") + QLatin1String(kKindKeys[i]);
    box->setChecked(st.value(key, true).toBool());
    connect(box, &QCheckBox::toggled, this, [this, key](bool on) {
      QSettings().setValue(key, on);
      updateControls();
    });
    kinds_.append(box);
    choices->addWidget(box);
  }
  choices->addStretch(1);
  g->addLayout(choices, 0, 0, 1, 6);
  seconds_ = new QDoubleSpinBox;
  seconds_->setRange(1, 60);
  seconds_->setDecimals(0);
  seconds_->setSuffix(QStringLiteral(" s"));
  seconds_->setValue(std::clamp(st.value(QStringLiteral("diskbench/seconds"), 5.0).toDouble(), 1.0, 60.0));
  seconds_->setToolTip(
      tr("How long each test measures: longer is steadier, and shows a drive slowing down once "
         "its fast cache is full."));
  connect(seconds_, &QDoubleSpinBox::valueChanged, this, [this](double s) {
    QSettings().setValue(QStringLiteral("diskbench/seconds"), s);
    updateControls();
  });
  fileSize_ = new QComboBox;
  const uint64_t savedSize = st.value(QStringLiteral("diskbench/fileBytes"), QVariant::fromValue(kGiB)).toULongLong();
  for (uint64_t size : kFileSizes) {
    fileSize_->addItem(fmt::bytes(size, 0), QVariant::fromValue(size));
    if (size == savedSize) fileSize_->setCurrentIndex(fileSize_->count() - 1);
  }
  fileSize_->setToolTip(tr("Size of the temporary file the write tests use."));
  connect(fileSize_, &QComboBox::currentIndexChanged, this,
          [this] { QSettings().setValue(QStringLiteral("diskbench/fileBytes"), fileSize_->currentData()); });
  g->addWidget(label(tr("Time per test"), c.muted, false), 1, 0);
  g->addWidget(seconds_, 1, 1);
  g->addWidget(label(tr("Test file"), c.muted, false), 1, 2);
  g->addWidget(fileSize_, 1, 3);
  g->setColumnStretch(5, 1);
  card->body()->addWidget(settings_);

  // Writing: off at every start, asked for twice.
  auto* writeRow = new QHBoxLayout;
  writeRow->setSpacing(10);
  writes_ = new QCheckBox(tr("Also measure writing"));
  connect(writes_, &QCheckBox::toggled, this, [this](bool on) {
    if (on && !confirmWriting(false)) {
      const QSignalBlocker block(writes_);
      writes_->setChecked(false);
    }
    updateControls();
  });
  writeRow->addWidget(writes_);
  folderLabel_ = label({}, c.muted);
  writeRow->addWidget(folderLabel_, 1);
  chooseFolder_ = new QPushButton(tr("Choose folder…"));
  chooseFolder_->setCursor(Qt::PointingHandCursor);
  connect(chooseFolder_, &QPushButton::clicked, this, &DiskBenchmarkPage::chooseFolder);
  writeRow->addWidget(chooseFolder_);
  card->body()->addLayout(writeRow);

  auto* row = new QHBoxLayout;
  row->setSpacing(10);
  row->addWidget(label(tr("Compare with"), c.muted, false));
  compareBox_ = new QComboBox;
  compareBox_->setMinimumWidth(260);
  connect(compareBox_, &QComboBox::currentIndexChanged, this, [this] { showResults(); });
  row->addWidget(compareBox_);
  row->addStretch(1);
  startStop_ = new QPushButton;
  startStop_->setObjectName(QStringLiteral("Primary"));
  startStop_->setCursor(Qt::PointingHandCursor);
  startStop_->setMinimumWidth(120);
  connect(startStop_, &QPushButton::clicked, this, [this] {
    if (running_)
      stop();
    else
      start();
  });
  row->addWidget(startStop_);
  card->body()->addLayout(row);

  progress_ = new QProgressBar;
  progress_->setTextVisible(false);
  progress_->setFixedHeight(6);
  progress_->setRange(0, 1000);
  card->body()->addWidget(progress_);
  status_ = label({}, c.muted);
  card->body()->addWidget(status_);
  v->addWidget(card);

  auto* resultsCard = new SectionCard(QStringLiteral("chart"), tr("Results"));
  resultsTree_ = new QTreeWidget;
  resultsTree_->setColumnCount(4);
  resultsTree_->setHeaderLabels({tr("Test"), tr("Result"), tr("Compared"), tr("Details")});
  resultsTree_->setUniformRowHeights(true);
  resultsTree_->setFocusPolicy(Qt::NoFocus);
  resultsTree_->setSelectionMode(QAbstractItemView::NoSelection);
  auto* h = resultsTree_->header();
  h->setStretchLastSection(false);
  h->setSectionResizeMode(0, QHeaderView::Stretch);
  for (int i = 1; i < 4; i++) h->setSectionResizeMode(i, QHeaderView::ResizeToContents);
  resultsTree_->setMinimumHeight(300);
  resultsCard->body()->addWidget(resultsTree_);
  v->addWidget(resultsCard);
  v->addStretch(1);
  return page;
}

void DiskBenchmarkPage::setExpert(bool expert) {
  expert_ = expert;
  settings_->setVisible(expert);
  chooseFolder_->setVisible(expert);
  resultsTree_->setColumnHidden(3, !expert);
  updateControls();
}

void DiskBenchmarkPage::fillDrives() {
  const QString chosen = chosenDrive(), title = driveBox_->currentData(kTitleRole).toString();
  const QString last = QSettings().value(QStringLiteral("diskbench/drive")).toString();
  driveBox_->clear();
  const auto add = [this](const QString& text, const QString& name, const QString& identity) {
    driveBox_->addItem(text, identity);
    driveBox_->setItemData(driveBox_->count() - 1, name, kTitleRole);
  };
  int pick = -1;
  for (const lhw::Drive& d : profile_.drives) {
    if (d.size == 0 || d.transport == "Optical") continue;
    const QString name = StoragePage::driveTitle(d) + QStringLiteral(" — ") + fmt::bytesDecimal(d.size, 0) +
                         QStringLiteral(" (") + q(d.name) + QLatin1Char(')');
    const QString identity = q(lhw::driveIdentity(d));
    add(name, name, identity);
    if (chosen.isEmpty() ? q(d.name) == last : identity == chosen) pick = driveBox_->count() - 1;
  }
  // Never another one in its place without being asked.
  if (!chosen.isEmpty() && pick < 0) {
    add(tr("%1, unplugged").arg(title), title, chosen);
    pick = driveBox_->count() - 1;
  }
  if (pick >= 0) driveBox_->setCurrentIndex(pick);
}

void DiskBenchmarkPage::drivesChanged() {
  drivesDue_ = running_;
  if (running_) return;
  const QString before = chosenDrive();
  {
    const QSignalBlocker block(driveBox_);
    fillDrives();
  }
  if (chosenDrive() != before) {  // the first one there is
    driveChanged();
    return;
  }
  // Its file systems may have come or gone, and so may the drive.
  const lhw::Drive* d = drive();
  if (!d || folder_.isEmpty() || !onDrive(folder_, *d)) {
    folder_ = d ? writeFolderFor(*d) : QString();
    const QSignalBlocker block(writes_);
    writes_->setChecked(false);  // asked again for another folder
  }
  updateWriteFolder();
  updateAccess();
  updateControls();
}

QString DiskBenchmarkPage::chosenDrive() const { return driveBox_->currentData().toString(); }

const lhw::Drive* DiskBenchmarkPage::drive() const {
  const std::string identity = chosenDrive().toStdString();
  for (const lhw::Drive& d : profile_.drives)
    if (lhw::driveIdentity(d) == identity) return &d;
  return nullptr;
}

bool DiskBenchmarkPage::stillOnDrive(const QString& folder, const QString& identity) {
  const lhw::Drive* d = drive();
  if (d && chosenDrive() == identity && onDrive(folder, *d)) return true;
  status_->setText(tr("%1 is no longer on this drive.").arg(QDir::toNativeSeparators(folder)));
  return false;
}

QString DiskBenchmarkPage::driveKey(const lhw::Drive& d) const {
  return (StoragePage::driveTitle(d) + QLatin1Char(' ') + q(d.serial)).trimmed();
}

bool DiskBenchmarkPage::onDrive(const QString& folder, const lhw::Drive& d) const {
  return lhw::folderOnDrive(lhw::SysFs(), profile_.filesystems, folder.toStdString(),
                            static_cast<size_t>(&d - profile_.drives.data()));
}

QString DiskBenchmarkPage::writeFolderFor(const lhw::Drive& d) const {
  const int index = static_cast<int>(&d - profile_.drives.data());
  auto writable = [](const QString& path) { return ::access(QFile::encodeName(path).constData(), W_OK) == 0; };
  // The home folder when it is on this drive, else any mount point of it the user can write to.
  QString home = QDir::homePath();
  if (onDrive(home, d) && writable(home)) return home;
  for (const auto& fs : profile_.filesystems) {
    if (static_cast<int>(fs.drive) != index) continue;
    for (const std::string& mp : fs.mountpoints) {
      if (writable(q(mp)) && onDrive(q(mp), d)) return q(mp);
    }
  }
  return {};
}

void DiskBenchmarkPage::driveChanged() {
  folder_.clear();
  if (const lhw::Drive* d = drive()) folder_ = writeFolderFor(*d);
  {
    const QSignalBlocker block(writes_);
    writes_->setChecked(false);  // asked again for every drive
  }
  // The drive's newest saved run is on show until a new one is made.
  results_.clear();
  resultsSaved_ = false;
  current_ = -1;
  if (const lhw::Drive* d = drive()) {
    const std::string key = driveKey(*d).toStdString();
    for (int i = static_cast<int>(runs_.size()) - 1; i >= 0; i--) {
      if (runs_[static_cast<size_t>(i)].cpu != key) continue;
      current_ = i;
      for (const auto& [id, value] : runs_[static_cast<size_t>(i)].values) {
        const lhw::DiskTestSpec* spec = lhw::diskSpec(id);
        if (!spec) continue;
        lhw::DiskResult r;
        r.id = id;
        // Rebuilt from the saved value: a second of that speed.
        r.sample.seconds = 1;
        if (spec->block == 0) {
          r.sample.ops = 1;
          r.sample.latencySum = value / 1000;
        } else {
          r.sample.bytes = static_cast<uint64_t>(value * 1e6);
        }
        results_.push_back(r);
      }
      resultsSaved_ = true;
      break;
    }
  }
  status_->clear();
  updateWriteFolder();
  updateAccess();
  fillCompareBox();
  showResults();
  updateControls();
}

void DiskBenchmarkPage::updateWriteFolder() {
  const auto& c = theme::colors();
  if (folder_.isEmpty()) {
    folderLabel_->setText(tr("No folder on this drive that you can write to."));
    folderLabel_->setStyleSheet(QStringLiteral("color: %1;").arg(c.faint.name()));
  } else {
    folderLabel_->setText(tr("in a temporary file in %1, deleted at the end").arg(QDir::toNativeSeparators(folder_)));
    folderLabel_->setStyleSheet(QStringLiteral("color: %1;").arg(c.muted.name()));
  }
}

void DiskBenchmarkPage::chooseFolder() {
  if (!drive()) return;
  const QString dir = QFileDialog::getExistingDirectory(this, tr("Folder for the write tests"),
                                                        folder_.isEmpty() ? QDir::homePath() : folder_);
  const lhw::Drive* d = drive();  // now: it may have been unplugged meanwhile
  if (dir.isEmpty() || !d) return;
  if (!onDrive(dir, *d)) {
    QMessageBox::warning(this, tr("Folder for the write tests"),
                         tr("%1 is not on %2: choose a folder on the drive being measured.")
                             .arg(QDir::toNativeSeparators(dir), StoragePage::driveTitle(*d)));
    return;
  }
  if (::access(QFile::encodeName(dir).constData(), W_OK) != 0) {
    QMessageBox::warning(this, tr("Folder for the write tests"),
                         tr("You cannot write to %1.").arg(QDir::toNativeSeparators(dir)));
    return;
  }
  folder_ = dir;
  updateWriteFolder();
  updateControls();
}

void DiskBenchmarkPage::updateAccess() {
  const lhw::Drive* d = drive();
  const bool elevated = privileges_ && privileges_->state() == Privileges::State::Elevated;
  const bool readable = d && ::access(QFile::encodeName(QStringLiteral("/dev/") + q(d->name)).constData(), R_OK) == 0;
  accessBanner_->setVisible(d && !readable && !elevated);
  if (Privileges::available()) {
    accessText_->setText(
        tr("Reading the whole drive needs administrator access. Without it only writing can be "
           "measured."));
    unlock_->setVisible(privileges_ != nullptr);
    unlock_->setEnabled(privileges_ && privileges_->state() == Privileges::State::Standard);
  } else {
    // The sandbox sees neither the drives nor which drive a folder is on.
    accessText_->setText(
        tr("The Flatpak version cannot reach the drives themselves: use the AppImage for the disk "
           "benchmark."));
    unlock_->setVisible(false);
  }
}

double DiskBenchmarkPage::secondsPerTest() const { return expert_ ? seconds_->value() : 5.0; }

uint64_t DiskBenchmarkPage::writeBytes() const { return expert_ ? fileSize_->currentData().toULongLong() : kGiB; }

QStringList DiskBenchmarkPage::chosenTests() const {
  const lhw::Drive* d = drive();
  if (!d) return {};
  const bool elevated = privileges_ && privileges_->state() == Privileges::State::Elevated;
  const bool reads =
      elevated || ::access(QFile::encodeName(QStringLiteral("/dev/") + q(d->name)).constData(), R_OK) == 0;
  const bool writes = writes_->isChecked() && !folder_.isEmpty();
  QStringList tests;
  for (const auto& spec : lhw::diskTests()) {
    if (expert_ && !kinds_[kindOf(spec)]->isChecked()) continue;
    if (spec.write ? !writes : !reads) continue;
    tests << QString::fromLatin1(spec.id);
  }
  return tests;
}

bool DiskBenchmarkPage::confirmWriting(bool atStart) {
  const QString size = fmt::bytes(writeBytes(), 0);
  const QString where = folder_.isEmpty() ? QString() : QDir::toNativeSeparators(folder_);
  QMessageBox box(this);
  box.setIcon(QMessageBox::Warning);
  box.setWindowTitle(tr("Measure writing"));
  if (!atStart) {
    box.setText(tr("Measure writing on this drive?"));
    box.setInformativeText(
        tr("The write tests write test data, up to %1 at a time, to a temporary file in %2. The files already on "
           "the drive are not touched, and the file is gone at the end, even if lhwmon is closed halfway. "
           "Writing a lot wears a solid-state drive a little: measure it when you need to, not every day.")
            .arg(size, where));
  } else {
    const QStringList chosen = chosenTests();
    const int tests = static_cast<int>(std::count_if(
        chosen.begin(), chosen.end(), [](const QString& id) { return id.startsWith(QLatin1String("write.")); }));
    box.setText(tr("Start writing to %1 now?").arg(where));
    box.setInformativeText(tr("%n write test(s) of %1 each, in a file of %2; everything written is then read back "
                              "and checked.",
                              nullptr, tests)
                               .arg(fmt::duration(secondsPerTest()), size));
  }
  box.setStandardButtons(QMessageBox::Yes | QMessageBox::No);
  box.setDefaultButton(QMessageBox::No);
  box.button(QMessageBox::Yes)->setText(atStart ? tr("Write") : tr("Allow writing"));
  box.button(QMessageBox::No)->setText(tr("Cancel"));
  return box.exec() == QMessageBox::Yes;
}

void DiskBenchmarkPage::start() {
  const lhw::Drive* d = drive();
  if (running_ || !d) return;
  const QStringList tests = chosenTests();
  if (tests.isEmpty()) return;
  const bool writing =
      std::any_of(tests.begin(), tests.end(), [](const QString& id) { return id.startsWith(QLatin1String("write.")); });
  lhw::DiskBenchConfig config;
  config.drive = d->name;
  config.devicePath = "/dev/" + d->name;
  for (const QString& id : tests) config.tests.push_back(id.toStdString());
  config.secondsPerTest = secondsPerTest();
  if (writing) {
    // Unmounted since: the folder of the same name is on another drive.
    const QString folder = folder_, identity = chosenDrive();
    if (!stillOnDrive(folder, identity)) return;
    const auto usage = lhw::readFsUsage(lhw::SysFs(), folder_.toStdString());
    config.writeBytes = usage ? lhw::diskScratchSize(*usage, writeBytes()) : 0;
    if (config.writeBytes == 0) {
      status_->setText(tr("Not enough free space in %1 for the write tests.").arg(QDir::toNativeSeparators(folder_)));
      return;
    }
    // Again after the question, which waits for as long as it takes.
    if (!confirmWriting(true) || !stillOnDrive(folder, identity)) return;
    config.writeDirectory = folder.toStdString();
  }
  if (privileges_ && privileges_->state() == Privileges::State::Elevated) {
    auto client = privileges_->client();
    config.helper = [client](const std::string& request, std::string* error) {
      // In the background: fans and pings go on between and during reads.
      return client->requestInBackground(request, 10000, error);
    };
  }
  std::string error;
  if (!runner_.start(config, &error)) {
    status_->setText(tr("Could not start: %1").arg(q(error)));
    return;
  }
  running_ = true;
  still_.emplace();
  results_.clear();
  resultsSaved_ = false;
  current_ = -1;
  progress_->setValue(0);
  status_->setStyleSheet(QStringLiteral("color: %1;").arg(theme::colors().muted.name()));
  fillCompareBox();
  showResults();
  updateControls();
  timer_->start();
}

void DiskBenchmarkPage::stop() {
  if (!running_) return;
  runner_.cancel();
  timer_->stop();
  running_ = false;
  still_.reset();
  results_ = runner_.results();
  status_->setText(tr("Stopped: the results of a partial run are not saved."));
  showResults();
  updateControls();
  if (drivesDue_) drivesChanged();
}

void DiskBenchmarkPage::tick() {
  const lhw::DiskProgress p = runner_.progress();
  const int total = std::max(1, p.total);
  progress_->setValue(static_cast<int>(1000.0 * (p.done + p.fraction) / total));
  if (p.current == "verify") {
    status_->setText(tr("Reading back and checking what was written…"));
  } else if (!p.current.empty()) {
    const QString id = q(p.current);
    status_->setText(tr("%1: %2 (%3 of %4)…")
                         .arg(id.startsWith(QLatin1String("write.")) ? tr("Writing") : tr("Reading"), testName(id))
                         .arg(p.done + 1)
                         .arg(p.total));
  }
  const auto now = runner_.results();
  if (now.size() != results_.size()) {
    results_ = now;
    showResults();
  }
  if (runner_.running()) return;
  finish();
  if (drivesDue_) drivesChanged();
}

void DiskBenchmarkPage::finish() {
  timer_->stop();
  running_ = false;
  still_.reset();
  results_ = runner_.results();
  const lhw::Drive* d = drive();
  lhw::BenchRun run;
  run.time = QDateTime::currentSecsSinceEpoch();
  if (d) {
    run.cpu = driveKey(*d).toStdString();
    run.system = d->name;
  }
  bool allOk = true;
  for (const auto& r : results_) {
    const lhw::DiskTestSpec* spec = lhw::diskSpec(r.id);
    if (spec && r.sample.ok)
      run.values[r.id] = valueOf(*spec, r.sample);
    else
      allOk = false;
  }
  const auto& c = theme::colors();
  if (runner_.verifyFailed()) {
    // The numbers mean nothing next to that.
    status_->setText(tr("The data written did not read back the same (%1): the drive, its cable or the memory "
                        "corrupts data. Back up what matters on it.")
                         .arg(q(runner_.error())));
    status_->setStyleSheet(QStringLiteral("color: %1;").arg(c.danger.name()));
    showResults();
    updateControls();
    return;
  }
  QString saveError;
  if (!run.values.empty() && d) {
    runs_.push_back(run);
    current_ = static_cast<int>(runs_.size()) - 1;
    if (!saveRuns(&saveError)) saveError = tr("Could not save the results: %1").arg(saveError);
  }
  QString done = allOk ? tr("Finished: %n test(s).", nullptr, static_cast<int>(results_.size()))
                       : tr("Finished, but some tests could not run: %1").arg(q(runner_.error()));
  if (!saveError.isEmpty()) done += QLatin1Char(' ') + saveError;
  status_->setText(done);
  status_->setStyleSheet(QStringLiteral("color: %1;").arg((allOk && saveError.isEmpty() ? c.muted : c.warn).name()));
  fillCompareBox();
  showResults();
  updateControls();
}

void DiskBenchmarkPage::updateControls() {
  const QStringList tests = chosenTests();
  startStop_->setText(running_ ? tr("Stop") : tr("Run"));
  startStop_->setEnabled(running_ || !tests.isEmpty());
  driveBox_->setEnabled(!running_);
  settings_->setEnabled(!running_);
  writes_->setEnabled(!running_ && !folder_.isEmpty());
  chooseFolder_->setEnabled(!running_);
  compareBox_->setEnabled(compareBox_->count() > 1);
  progress_->setVisible(running_);
  if (!running_ && status_->text().isEmpty()) {
    status_->setText(tests.isEmpty()
                         ? QString()
                         : tr("A run takes about %1.")
                               .arg(fmt::duration(std::ceil(static_cast<double>(tests.size()) * secondsPerTest() * 1.1 +
                                                            (writes_->isChecked() ? 3 : 0)))));
  }
}

void DiskBenchmarkPage::fillCompareBox() {
  const QSignalBlocker block(compareBox_);
  compareBox_->clear();
  compareBox_->addItem(tr("Nothing"), -1);
  const lhw::Drive* d = drive();
  if (!d) return;
  const std::string key = driveKey(*d).toStdString();
  int pick = 0;
  for (int i = static_cast<int>(runs_.size()) - 1; i >= 0; i--) {
    const auto& run = runs_[static_cast<size_t>(i)];
    if (i == current_ || run.cpu != key) continue;
    compareBox_->addItem(QLocale().toString(QDateTime::fromSecsSinceEpoch(run.time), QLocale::ShortFormat), i);
    if (pick == 0) pick = compareBox_->count() - 1;
  }
  compareBox_->setCurrentIndex(pick);
}

void DiskBenchmarkPage::showResults() {
  const auto& c = theme::colors();
  resultsTree_->clear();
  const int ci = compareBox_->currentData().isValid() ? compareBox_->currentData().toInt() : -1;
  const lhw::BenchRun* other =
      ci >= 0 && ci < static_cast<int>(runs_.size()) ? &runs_[static_cast<size_t>(ci)] : nullptr;
  resultsTree_->headerItem()->setText(
      2, other ? tr("Compared with %1")
                     .arg(QLocale().toString(QDateTime::fromSecsSinceEpoch(other->time), QLocale::ShortFormat))
               : tr("Compared"));
  resultsTree_->setColumnHidden(2, other == nullptr);
  QFont bold = resultsTree_->font();
  bold.setBold(true);
  for (bool write : {false, true}) {
    QTreeWidgetItem* parent = nullptr;
    for (const auto& spec : lhw::diskTests()) {
      if (spec.write != write) continue;
      const auto it =
          std::find_if(results_.begin(), results_.end(), [&spec](const lhw::DiskResult& r) { return r.id == spec.id; });
      if (it == results_.end()) continue;
      if (!parent) {
        parent = new QTreeWidgetItem(resultsTree_, {write ? tr("Writing") : tr("Reading")});
        parent->setFont(0, bold);
      }
      const QString id = QString::fromLatin1(spec.id);
      const lhw::DiskSample& s = it->sample;
      auto* item = new QTreeWidgetItem(parent);
      item->setText(0, testName(id));
      const double value = valueOf(spec, s);
      if (s.ok) {
        item->setText(1, valueText(id, value));
        item->setToolTip(0, isAccess(id) ? tr("Lower is better") : tr("Higher is better"));
      } else {
        item->setText(1, tr("Could not run"));
        item->setForeground(1, c.danger);
        item->setToolTip(1, q(s.error));
      }
      item->setTextAlignment(1, Qt::AlignRight | Qt::AlignVCenter);
      if (s.ok && !resultsSaved_) {
        QStringList parts;
        if (!spec.sequential) parts << tr("%1 IOPS").arg(fmt::number(s.iops(), 0));
        parts << tr("mean %1 ms").arg(fmt::number(s.latency() * 1000, 2));
        parts << tr("slowest %1 ms").arg(fmt::number(s.latencyMax * 1000, 1));
        if (it->viaHelper) parts << tr("through the helper");
        if (!it->direct) parts << tr("through the page cache: not the drive's own speed");
        item->setText(3, parts.join(QStringLiteral(" · ")));
        item->setForeground(3, c.muted);
      }
      if (other) {
        const auto o = other->values.find(spec.id);
        const double before = o == other->values.end() ? 0 : o->second;
        if (before > 0 && s.ok && value > 0) {
          const double change = (isAccess(id) ? before / value - 1 : value / before - 1) * 100;
          item->setText(
              2, (change >= 0 ? QStringLiteral("+") : QString()) + fmt::number(change, 1) + QStringLiteral(" %"));
          item->setForeground(2, std::abs(change) < 3 ? c.muted : change > 0 ? c.ok : c.danger);
          item->setToolTip(2, valueText(id, before));
        } else {
          item->setText(2, QStringLiteral("—"));
          item->setForeground(2, c.faint);
        }
        item->setTextAlignment(2, Qt::AlignRight | Qt::AlignVCenter);
      }
    }
    if (parent) parent->setExpanded(true);
  }
  if (!running_)
    sayWhyEmpty(resultsTree_,
                driveBox_->count() > 0 ? tr("No results of this drive yet: press Run.") : tr("No drives found."));
}

void DiskBenchmarkPage::loadRuns() {
  QFile f(QDir(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation))
              .filePath(QStringLiteral("disk-benchmarks.txt")));
  if (!f.open(QIODevice::ReadOnly)) return;
  runs_ = lhw::parseBenchRuns(f.readAll().toStdString());
}

bool DiskBenchmarkPage::saveRuns(QString* error) const {
  const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
  QDir().mkpath(dir);
  QSaveFile f(QDir(dir).filePath(QStringLiteral("disk-benchmarks.txt")));
  if (!f.open(QIODevice::WriteOnly) || f.write(QByteArray::fromStdString(lhw::serializeBenchRuns(runs_))) < 0 ||
      !f.commit()) {
    if (error) *error = f.errorString();
    return false;
  }
  return true;
}
