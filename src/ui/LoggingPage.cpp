#include "LoggingPage.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDateTime>
#include <QDesktopServices>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QScrollBar>
#include <QSet>
#include <QSpinBox>
#include <QStyle>
#include <QTreeWidget>
#include <QUrl>
#include <QVBoxLayout>

#include "Channels.h"
#include "Format.h"
#include "Icons.h"
#include "SensorLogger.h"
#include "Theme.h"
#include "Widgets.h"

namespace {

QLabel* faintLabel(const QString& text = {}) {
  auto* l = new QLabel(text);
  l->setWordWrap(true);
  l->setStyleSheet(QStringLiteral("color: %1;").arg(theme::colors().faint.name()));
  return l;
}

}  // namespace

LoggingPage::LoggingPage(ChannelCatalog* catalog, SensorLogger* logger, QWidget* parent)
    : QWidget(parent), catalog_(catalog), logger_(logger) {
  const auto& c = theme::colors();
  auto* v = new QVBoxLayout(this);
  v->setContentsMargins(0, 0, 0, 0);
  v->setSpacing(16);

  // Status and controls.
  auto* status = new Card;
  auto* sl = new QHBoxLayout(status);
  sl->setContentsMargins(18, 14, 18, 14);
  sl->setSpacing(14);
  dot_ = new QLabel;
  dot_->setFixedSize(12, 12);
  auto* dotColumn = new QVBoxLayout;
  dotColumn->addSpacing(8);
  dotColumn->addWidget(dot_);
  dotColumn->addStretch(1);
  sl->addLayout(dotColumn);
  auto* texts = new QVBoxLayout;
  texts->setSpacing(3);
  state_ = new QLabel;
  QFont f = state_->font();
  f.setPointSizeF(f.pointSizeF() * 1.25);
  f.setBold(true);
  state_->setFont(f);
  detail_ = new QLabel;
  detail_->setWordWrap(true);
  detail_->setTextInteractionFlags(Qt::TextSelectableByMouse);
  detail_->setStyleSheet(QStringLiteral("color: %1;").arg(c.muted.name()));
  error_ = new QLabel;
  error_->setWordWrap(true);
  error_->setStyleSheet(QStringLiteral("color: %1;").arg(c.danger.name()));
  texts->addWidget(state_);
  texts->addWidget(detail_);
  texts->addWidget(error_);
  sl->addLayout(texts, 1);
  marker_ = new QPushButton(tr("Add marker…"));
  marker_->setToolTip(tr("Write a note in the log at this moment, e.g. \"game started\""));
  openFolder_ = new QPushButton(tr("Open folder"));
  startStop_ = new QPushButton;
  startStop_->setMinimumWidth(150);
  for (auto* b : {marker_, openFolder_, startStop_}) {
    b->setCursor(Qt::PointingHandCursor);
    sl->addWidget(b, 0, Qt::AlignVCenter);
  }
  v->addWidget(status);

  auto* h = new QHBoxLayout;
  h->setSpacing(16);

  // Channels.
  auto* channels = new SectionCard(QStringLiteral("sensors"), tr("What to record"));
  filter_ = new QLineEdit;
  filter_->setPlaceholderText(tr("Filter…"));
  filter_->setClearButtonEnabled(true);
  filter_->addAction(QIcon(icons::pixmap("search", c.faint, 16, devicePixelRatioF())), QLineEdit::LeadingPosition);
  channels->body()->addWidget(filter_);
  list_ = new QTreeWidget;
  list_->setHeaderHidden(true);
  list_->setRootIsDecorated(false);
  list_->setIndentation(14);
  list_->setIconSize(QSize(15, 15));
  list_->setSelectionMode(QAbstractItemView::NoSelection);
  list_->setMinimumHeight(320);
  channels->body()->addWidget(list_, 1);
  auto* countRow = new QHBoxLayout;
  count_ = faintLabel();
  countRow->addWidget(count_, 1);
  clear_ = new QPushButton(tr("Clear"));
  clear_->setToolTip(tr("Untick every sensor"));
  countRow->addWidget(clear_);
  channels->body()->addLayout(countRow);
  h->addWidget(channels, 1);

  // Settings.
  auto* opts = new SectionCard(QStringLiteral("record"), tr("How"));
  opts->setFixedWidth(420);
  settingsBox_ = new QWidget;
  auto* g = new QGridLayout(settingsBox_);
  g->setContentsMargins(0, 0, 0, 0);
  g->setHorizontalSpacing(12);
  g->setVerticalSpacing(10);
  g->setColumnStretch(1, 1);
  int row = 0;
  auto addRow = [&](const QString& label, QWidget* field, bool expert = false) {
    auto* l = new QLabel(label);
    l->setStyleSheet(QStringLiteral("color: %1;").arg(c.muted.name()));
    g->addWidget(l, row, 0);
    g->addWidget(field, row, 1);
    row++;
    if (expert) expertRows_ << l << field;
  };
  interval_ = new QSpinBox;
  interval_->setRange(1, 3600);
  interval_->setSuffix(tr(" s"));
  interval_->setToolTip(tr("One row of readings every so many seconds"));
  addRow(tr("Every"), interval_);
  format_ = new QComboBox;
  format_->addItem(tr("CSV (spreadsheets)"));
  format_->addItem(tr("JSON Lines (scripts)"));
  format_->setToolTip(tr("CSV opens in any spreadsheet; JSON Lines has one JSON object per line"));
  addRow(tr("Format"), format_);
  auto* folderRow = new QWidget;
  auto* fl = new QHBoxLayout(folderRow);
  fl->setContentsMargins(0, 0, 0, 0);
  fl->setSpacing(6);
  folder_ = new QLineEdit;
  folder_->setReadOnly(true);
  auto* browse = new QPushButton(tr("Choose…"));
  fl->addWidget(folder_, 1);
  fl->addWidget(browse);
  addRow(tr("Folder"), folderRow);
  split_ = new QComboBox;
  split_->addItem(tr("One per session"));
  split_->addItem(tr("A new one every day"));
  split_->setToolTip(tr("Every start of recording opens a new file; this can also split a long session at midnight"));
  addRow(tr("Files"), split_, true);
  maxSize_ = new QSpinBox;
  maxSize_->setRange(0, 100000);
  maxSize_->setSingleStep(10);
  maxSize_->setSuffix(tr(" MB"));
  maxSize_->setSpecialValueText(tr("No limit"));
  maxSize_->setToolTip(tr("Start a new file once the current one reaches this size"));
  addRow(tr("New file past"), maxSize_, true);
  keep_ = new QSpinBox;
  keep_->setRange(0, 10000);
  keep_->setSuffix(tr(" files"));
  keep_->setSpecialValueText(tr("All"));
  keep_->setToolTip(tr("Delete the oldest log files beyond this many. Only files lhwmon named are touched."));
  addRow(tr("Keep"), keep_, true);
  autoStart_ = new QCheckBox(tr("Start recording when lhwmon opens"));
  g->addWidget(autoStart_, row++, 0, 1, 2);
  opts->body()->addWidget(settingsBox_);
  lockedNote_ = faintLabel(tr("Stop recording to change these."));
  opts->body()->addWidget(lockedNote_);
  opts->body()->addWidget(faintLabel(
      tr("Readings are written as the Sensors page shows them: with your names and corrections, temperatures in the "
         "unit chosen when recording starts. The file is written as it goes, so it can be opened at any time.")));
  opts->body()->addStretch(1);
  h->addWidget(opts, 0);
  v->addLayout(h, 1);

  connect(startStop_, &QPushButton::clicked, this, [this] {
    if (logger_->running())
      logger_->stop();
    else
      logger_->start();
  });
  connect(marker_, &QPushButton::clicked, this, &LoggingPage::addMarker);
  connect(openFolder_, &QPushButton::clicked, this, [this] {
    const QString dir = logger_->settings().directory;
    QDir().mkpath(dir);
    QDesktopServices::openUrl(QUrl::fromLocalFile(dir));
  });
  connect(browse, &QPushButton::clicked, this, [this] {
    const QString dir = QFileDialog::getExistingDirectory(this, tr("Folder for the log files"), folder_->text());
    if (dir.isEmpty()) return;
    folder_->setText(QDir::toNativeSeparators(dir));
    folder_->setToolTip(folder_->text());
    saveSettings();
  });
  connect(clear_, &QPushButton::clicked, this, [this] {
    LogSettings s = logger_->settings();
    s.channels.clear();
    logger_->setSettings(s);
    fillList();
  });
  connect(filter_, &QLineEdit::textChanged, this, &LoggingPage::fillList);
  connect(list_, &QTreeWidget::itemChanged, this, [this](QTreeWidgetItem* item) {
    if (filling_ || item->data(0, Qt::UserRole).toString().isEmpty()) return;
    LogSettings s = logger_->settings();
    QSet<QString> chosen(s.channels.begin(), s.channels.end());
    const QString id = item->data(0, Qt::UserRole).toString();
    if (item->checkState(0) == Qt::Checked)
      chosen.insert(id);
    else
      chosen.remove(id);
    s.channels.clear();
    for (const auto& ch : catalog_->channels()) {
      if (chosen.contains(ch.id)) s.channels << ch.id;
    }
    logger_->setSettings(s);
    updateCount();
  });
  for (auto* spin : {interval_, maxSize_, keep_})
    connect(spin, qOverload<int>(&QSpinBox::valueChanged), this, &LoggingPage::saveSettings);
  for (auto* combo : {format_, split_})
    connect(combo, qOverload<int>(&QComboBox::currentIndexChanged), this, &LoggingPage::saveSettings);
  connect(autoStart_, &QCheckBox::toggled, this, &LoggingPage::saveSettings);
  connect(catalog_, &ChannelCatalog::appeared, this, &LoggingPage::fillList);
  connect(catalog_, &ChannelCatalog::namesChanged, this, &LoggingPage::fillList);
  connect(logger_, &SensorLogger::stateChanged, this, &LoggingPage::updateState);
  connect(logger_, &SensorLogger::progressed, this, &LoggingPage::updateProgress);
  connect(logger_, &SensorLogger::settingsChanged, this, &LoggingPage::updateProgress);

  loadSettings();
  fillList();
  updateState();
}

