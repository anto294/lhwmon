#include "AboutDialog.h"

#include <QApplication>
#include <QClipboard>
#include <QDesktopServices>
#include <QDir>
#include <QGridLayout>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>
#include <QPushButton>
#include <QSettings>
#include <QSysInfo>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>

#include "Icons.h"
#include "Theme.h"
#include "Widgets.h"

namespace {

QString projectUrl(const char* path = "") {
  return QStringLiteral("https://github.com/anto294/lhwmon") + QLatin1String(path);
}

QString compilerName() {
#if defined(__clang__)
  return QStringLiteral("Clang %1.%2").arg(__clang_major__).arg(__clang_minor__);
#elif defined(__GNUC__)
  return QStringLiteral("GCC %1.%2").arg(__GNUC__).arg(__GNUC_MINOR__);
#else
  return QString();
#endif
}

QString sessionName() {
  QString platform = QGuiApplication::platformName();
  if (platform == QLatin1String("wayland")) return QStringLiteral("Wayland");
  if (platform == QLatin1String("xcb")) return QStringLiteral("X11");
  return platform;
}

QString home(QString path) {
  const QString h = QDir::homePath();
  if (path.startsWith(h)) path.replace(0, h.size(), QStringLiteral("~"));
  return QDir::toNativeSeparators(path);
}

}  // namespace

QString AboutDialog::systemDetails() {
  QString desktop = qEnvironmentVariable("XDG_CURRENT_DESKTOP").replace(QLatin1Char(':'), QStringLiteral(" / "));
  QStringList lines;
  lines << QStringLiteral("lhwmon %1 (%2)").arg(QApplication::applicationVersion(), QSysInfo::buildCpuArchitecture());
  lines << QStringLiteral("Qt %1 (built with %2), %3")
               .arg(QString::fromLatin1(qVersion()), QStringLiteral(QT_VERSION_STR), compilerName());
  lines << QStringLiteral("%1, Linux %2").arg(QSysInfo::prettyProductName(), QSysInfo::kernelVersion());
  lines
      << QStringLiteral("%1 on %2").arg(desktop.isEmpty() ? QStringLiteral("unknown desktop") : desktop, sessionName());
  return lines.join(QLatin1Char('\n'));
}

