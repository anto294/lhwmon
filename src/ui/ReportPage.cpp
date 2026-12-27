#include "ReportPage.h"

#include <QApplication>
#include <QCheckBox>
#include <QClipboard>
#include <QComboBox>
#include <QDateTime>
#include <QDesktopServices>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QFontDatabase>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSaveFile>
#include <QScrollBar>
#include <QSettings>
#include <QStandardPaths>
#include <QThread>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>
#include <memory>

#include "AppControl.h"
#include "ReportBuilder.h"
#include "Theme.h"
#include "Widgets.h"

namespace {

QLabel* faint(const QString& text) {
  auto* l = new QLabel(text);
  l->setWordWrap(true);
  l->setStyleSheet(QStringLiteral("color: %1;").arg(theme::colors().muted.name()));
  return l;
}

const char* extensionOf(lhw::ReportFormat f) {
  switch (f) {
    case lhw::ReportFormat::Html:
      return "html";
    case lhw::ReportFormat::Json:
      return "json";
    case lhw::ReportFormat::Text:
      break;
  }
  return "txt";
}

// Where the last file was saved; the documents, to begin with.
QString lastFolder() {
  QString last = QSettings().value(QStringLiteral("report/folder")).toString();
  if (!last.isEmpty() && QDir(last).exists()) return last;
  return app::startFolder(QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation));
}

}  // namespace