void LoggingPage::setExpert(bool expert) {
  for (auto* w : expertRows_) w->setVisible(expert);
}

void LoggingPage::loadSettings() {
  const LogSettings& s = logger_->settings();
  filling_ = true;
  interval_->setValue(s.interval);
  format_->setCurrentIndex(s.format == lhw::LogFormat::Csv ? 0 : 1);
  folder_->setText(QDir::toNativeSeparators(s.directory));
  folder_->setToolTip(folder_->text());
  folder_->setCursorPosition(0);
  split_->setCurrentIndex(s.daily ? 1 : 0);
  maxSize_->setValue(s.maxMegabytes);
  keep_->setValue(s.keepFiles);
  autoStart_->setChecked(s.autoStart);
  filling_ = false;
}

void LoggingPage::saveSettings() {
  if (filling_) return;
  LogSettings s = logger_->settings();
  s.interval = interval_->value();
  s.format = format_->currentIndex() == 0 ? lhw::LogFormat::Csv : lhw::LogFormat::JsonLines;
  s.directory = QDir::fromNativeSeparators(folder_->text());
  s.daily = split_->currentIndex() == 1;
  s.maxMegabytes = maxSize_->value();
  s.keepFiles = keep_->value();
  s.autoStart = autoStart_->isChecked();
  logger_->setSettings(s);
}