AboutDialog::AboutDialog(QWidget* parent) : QDialog(parent) {
  const auto& c = theme::colors();
  setWindowTitle(tr("About lhwmon"));
  setModal(true);
  setMinimumWidth(560);
  auto* v = new QVBoxLayout(this);
  v->setContentsMargins(26, 24, 26, 20);
  v->setSpacing(16);

  // Who and what.
  auto* head = new QHBoxLayout;
  head->setSpacing(16);
  auto* logo = new QLabel;
  logo->setPixmap(QIcon(QStringLiteral(":/icons/app.svg")).pixmap(64, 64));
  logo->setAlignment(Qt::AlignTop);
  head->addWidget(logo);
  auto* titles = new QVBoxLayout;
  titles->setSpacing(3);
  auto* name = new QLabel(QStringLiteral("lhwmon"));
  QFont f = name->font();
  f.setPointSizeF(f.pointSizeF() * 1.8);
  f.setBold(true);
  name->setFont(f);
  auto* tagline = new QLabel(tr("Linux hardware monitor"));
  tagline->setStyleSheet(QStringLiteral("color: %1;").arg(c.accent.name()));
  auto* version = new QLabel(tr("Version %1").arg(QApplication::applicationVersion()));
  version->setStyleSheet(QStringLiteral("color: %1;").arg(c.muted.name()));
  titles->addWidget(name);
  titles->addWidget(tagline);
  titles->addWidget(version);
  titles->addStretch(1);
  head->addLayout(titles, 1);
  v->addLayout(head);

  auto* blurb = new QLabel(
      tr("System information and live hardware sensors in one place: temperatures, fans, voltages, power, clocks "
         "and loads, with graphs, logging, alerts and fan control. It reads what the kernel already offers, so it "
         "needs no root access and no extra packages."));
  blurb->setWordWrap(true);
  blurb->setStyleSheet(QStringLiteral("color: %1;").arg(c.text.name()));
  v->addWidget(blurb);

  // Details.
  auto* details = new Card;
  auto* g = new QGridLayout(details);
  g->setContentsMargins(16, 12, 16, 12);
  g->setHorizontalSpacing(16);
  g->setVerticalSpacing(7);
  g->setColumnStretch(1, 1);
  int row = 0;
  const auto addRow = [&](const QString& field, const QString& value) {
    auto* l = new QLabel(field);
    l->setStyleSheet(QStringLiteral("color: %1;").arg(c.muted.name()));
    auto* r = new QLabel(value);
    r->setTextInteractionFlags(Qt::TextSelectableByMouse);
    r->setWordWrap(true);
    g->addWidget(l, row, 0, Qt::AlignTop);
    g->addWidget(r, row++, 1);
  };
  addRow(tr("Build"), QStringLiteral("%1 · Qt %2 · %3")
                          .arg(QSysInfo::buildCpuArchitecture(), QString::fromLatin1(qVersion()), compilerName()));
  addRow(tr("System"), QStringLiteral("%1 · Linux %2").arg(QSysInfo::prettyProductName(), QSysInfo::kernelVersion()));
  QString desktop = qEnvironmentVariable("XDG_CURRENT_DESKTOP").replace(QLatin1Char(':'), QStringLiteral(" / "));
  addRow(tr("Desktop"), desktop.isEmpty() ? sessionName() : QStringLiteral("%1 · %2").arg(desktop, sessionName()));
  addRow(tr("Settings"), home(QSettings().fileName()));
  addRow(tr("Licence"), tr("GNU GPL version 3 or later: free to use, study, share and change"));
  addRow(
      tr("Credits"),
      tr("Built with Qt. Device names from the pci.ids and usb.ids databases; board sensor profiles from lm-sensors."));
  v->addWidget(details);

  // Links.
  const auto linkButton = [&](const QString& icon, const QString& text, const QString& tip, const QString& url,
                              const QColor& tint) {
    auto* b = new QPushButton(QIcon(icons::pixmap(icon, tint, 16, devicePixelRatioF())), text);
    b->setToolTip(tip + QStringLiteral("\n") + url);
    b->setCursor(Qt::PointingHandCursor);
    connect(b, &QPushButton::clicked, this, [url] { QDesktopServices::openUrl(QUrl(url)); });
    return b;
  };
  auto* links = new QGridLayout;
  links->setHorizontalSpacing(8);
  links->setVerticalSpacing(8);
  links->addWidget(
      linkButton(QStringLiteral("link"), tr("Website"), tr("The project's page on GitHub"), projectUrl(), c.muted), 0,
      0);
  links->addWidget(
      linkButton(QStringLiteral("bell"), tr("Report a problem"),
                 tr("Open an issue; \"Copy system details\" gives what it should say"), projectUrl("/issues"), c.muted),
      0, 1);
  links->addWidget(linkButton(QStringLiteral("clock"), tr("What's new"), tr("Releases and their notes"),
                              projectUrl("/releases"), c.muted),
                   0, 2);
  v->addLayout(links);

  // Support.
  auto* support = new Card;
  auto* sl = new QHBoxLayout(support);
  sl->setContentsMargins(16, 12, 12, 12);
  sl->setSpacing(12);
  auto* heart = new QLabel;
  heart->setPixmap(icons::pixmap(QStringLiteral("heart"), c.pink, 22, devicePixelRatioF()));
  sl->addWidget(heart, 0, Qt::AlignTop);
  auto* supportText = new QLabel(
      tr("<b>Support the developer</b><br>lhwmon is free and made in spare time. If it is useful to you, a star on "
         "GitHub helps others find it, and the Sponsor button there is the way to support its development."));
  supportText->setWordWrap(true);
  sl->addWidget(supportText, 1);
  auto* star = linkButton(QStringLiteral("star"), tr("Star and support"), tr("The project's page on GitHub"),
                          projectUrl(), c.window);
  star->setObjectName(QStringLiteral("Primary"));
  sl->addWidget(star, 0, Qt::AlignVCenter);
  v->addWidget(support);

  // Bottom row.
  auto* bottom = new QHBoxLayout;
  auto* copy = new QPushButton(tr("Copy system details"));
  copy->setToolTip(tr("Version, Qt, system and desktop, for a bug report"));
  connect(copy, &QPushButton::clicked, this, [copy] {
    QGuiApplication::clipboard()->setText(systemDetails());
    copy->setText(tr("Copied"));
    QTimer::singleShot(1500, copy, [copy] { copy->setText(tr("Copy system details")); });
  });
  bottom->addWidget(copy);
  bottom->addStretch(1);
  auto* close = new QPushButton(tr("Close"));
  close->setDefault(true);
  connect(close, &QPushButton::clicked, this, &QDialog::accept);
  bottom->addWidget(close);
  v->addLayout(bottom);
}