ReportPage::ReportPage(Maker make, DebugMaker debugFile, QWidget* parent)
    : QWidget(parent), make_(std::move(make)), debugFile_(std::move(debugFile)) {
  const auto& c = theme::colors();
  auto* v = new QVBoxLayout(this);
  v->setContentsMargins(0, 0, 0, 0);
  v->setSpacing(16);

  auto* card = new SectionCard(QStringLiteral("report"), tr("Create a report"));
  card->body()->addWidget(
      faint(tr("Everything lhwmon shows, in one file: to keep a record of this machine, or to send to someone "
               "helping you with it. Live values are the latest readings.")));

  auto* g = new QGridLayout;
  g->setHorizontalSpacing(12);
  g->setVerticalSpacing(10);
  g->setColumnStretch(1, 1);
  auto* formatLabel = new QLabel(tr("Format"));
  formatLabel->setStyleSheet(QStringLiteral("color: %1;").arg(c.muted.name()));
  format_ = new QComboBox;
  format_->addItem(tr("Web page (HTML)"));
  format_->addItem(tr("Plain text"));
  format_->addItem(tr("JSON (scripts)"));
  format_->setToolTip(tr("HTML opens in any browser; plain text suits a forum post or an email; JSON is for programs"));
  g->addWidget(formatLabel, 0, 0);
  g->addWidget(format_, 0, 1, Qt::AlignLeft);
  privacy_ = new WrapCheckBox(tr("Leave out serial numbers, MAC addresses and other identifiers"));
  privacy_->setToolTip(
      tr("Hides serial numbers, MAC addresses, UUIDs, the host name, network addresses and the Wi-Fi network name. "
         "Turn it off only for a report you keep for yourself."));
  g->addWidget(privacy_, 1, 0, 1, 2);
  card->body()->addLayout(g);

  partsBox_ = new QWidget;
  auto* pv = new QVBoxLayout(partsBox_);
  pv->setContentsMargins(0, 6, 0, 0);
  pv->setSpacing(6);
  auto* partsLabel = new QLabel(tr("Include"));
  partsLabel->setStyleSheet(QStringLiteral("color: %1;").arg(c.muted.name()));
  pv->addWidget(partsLabel);
  auto* pg = new QGridLayout;
  pg->setHorizontalSpacing(18);
  pg->setVerticalSpacing(4);
  const auto all = ReportBuilder::parts();
  for (int i = 0; i < all.size(); i++) {
    auto* box = new QCheckBox(all[i].title);
    box->setProperty("part", all[i].key);
    box->setChecked(true);
    pg->addWidget(box, i / 4, i % 4);
    parts_ << box;
  }
  pv->addLayout(pg);
  card->body()->addWidget(partsBox_);

  auto* buttons = new QHBoxLayout;
  buttons->setSpacing(8);
  auto* save = new QPushButton(tr("Save…"));
  save->setDefault(true);
  save->setCursor(Qt::PointingHandCursor);
  copy_ = new QPushButton(tr("Copy"));
  copy_->setCursor(Qt::PointingHandCursor);
  copy_->setToolTip(tr("Copies the report, to paste into a message or a forum post"));
  buttons->addWidget(save);
  buttons->addWidget(copy_);
  status_ = new QLabel;
  status_->setStyleSheet(QStringLiteral("color: %1;").arg(c.muted.name()));
  status_->setTextFormat(Qt::RichText);
  status_->setTextInteractionFlags(Qt::LinksAccessibleByMouse);
  status_->setOpenExternalLinks(false);
  buttons->addWidget(status_, 1);
  card->body()->addLayout(buttons);
  v->addWidget(card);

  auto* debug = new SectionCard(QStringLiteral("diagnose"), tr("Something wrong? A debug file"));
  debug->body()->addWidget(
      faint(tr("A reading missing, wrong or with an odd name? This file holds what the system says about the hardware, "
               "so that the problem can be seen without having this computer. Attach it to your report on GitHub: "
               "lhwmon sends nothing by itself. Serial numbers, addresses and names are left out; it is plain text, "
               "so you can read it first.")));
  auto* dh = new QHBoxLayout;
  dh->setSpacing(8);
  debugButton_ = new QPushButton(tr("Save debug file…"));
  debugButton_->setCursor(Qt::PointingHandCursor);
  auto* issue = new QPushButton(tr("Report a problem"));
  issue->setCursor(Qt::PointingHandCursor);
  issue->setToolTip(tr("Opens the project's page on GitHub in the browser"));
  debugStatus_ = new QLabel;
  debugStatus_->setStyleSheet(QStringLiteral("color: %1;").arg(c.muted.name()));
  debugStatus_->setTextFormat(Qt::RichText);
  debugStatus_->setTextInteractionFlags(Qt::LinksAccessibleByMouse);
  debugStatus_->setWordWrap(true);
  dh->addWidget(debugButton_);
  dh->addWidget(issue);
  dh->addWidget(debugStatus_, 1);
  debug->body()->addLayout(dh);
  v->addWidget(debug);
  connect(debugButton_, &QPushButton::clicked, this, &ReportPage::saveDebugFile);
  connect(issue, &QPushButton::clicked, this, [] {
    QDesktopServices::openUrl(QUrl(QStringLiteral("https://github.com/anto294/lhwmon/issues/new/choose")));
  });
  connect(debugStatus_, &QLabel::linkActivated, this,
          [](const QString& link) { QDesktopServices::openUrl(QUrl::fromLocalFile(link)); });

  auto* previewCard = new SectionCard(QStringLiteral("search"), tr("Preview"));
  previewCard_ = previewCard;
  preview_ = new QPlainTextEdit;
  preview_->setReadOnly(true);
  preview_->setLineWrapMode(QPlainTextEdit::NoWrap);
  preview_->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
  preview_->setMinimumHeight(420);
  auto* refresh = new QPushButton(tr("Update"));
  refresh->setCursor(Qt::PointingHandCursor);
  refresh->setToolTip(tr("Takes the latest readings"));
  auto* ph = new QHBoxLayout;
  ph->addWidget(faint(tr("Exactly what will be saved.")), 1);
  ph->addWidget(refresh);
  previewCard->body()->addLayout(ph);
  previewCard->body()->addWidget(preview_);
  v->addWidget(previewCard);
  v->addStretch(1);

  QSettings settings;
  format_->setCurrentIndex(qBound(0, settings.value(QStringLiteral("report/format"), 0).toInt(), 2));
  privacy_->setChecked(settings.value(QStringLiteral("report/private"), true).toBool());

  connect(save, &QPushButton::clicked, this, &ReportPage::save);
  connect(copy_, &QPushButton::clicked, this, [this] {
    QApplication::clipboard()->setText(render());
    copy_->setText(tr("Copied"));
    QTimer::singleShot(1500, copy_, [this] { copy_->setText(tr("Copy")); });
  });
  connect(status_, &QLabel::linkActivated, this,
          [](const QString& link) { QDesktopServices::openUrl(QUrl::fromLocalFile(link)); });
  connect(refresh, &QPushButton::clicked, this, &ReportPage::updatePreview);
  connect(format_, qOverload<int>(&QComboBox::currentIndexChanged), this, [this] {
    saveSettings();
    updatePreview();
  });
  connect(privacy_, &QCheckBox::toggled, this, [this] {
    saveSettings();
    updatePreview();
  });
  for (auto* box : parts_) connect(box, &QCheckBox::toggled, this, &ReportPage::updatePreview);
  setExpert(false);
}

void ReportPage::setExpert(bool expert) {
  expert_ = expert;
  partsBox_->setVisible(expert);
  previewCard_->setVisible(expert);
  if (expert) {
    // The preview is built when it is first seen, and on request: a report
    // reads every page's data.
    QTimer::singleShot(0, this, &ReportPage::updatePreview);
  }
}