void LoggingPage::fillList() {
  const auto& c = theme::colors();
  const QString text = filter_->text().trimmed();
  const QStringList& chosenList = logger_->settings().channels;
  const QSet<QString> chosen(chosenList.begin(), chosenList.end());
  const int scroll = list_->verticalScrollBar() ? list_->verticalScrollBar()->value() : 0;
  filling_ = true;
  list_->clear();
  QTreeWidgetItem* group = nullptr;
  QString groupName;
  for (const auto& ch : catalog_->channels()) {
    const bool on = chosen.contains(ch.id);
    if (!on && (!ch.seen || ch.hidden)) continue;
    if (!text.isEmpty() && !ch.name.contains(text, Qt::CaseInsensitive) &&
        !ch.group.contains(text, Qt::CaseInsensitive))
      continue;
    if (!group || ch.group != groupName) {
      group = new QTreeWidgetItem(list_, {ch.group});
      group->setFlags(Qt::ItemIsEnabled | Qt::ItemIsUserCheckable | Qt::ItemIsAutoTristate);
      QFont f = list_->font();
      f.setBold(true);
      group->setFont(0, f);
      group->setForeground(0, c.text);
      groupName = ch.group;
    }
    auto* item = new QTreeWidgetItem(group, {ch.name});
    item->setData(0, Qt::UserRole, ch.id);
    item->setIcon(0, QIcon(icons::pixmap(ch.icon, c.muted, 15, devicePixelRatioF())));
    item->setForeground(0, c.muted);
    item->setFlags(Qt::ItemIsEnabled | Qt::ItemIsUserCheckable);
    item->setCheckState(0, on ? Qt::Checked : Qt::Unchecked);
    item->setToolTip(0, ch.seen ? QStringLiteral("%1 · %2").arg(ch.group, ch.name)
                                : tr("%1 · %2\nNo reading at the moment").arg(ch.group, ch.name));
  }
  if (list_->topLevelItemCount() == 0) {
    auto* empty = new QTreeWidgetItem(list_, {text.isEmpty() ? tr("No readings yet") : tr("Nothing matches")});
    empty->setFlags(Qt::NoItemFlags);
    empty->setForeground(0, c.faint);
  }
  list_->expandAll();
  if (list_->verticalScrollBar()) list_->verticalScrollBar()->setValue(scroll);
  filling_ = false;
  updateCount();
}

void LoggingPage::updateCount() {
  const int n = static_cast<int>(logger_->settings().channels.size());
  count_->setText(n == 0 ? tr("Nothing chosen yet") : tr("%n sensor(s) chosen", nullptr, n));
  if (!logger_->running()) startStop_->setEnabled(n > 0);
}

void LoggingPage::updateState() {
  const auto& c = theme::colors();
  const bool on = logger_->running();
  dot_->setStyleSheet(QStringLiteral("background: %1; border-radius: 6px;").arg((on ? c.danger : c.faint).name()));
  state_->setText(on ? tr("Recording") : tr("Not recording"));
  startStop_->setText(on ? tr("Stop recording") : tr("Start recording"));
  startStop_->setObjectName(on ? QString() : QStringLiteral("Primary"));
  startStop_->style()->unpolish(startStop_);
  startStop_->style()->polish(startStop_);
  marker_->setVisible(on);
  settingsBox_->setEnabled(!on);
  list_->setEnabled(!on);
  filter_->setEnabled(!on);
  clear_->setEnabled(!on);
  lockedNote_->setVisible(on);
  error_->setText(logger_->error());
  error_->setVisible(!logger_->error().isEmpty());
  updateCount();
  updateProgress();
}

void LoggingPage::updateProgress() {
  const QString path = QDir::toNativeSeparators(logger_->path());
  if (logger_->running()) {
    const double seconds = static_cast<double>(QDateTime::currentMSecsSinceEpoch() - logger_->startedMsecs()) / 1000.0;
    QString text = tr("Writing to %1").arg(path) + QStringLiteral("\n") +
                   tr("%n row(s)", nullptr, static_cast<int>(logger_->samples())) + QStringLiteral("  ·  ") +
                   fmt::bytes(logger_->fileBytes()) + QStringLiteral("  ·  ") +
                   tr("since %1 (%2)")
                       .arg(QDateTime::fromMSecsSinceEpoch(logger_->startedMsecs()).toString(QStringLiteral("HH:mm")),
                            fmt::duration(seconds));
    if (logger_->filesOpened() > 1) text += QStringLiteral("  ·  ") + tr("file %1").arg(logger_->filesOpened());
    detail_->setText(text);
  } else if (!path.isEmpty() && logger_->error().isEmpty()) {
    detail_->setText(tr("Last file: %1").arg(path) + QStringLiteral("\n") +
                     tr("%n row(s)", nullptr, static_cast<int>(logger_->samples())));
  } else {
    detail_->setText(tr("Readings go to %1, one row every %2 s.")
                         .arg(QDir::toNativeSeparators(logger_->settings().directory))
                         .arg(logger_->settings().interval));
  }
}

void LoggingPage::addMarker() {
  bool ok = false;
  const QString text = QInputDialog::getText(this, tr("Add a marker"), tr("Text written in the log at this moment:"),
                                             QLineEdit::Normal, {}, &ok);
  if (ok) logger_->addMarker(text.trimmed());
}