lhw::ReportFormat ReportPage::format() const {
  switch (format_->currentIndex()) {
    case 1:
      return lhw::ReportFormat::Text;
    case 2:
      return lhw::ReportFormat::Json;
    default:
      return lhw::ReportFormat::Html;
  }
}

QStringList ReportPage::selectedParts() const {
  QStringList keys;
  // Basic mode has no choice of parts: the whole report.
  if (!expert_) return keys;
  for (auto* box : parts_)
    if (box->isChecked()) keys << box->property("part").toString();
  if (keys.isEmpty()) keys << QStringLiteral("none");
  return keys;
}

QString ReportPage::render() const {
  return QString::fromStdString(
      lhw::renderReport(make_(selectedParts()), format(), ReportBuilder::options(privacy_->isChecked())));
}

void ReportPage::updatePreview() {
  if (!expert_ || !isVisible()) return;
  const int scroll = preview_->verticalScrollBar() ? preview_->verticalScrollBar()->value() : 0;
  preview_->setPlainText(render());
  if (preview_->verticalScrollBar()) preview_->verticalScrollBar()->setValue(scroll);
}

void ReportPage::saveSettings() const {
  QSettings settings;
  settings.setValue(QStringLiteral("report/format"), format_->currentIndex());
  settings.setValue(QStringLiteral("report/private"), privacy_->isChecked());
}

void ReportPage::save() {
  QSettings settings;
  const QString ext = QString::fromLatin1(extensionOf(format()));
  const QString dir = lastFolder();
  const QString name = QStringLiteral("lhwmon-report-%1.%2")
                           .arg(QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd-HHmm")), ext);
  QString filter;
  switch (format()) {
    case lhw::ReportFormat::Html:
      filter = tr("Web pages (*.html *.htm)");
      break;
    case lhw::ReportFormat::Text:
      filter = tr("Text files (*.txt)");
      break;
    case lhw::ReportFormat::Json:
      filter = tr("JSON files (*.json)");
      break;
  }
  QString file = QFileDialog::getSaveFileName(this, tr("Save report"), QDir(dir).filePath(name), filter);
  if (file.isEmpty()) return;
  if (QFileInfo(file).suffix().isEmpty()) file += QLatin1Char('.') + ext;
  QSaveFile out(file);
  const QByteArray data = render().toUtf8();
  if (!out.open(QIODevice::WriteOnly) || out.write(data) != data.size() || !out.commit()) {
    status_->setText(tr("Could not save %1: %2").arg(file.toHtmlEscaped(), out.errorString().toHtmlEscaped()));
    return;
  }
  settings.setValue(QStringLiteral("report/folder"), QFileInfo(file).absolutePath());
  status_->setText(
      tr("Saved as %1. <a href=\"%2\">Open</a>").arg(QFileInfo(file).fileName().toHtmlEscaped(), file.toHtmlEscaped()));
}

void ReportPage::saveDebugFile() {
  const QString dir = lastFolder();
  const QString name =
      QStringLiteral("lhwmon-debug-%1.txt").arg(QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd-HHmm")));
  QString file =
      QFileDialog::getSaveFileName(this, tr("Save debug file"), QDir(dir).filePath(name), tr("Text files (*.txt)"));
  if (file.isEmpty()) return;
  if (QFileInfo(file).suffix().isEmpty()) file += QStringLiteral(".txt");  // what GitHub accepts
  debugButton_->setEnabled(false);
  debugStatus_->setText(tr("Reading the hardware…"));
  // Some sensors and memory modules take their time to answer.
  auto text = std::make_shared<std::string>();
  QThread* worker = QThread::create([make = debugFile_, text] { *text = make(); });
  connect(worker, &QThread::finished, worker, &QObject::deleteLater);
  connect(worker, &QThread::finished, this, [this, file, text] {
    debugButton_->setEnabled(true);
    QSaveFile out(file);
    const QByteArray data = QByteArray::fromStdString(*text);
    if (!out.open(QIODevice::WriteOnly) || out.write(data) != data.size() || !out.commit()) {
      debugStatus_->setText(tr("Could not save %1: %2").arg(file.toHtmlEscaped(), out.errorString().toHtmlEscaped()));
      return;
    }
    debugStatus_->setText(tr("Saved as %1. <a href=\"%2\">Open</a>")
                              .arg(QFileInfo(file).fileName().toHtmlEscaped(), file.toHtmlEscaped()));
  });
  worker->start();
}
