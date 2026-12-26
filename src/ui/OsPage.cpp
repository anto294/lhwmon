#include "OsPage.h"

#include <QDateTime>
#include <QFontDatabase>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QTreeWidget>
#include <QVBoxLayout>
#include <algorithm>
#include <cmath>

#include "Format.h"
#include "Sampler.h"
#include "Theme.h"

namespace {

QString q(const std::string& s) { return QString::fromStdString(s); }

QLabel* label(const QString& text, const QColor& color) {
  auto* l = new QLabel(text);
  l->setWordWrap(true);
  l->setStyleSheet(QStringLiteral("color: %1;").arg(color.name()));
  return l;
}

QWidget* tabPage(QVBoxLayout** layout) {
  auto* page = new QWidget;
  auto* v = new QVBoxLayout(page);
  v->setContentsMargins(0, 0, 0, 0);
  v->setSpacing(16);
  *layout = v;
  return page;
}

QString when(int64_t secs) {
  if (secs <= 0) return {};
  return QLocale().toString(QDateTime::fromSecsSinceEpoch(secs), QLocale::ShortFormat);
}

QString colored(const QString& text, const QColor& color) {
  return QStringLiteral("<span style='color:%1'>%2</span>").arg(color.name(), text.toHtmlEscaped());
}

QString link(const std::string& url) {
  if (url.empty()) return {};
  const QString u = q(url).toHtmlEscaped();
  return QStringLiteral("<a href=\"%1\" style=\"color:%2; text-decoration:none;\">%1</a>")
      .arg(u, theme::colors().accent.name());
}

// Sorts numeric columns by value rather than text.
class Item : public QTreeWidgetItem {
 public:
  using QTreeWidgetItem::QTreeWidgetItem;
  bool operator<(const QTreeWidgetItem& other) const override {
    const int col = treeWidget() ? treeWidget()->sortColumn() : 0;
    const QVariant a = data(col, Qt::UserRole), b = other.data(col, Qt::UserRole);
    if (a.isValid() && b.isValid()) return a.toLongLong() < b.toLongLong();
    return QString::localeAwareCompare(text(col), other.text(col)) < 0;
  }
};

QTreeWidget* table(const QStringList& headers) {
  auto* t = new QTreeWidget;
  t->setHeaderLabels(headers);
  t->setRootIsDecorated(false);
  t->setUniformRowHeights(true);
  t->setAlternatingRowColors(false);
  t->setSelectionMode(QAbstractItemView::SingleSelection);
  t->header()->setStretchLastSection(true);
  t->header()->setSectionResizeMode(QHeaderView::Interactive);
  return t;
}

}  // namespace

OsPage::OsPage(const SystemProfile& profile, QWidget* parent) : TabbedPage(parent), profile_(profile) {
  addTab(QStringLiteral("overview"), tr("Overview"), buildOverview());
  kernelTab_ = addTab(QStringLiteral("kernel"), tr("Kernel"), buildKernel());
  modulesTab_ = addTab(QStringLiteral("modules"), tr("Modules"), buildModules(), true);
  bootsTab_ = addTab(QStringLiteral("boots"), tr("Boots"), buildBoots(), true);
  setExpert(false);
}

void OsPage::setExpert(bool expert) {
  setTabVisible(kernelTab_, expert);
  setTabVisible(modulesTab_, expert);
  setTabVisible(bootsTab_, expert);
}

// ---- Names ---------------------------------------------------------------------

QString OsPage::taintText(int bit) {
  switch (bit) {
    case 0:
      return tr("A proprietary module is loaded");
    case 1:
      return tr("A module was loaded by force");
    case 2:
      return tr("The system is outside the processor's specification");
    case 3:
      return tr("A module was unloaded by force");
    case 4:
      return tr("The processor reported a hardware error (machine check)");
    case 5:
      return tr("A bad memory page was found");
    case 6:
      return tr("Tainted on request of a user program");
    case 7:
      return tr("The kernel hit a serious error (oops) and kept running");
    case 8:
      return tr("An ACPI table was replaced");
    case 9:
      return tr("The kernel logged a warning");
    case 10:
      return tr("A staging (unfinished) driver is loaded");
    case 11:
      return tr("A firmware bug is being worked around");
    case 12:
      return tr("A module from outside the kernel source is loaded");
    case 13:
      return tr("An unsigned module is loaded");
    case 14:
      return tr("A processor core locked up for a while (soft lockup)");
    case 15:
      return tr("The kernel was patched while running (live patch)");
    case 16:
      return tr("Marked by the distribution");
    case 17:
      return tr("Built with structure randomisation");
    case 18:
      return tr("A test module is loaded");
    case 19:
      return tr("A device was changed through a firmware control interface");
    case 20:
      return tr("A driver was forced onto a device it is not made for");
    default:
      return tr("Unknown flag %1").arg(bit);
  }
}

QString OsPage::parameterText(const std::string& name) {
  static const std::vector<std::pair<const char*, const char*>> known = {
      {"BOOT_IMAGE", QT_TR_NOOP("The kernel file the boot loader started")},
      {"initrd", QT_TR_NOOP("The initial RAM disk")},
      {"root", QT_TR_NOOP("The partition the system starts from")},
      {"rootflags", QT_TR_NOOP("Mount options for the system partition")},
      {"rootfstype", QT_TR_NOOP("File system of the system partition")},
      {"ro", QT_TR_NOOP("Mount the system partition read-only at first")},
      {"rw", QT_TR_NOOP("Mount the system partition writable")},
      {"quiet", QT_TR_NOOP("Fewer messages during boot")},
      {"splash", QT_TR_NOOP("Show a boot animation")},
      {"loglevel", QT_TR_NOOP("How much the kernel prints to the console")},
      {"resume", QT_TR_NOOP("Where hibernation saves memory")},
      {"resume_offset", QT_TR_NOOP("Position of the hibernation file")},
      {"mitigations", QT_TR_NOOP("Processor vulnerability protections")},
      {"nowatchdog", QT_TR_NOOP("Turns the lockup watchdog off")},
      {"nmi_watchdog", QT_TR_NOOP("Lockup watchdog")},
      {"zswap.enabled", QT_TR_NOOP("Compressed swap cache in memory")},
      {"nvidia-drm.modeset", QT_TR_NOOP("NVIDIA kernel mode setting (needed for Wayland)")},
      {"nvidia_drm.modeset", QT_TR_NOOP("NVIDIA kernel mode setting (needed for Wayland)")},
      {"nvidia-drm.fbdev", QT_TR_NOOP("NVIDIA console on the graphics card")},
      {"nvidia_drm.fbdev", QT_TR_NOOP("NVIDIA console on the graphics card")},
      {"amd_pstate", QT_TR_NOOP("AMD processor frequency driver mode")},
      {"intel_pstate", QT_TR_NOOP("Intel processor frequency driver mode")},
      {"iommu", QT_TR_NOOP("Device memory isolation (IOMMU)")},
      {"amd_iommu", QT_TR_NOOP("AMD device memory isolation (IOMMU)")},
      {"intel_iommu", QT_TR_NOOP("Intel device memory isolation (IOMMU)")},
      {"pcie_aspm", QT_TR_NOOP("PCIe link power saving")},
      {"lockdown", QT_TR_NOOP("Kernel lockdown mode")},
      {"lsm", QT_TR_NOOP("Security modules to start")},
      {"apparmor", QT_TR_NOOP("AppArmor security module")},
      {"selinux", QT_TR_NOOP("SELinux security module")},
      {"cryptdevice", QT_TR_NOOP("Encrypted disk to unlock")},
      {"rd.luks.uuid", QT_TR_NOOP("Encrypted disk to unlock")},
      {"rd.luks.name", QT_TR_NOOP("Encrypted disk to unlock")},
      {"systemd.unit", QT_TR_NOOP("What systemd starts")},
      {"module_blacklist", QT_TR_NOOP("Modules never to load")},
      {"modprobe.blacklist", QT_TR_NOOP("Modules never to load")},
      {"acpi_osi", QT_TR_NOOP("Which operating system the firmware is told it runs")},
      {"acpi_backlight", QT_TR_NOOP("How the screen brightness is controlled")},
      {"mem_sleep_default", QT_TR_NOOP("Default sleep mode")},
      {"preempt", QT_TR_NOOP("How readily the kernel switches tasks")},
      {"threadirqs", QT_TR_NOOP("Interrupts handled in threads")},
      {"nosmt", QT_TR_NOOP("Turns multithreading off")},
      {"isolcpus", QT_TR_NOOP("Cores kept free of ordinary tasks")},
      {"hugepages", QT_TR_NOOP("Large memory pages reserved at boot")},
      {"transparent_hugepage", QT_TR_NOOP("Automatic large memory pages")},
      {"console", QT_TR_NOOP("Where kernel messages go")},
      {"fbcon", QT_TR_NOOP("Text console settings")},
      {"video", QT_TR_NOOP("Display mode for a connector")},
      {"nomodeset", QT_TR_NOOP("Graphics drivers do not set the display mode")},
      {"rd.driver.blacklist", QT_TR_NOOP("Modules not to load early")},
      {"audit", QT_TR_NOOP("Kernel audit log")},
      {"ibt", QT_TR_NOOP("Indirect branch tracking")},
      {"split_lock_detect", QT_TR_NOOP("Split lock detection")},
  };
  for (const auto& [key, text] : known)
    if (name == key) return tr(text);
  return {};
}

QString OsPage::preemptionText(const std::string& model) {
  if (model == "PREEMPT_RT") return tr("Real-time");
  if (model == "PREEMPT_DYNAMIC") return tr("Chosen at boot (dynamic)");
  if (model == "PREEMPT_LAZY") return tr("Lazy");
  if (model == "PREEMPT") return tr("Full (low latency)");
  return tr("None (throughput)");
}

QString OsPage::desktopName(const QString& xdg) {
  QStringList out;
  for (const QString& part : xdg.split(QLatin1Char(':'), Qt::SkipEmptyParts)) {
    const QString p = part.trimmed();
    QString name = p;
    if (p.compare(QLatin1String("KDE"), Qt::CaseInsensitive) == 0)
      name = QStringLiteral("KDE Plasma");
    else if (p.compare(QLatin1String("XFCE"), Qt::CaseInsensitive) == 0)
      name = QStringLiteral("Xfce");
    else if (p == QLatin1String("X-Cinnamon"))
      name = QStringLiteral("Cinnamon");
    if (!out.contains(name)) out << name;
  }
  return out.join(QStringLiteral(" / "));
}

QString OsPage::sessionName(const QString& type) {
  if (type == QLatin1String("wayland")) return QStringLiteral("Wayland");
  if (type == QLatin1String("x11")) return QStringLiteral("X11");
  if (type == QLatin1String("tty")) return tr("Console");
  return type;
}

QString OsPage::packageManagerName(const std::string& m) {
  if (m == "flatpak") return QStringLiteral("Flatpak");
  if (m == "snap") return QStringLiteral("Snap");
  if (m == "dpkg") return QStringLiteral("dpkg / apt");
  return q(m);
}

QString OsPage::taintSummary(uint64_t taint, const std::vector<lhw::KernelModule>& modules) const {
  if (taint == 0) return tr("Clean (not tainted)");
  QStringList what;
  QStringList names;
  for (int bit : lhw::taintBits(taint)) {
    const char letter = lhw::taintLetter(bit);
    if (letter == 'P')
      what << tr("proprietary module");
    else if (letter == 'O')
      what << tr("out-of-tree module");
    else if (letter == 'E')
      what << tr("unsigned module");
    else if (letter == 'W')
      what << tr("a warning was logged");
    else if (letter == 'D')
      what << tr("a kernel error (oops)");
    else if (letter == 'C')
      what << tr("staging driver");
    else
      what << QString(QLatin1Char(letter));
    if (letter == 'P' || letter == 'O' || letter == 'E') {
      for (const auto& m : modules)
        if (m.taint.find(letter) != std::string::npos && !names.contains(q(m.name))) names << q(m.name);
    }
  }
  QString text = tr("Tainted: %1").arg(what.join(QStringLiteral(", ")));
  if (!names.isEmpty()) {
    // The family name is enough: nvidia, nvidia_drm, nvidia_uvm -> nvidia, …
    QStringList shown = names.mid(0, 2);
    text += QStringLiteral(" (%1%2)").arg(shown.join(QStringLiteral(", ")),
                                          names.size() > 2 ? QStringLiteral(", …") : QString());
  }
  return text;
}

// ---- Overview ------------------------------------------------------------------

QWidget* OsPage::buildOverview() {
  const auto& c = theme::colors();
  QVBoxLayout* v = nullptr;
  QWidget* page = tabPage(&v);
  const lhw::OsRelease& os = profile_.os;
  auto* grid = new ResponsiveGrid(400, 2);

  auto* distro = new LiveInfoCard(QStringLiteral("os"), q(os.prettyName));
  if (!os.versionCodename.empty()) distro->setNote(q(os.versionCodename).toHtmlEscaped());
  distro->setRow(QStringLiteral("name"), tr("Name"), q(os.name.empty() ? os.prettyName : os.name));
  QString version = q(os.version.empty() ? os.versionId : os.version);
  if (version.isEmpty() && os.buildId == "rolling") version = tr("Rolling release");
  if (!version.isEmpty()) distro->setRow(QStringLiteral("version"), tr("Version"), version);
  if (!os.variant.empty()) distro->setRow(QStringLiteral("variant"), tr("Edition"), q(os.variant));
  if (!os.idLike.empty()) {
    QStringList based;
    for (const QString& id : q(os.idLike).split(QLatin1Char(' '), Qt::SkipEmptyParts)) {
      QString n = id;
      n[0] = n[0].toUpper();
      based << n;
    }
    distro->setRow(QStringLiteral("like"), tr("Based on"), based.join(QStringLiteral(", ")));
  }
  QStringList pk;
  for (const auto& p : profile_.packages)
    pk << QStringLiteral("%1 %2").arg(QLocale().toString(p.count), packageManagerName(p.manager));
  if (!pk.isEmpty())
    distro->setRow(QStringLiteral("packages"), tr("Installed packages"), pk.join(QStringLiteral(" · ")));
  if (!os.homeUrl.empty()) distro->setRichRow(QStringLiteral("home"), tr("Website"), link(os.homeUrl));
  if (!os.documentationUrl.empty())
    distro->setRichRow(QStringLiteral("docs"), tr("Documentation"), link(os.documentationUrl));
  for (auto* l : distro->findChildren<QLabel*>()) l->setOpenExternalLinks(true);
  grid->addWidget(distro);

  kernelCard_ = new LiveInfoCard(QStringLiteral("chip"), tr("Kernel"));
  kernelCard_->setRow(QStringLiteral("version"), tr("Version"),
                      QStringLiteral("Linux %1 (%2)").arg(q(profile_.kernel.release), profile_.arch).simplified());
  if (!profile_.kernelBuild.date.empty())
    kernelCard_->setRow(QStringLiteral("built"), tr("Built"), q(profile_.kernelBuild.date));
  // Without its build nobody knows: a debug file does not have it.
  if (!profile_.kernelBuild.flags.empty())
    kernelCard_->setRow(QStringLiteral("preempt"), tr("Preemption"), preemptionText(profile_.kernelBuild.preemption()),
                        tr("How readily the kernel interrupts a task for a more urgent one"));
  grid->addWidget(kernelCard_);

  desktopCard_ = new LiveInfoCard(QStringLiteral("summary"), tr("Desktop and session"));
  QString desk = desktopName(QString(profile_.desktop).replace(QStringLiteral(" / "), QStringLiteral(":")));
  if (!profile_.desktopVersion.empty()) desk += QLatin1Char(' ') + q(profile_.desktopVersion);
  if (!desk.trimmed().isEmpty()) desktopCard_->setRow(QStringLiteral("desktop"), tr("Desktop"), desk);
  if (!profile_.session.isEmpty())
    desktopCard_->setRow(QStringLiteral("session"), tr("Display server"), sessionName(profile_.session));
  if (!profile_.kernel.hostname.empty())
    desktopCard_->setRow(QStringLiteral("host"), tr("Computer name"), q(profile_.kernel.hostname));
  const QString lang = qEnvironmentVariable("LANG");
  if (!lang.isEmpty())
    desktopCard_->setRow(
        QStringLiteral("locale"), tr("Language and format"),
        QStringLiteral("%1 (%2)").arg(QLocale(lang.section(QLatin1Char('.'), 0, 0)).nativeLanguageName(), lang));
  if (!profile_.timezone.empty()) desktopCard_->setRow(QStringLiteral("tz"), tr("Time zone"), q(profile_.timezone));
  const QString shell = qEnvironmentVariable("SHELL").section(QLatin1Char('/'), -1);
  if (!shell.isEmpty()) desktopCard_->setRow(QStringLiteral("shell"), tr("Shell"), shell);
  grid->addWidget(desktopCard_);

  runningCard_ = new LiveInfoCard(QStringLiteral("clock"), tr("Running"));
  if (profile_.bootTime > 0) runningCard_->setRow(QStringLiteral("since"), tr("Started"), when(profile_.bootTime));
  if (!profile_.init.name.empty()) {
    QString init = q(profile_.init.name);
    if (!profile_.init.version.empty()) init += QLatin1Char(' ') + q(profile_.init.version);
    runningCard_->setRow(QStringLiteral("init"), tr("Init system"), init,
                         tr("The first program the kernel starts; it starts everything else"));
  }
  grid->addWidget(runningCard_);
  v->addWidget(grid);
  v->addWidget(label(tr("Nothing here needs administrator access."), c.faint));
  v->addStretch(1);
  return page;
}

// ---- Kernel --------------------------------------------------------------------

QWidget* OsPage::buildKernel() {
  const auto& c = theme::colors();
  QVBoxLayout* v = nullptr;
  QWidget* page = tabPage(&v);
  const lhw::KernelBuild& b = profile_.kernelBuild;

  auto* cmd = new SectionCard(QStringLiteral("os"), tr("Command line"));
  cmd->setNote(tr("what the boot loader passed to the kernel"));
  auto* line = new QLabel(q(profile_.commandLine));
  line->setWordWrap(true);
  line->setTextInteractionFlags(Qt::TextSelectableByMouse);
  line->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
  line->setStyleSheet(QStringLiteral("color: %1;").arg(c.text.name()));
  cmd->body()->addWidget(line);
  auto* params = table({tr("Parameter"), tr("Value"), tr("What it does")});
  params->setSelectionMode(QAbstractItemView::NoSelection);
  for (const std::string& p : lhw::splitCommandLine(profile_.commandLine)) {
    const size_t eq = p.find('=');
    const std::string name = p.substr(0, eq);
    auto* item = new QTreeWidgetItem(
        params, {q(name), eq == std::string::npos ? QString() : q(p.substr(eq + 1)), parameterText(name)});
    item->setForeground(2, c.muted);
    item->setToolTip(1, item->text(1));
  }
  params->resizeColumnToContents(0);
  params->resizeColumnToContents(1);
  params->setColumnWidth(1, std::min(360, std::max(120, params->columnWidth(1) + 16)));
  const int rows = params->topLevelItemCount();
  params->setFixedHeight(std::min(480, params->header()->sizeHint().height() + std::max(1, rows) * 30 + 8));
  params->setVerticalScrollBarPolicy(rows > 17 ? Qt::ScrollBarAsNeeded : Qt::ScrollBarAlwaysOff);
  cmd->body()->addWidget(params);
  v->addWidget(cmd);

  auto* grid = new ResponsiveGrid(400, 2);
  auto* build = new LiveInfoCard(QStringLiteral("chip"), tr("Build"));
  if (!profile_.kernel.release.empty())
    build->setRow(QStringLiteral("release"), tr("Release"), q(profile_.kernel.release));
  build->setRow(QStringLiteral("arch"), tr("Architecture"), profile_.arch);
  if (!b.date.empty()) build->setRow(QStringLiteral("date"), tr("Built"), q(b.date));
  if (b.number > 0) build->setRow(QStringLiteral("number"), tr("Build number"), QStringLiteral("#%1").arg(b.number));
  if (!b.builder.empty()) build->setRow(QStringLiteral("builder"), tr("Built by"), q(b.builder));
  if (!b.compiler.empty()) build->setRow(QStringLiteral("cc"), tr("Compiler"), q(b.compiler));
  if (!b.linker.empty()) build->setRow(QStringLiteral("ld"), tr("Linker"), q(b.linker));
  if (!b.flags.empty()) build->setRow(QStringLiteral("flags"), tr("Options"), q(b.flags));
  if (!b.flags.empty()) build->setRow(QStringLiteral("preempt"), tr("Preemption"), preemptionText(b.preemption()));
  grid->addWidget(build);

  securityCard_ = new LiveInfoCard(QStringLiteral("shield"), tr("Security"));
  grid->addWidget(securityCard_);
  v->addWidget(grid);
  v->addStretch(1);
  return page;
}

void OsPage::fillSecurity() {
  const lhw::KernelSecurity& sec = profile_.security;
  securityCard_->clearMarks();
  if (!sec.lockdown.empty()) {
    QString l = q(sec.lockdown);
    if (sec.lockdown == "none")
      l = tr("Off");
    else if (sec.lockdown == "integrity")
      l = tr("Integrity: the running kernel cannot be changed");
    else if (sec.lockdown == "confidentiality")
      l = tr("Confidentiality: kernel memory cannot be read either");
    securityCard_->setRow(QStringLiteral("lockdown"), tr("Lockdown"), l,
                          tr("Stops even the administrator from changing the running kernel"));
  }
  if (!sec.lsms.empty()) {
    QStringList l;
    for (const auto& m : sec.lsms) l << q(m);
    securityCard_->setRow(QStringLiteral("lsm"), tr("Security modules"), l.join(QStringLiteral(", ")));
  }
  for (int bit : lhw::taintBits(taint_))
    securityCard_->setRow(QStringLiteral("taint%1").arg(bit), tr("Taint %1").arg(QChar(lhw::taintLetter(bit))),
                          taintText(bit));
  if (taint_ == 0) securityCard_->setRow(QStringLiteral("taint"), tr("Taint"), tr("None"));
  securityCard_->hideUnmarked();
}

// ---- Modules -------------------------------------------------------------------

QWidget* OsPage::buildModules() {
  const auto& c = theme::colors();
  QVBoxLayout* v = nullptr;
  QWidget* page = tabPage(&v);
  v->setSpacing(10);
  auto* top = new QHBoxLayout;
  filter_ = new QLineEdit;
  filter_->setPlaceholderText(tr("Filter by name"));
  filter_->setClearButtonEnabled(true);
  filter_->setMaximumWidth(320);
  connect(filter_, &QLineEdit::textChanged, this, &OsPage::applyFilter);
  top->addWidget(filter_);
  moduleCount_ = label({}, c.muted);
  top->addWidget(moduleCount_, 1);
  v->addLayout(top);
  modules_ = table({tr("Module"), tr("Size"), tr("Users"), tr("Used by"), tr("Version"), tr("Flags")});
  modules_->setSortingEnabled(true);
  modules_->sortByColumn(0, Qt::AscendingOrder);
  // Who uses it can be a long list: it gets what the others leave.
  modules_->header()->setStretchLastSection(false);
  modules_->header()->setSectionResizeMode(3, QHeaderView::Stretch);
  v->addWidget(modules_, 1);
  v->addWidget(
      label(tr("Flags: P proprietary, O from outside the kernel source, E unsigned, C staging driver."), c.faint));
  return page;
}

void OsPage::fillModules(const std::vector<lhw::KernelModule>& mods) {
  std::vector<std::string> names;
  names.reserve(mods.size());
  for (const auto& m : mods) names.push_back(m.name + "/" + std::to_string(m.useCount));
  if (names == moduleNames_) return;
  moduleNames_ = std::move(names);
  const auto& c = theme::colors();
  const QString selected = modules_->currentItem() ? modules_->currentItem()->text(0) : QString();
  const KeepScroll scroll(modules_);
  modules_->setSortingEnabled(false);
  modules_->clear();
  for (const auto& m : mods) {
    QStringList users;
    for (const auto& u : m.usedBy) users << q(u);
    auto* item = new Item(modules_, {q(m.name), fmt::bytes(m.size), QString::number(m.useCount),
                                     users.join(QStringLiteral(", ")), q(m.version), q(m.taint)});
    item->setData(1, Qt::UserRole, static_cast<qlonglong>(m.size));
    item->setData(2, Qt::UserRole, m.useCount);
    item->setTextAlignment(1, Qt::AlignRight | Qt::AlignVCenter);
    item->setTextAlignment(2, Qt::AlignRight | Qt::AlignVCenter);
    for (const int col : {0, 3, 4}) item->setToolTip(col, item->text(col));
    if (!m.taint.empty()) item->setForeground(5, c.warn);
    if (m.state != "Live") item->setForeground(0, c.muted);
    if (item->text(0) == selected) modules_->setCurrentItem(item);
  }
  modules_->setSortingEnabled(true);
  if (modules_->columnWidth(0) < 60 || selected.isEmpty()) {
    for (int col : {0, 1, 2, 5}) modules_->resizeColumnToContents(col);
    modules_->setColumnWidth(0, std::min(modules_->columnWidth(0), 200));
    modules_->setColumnWidth(4, 80);
  }
  applyFilter();
}

void OsPage::applyFilter() {
  const QString f = filter_->text().trimmed();
  int shown = 0;
  uint64_t total = 0;
  for (int i = 0; i < modules_->topLevelItemCount(); i++) {
    QTreeWidgetItem* item = modules_->topLevelItem(i);
    const bool match = f.isEmpty() || item->text(0).contains(f, Qt::CaseInsensitive);
    item->setHidden(!match);
    if (match) {
      shown++;
      total += static_cast<uint64_t>(item->data(1, Qt::UserRole).toLongLong());
    }
  }
  const int all = modules_->topLevelItemCount();
  moduleCount_->setText(f.isEmpty() ? tr("%1 modules loaded, %2 in memory").arg(all).arg(fmt::bytes(total))
                                    : tr("%1 of %2 modules").arg(shown).arg(all));
}

// ---- Boots ---------------------------------------------------------------------

QWidget* OsPage::buildBoots() {
  const auto& c = theme::colors();
  QVBoxLayout* v = nullptr;
  QWidget* page = tabPage(&v);
  v->setSpacing(10);
  const auto& boots = profile_.boots;
  if (boots.empty()) {
    v->addWidget(label(tr("No boot history: this system does not keep /var/log/wtmp, or it cannot be read."), c.muted));
    v->addStretch(1);
    return page;
  }
  int unclean = 0, ended = 0;
  for (const auto& b : boots) {
    unclean += b.how == lhw::BootRecord::End::Unclean;
    ended += b.how != lhw::BootRecord::End::Running;
  }
  QString summary = tr("The last %n boot(s).", nullptr, static_cast<int>(boots.size()));
  if (unclean > 0)
    summary += QLatin1Char(' ') + colored(tr("%1 ended without a clean shutdown (power loss, a freeze or a forced "
                                             "power-off).")
                                              .arg(unclean),
                                          c.warn);
  else if (ended > 0)
    summary += QLatin1Char(' ') + tr("All ended with a clean shutdown.");
  auto* top = label(summary, c.muted);
  top->setTextFormat(Qt::RichText);
  v->addWidget(top);

  auto* t = table({tr("Started"), tr("Ended"), tr("Lasted"), tr("How it ended"), tr("Kernel")});
  t->setSelectionMode(QAbstractItemView::NoSelection);
  for (const auto& b : boots) {
    QString ended, how;
    QColor color = c.text;
    double lasted = 0;
    switch (b.how) {
      case lhw::BootRecord::End::Running:
        ended = tr("Running now");
        how = tr("—");
        color = c.accent;
        lasted = static_cast<double>(QDateTime::currentSecsSinceEpoch() - b.start);
        break;
      case lhw::BootRecord::End::Clean:
        ended = when(b.end);
        how = tr("Shut down");
        lasted = static_cast<double>(b.end - b.start);
        break;
      case lhw::BootRecord::End::Unclean:
        ended = tr("after %1").arg(when(b.end));
        how = tr("Not shut down cleanly");
        color = c.warn;
        lasted = static_cast<double>(b.end - b.start);
        break;
    }
    auto* item = new QTreeWidgetItem(t, {when(b.start), ended, fmt::duration(lasted), how, q(b.kernel)});
    if (b.how == lhw::BootRecord::End::Running) runningBoot_ = item;
    item->setForeground(3, color);
    if (b.how == lhw::BootRecord::End::Running) item->setForeground(1, color);
    if (b.how == lhw::BootRecord::End::Unclean)
      item->setToolTip(1, tr("The last sign of life recorded before the next boot"));
  }
  for (int col = 0; col < 4; col++) t->resizeColumnToContents(col);
  for (int col = 0; col < 4; col++) t->setColumnWidth(col, t->columnWidth(col) + 24);
  v->addWidget(t, 1);
  return page;
}

// ---- Live ----------------------------------------------------------------------

void OsPage::onSnapshot(const Snapshot& s) {
  const auto& c = theme::colors();
  kernelCard_->setRow(QStringLiteral("modules"), tr("Modules loaded"), QString::number(s.modules.size()));
  const QString taint = taintSummary(s.taint, s.modules);
  kernelCard_->setRichRow(QStringLiteral("taint"), tr("State"),
                          s.taint == 0 ? colored(taint, c.ok) : colored(taint, c.warn),
                          s.taint == 0 ? QString()
                                       : tr("A tainted kernel works normally; kernel developers just won't look into "
                                            "crash reports from it"));

  if (runningBoot_ && std::isfinite(s.uptime)) runningBoot_->setText(2, fmt::duration(s.uptime));
  if (std::isfinite(s.uptime)) runningCard_->setRow(QStringLiteral("uptime"), tr("Up for"), fmt::duration(s.uptime));
  if (s.load)
    runningCard_->setRow(
        QStringLiteral("load"), tr("Load"),
        QStringLiteral("%1 · %2 · %3")
            .arg(fmt::number(s.load->one, 2), fmt::number(s.load->five, 2), fmt::number(s.load->fifteen, 2)),
        tr("Tasks running or waiting, averaged over 1, 5 and 15 minutes"));
  if (s.load && s.load->total > 0)
    runningCard_->setRow(QStringLiteral("tasks"), tr("Threads"), QLocale().toString(s.load->total));
  if (s.suspend.success >= 0) {
    QString sus = s.suspend.success == 0 ? tr("Not yet since it started")
                                         : tr("%n time(s) since it started", nullptr, s.suspend.success);
    if (s.suspend.failed > 0) sus += QStringLiteral(" · ") + colored(tr("%1 failed").arg(s.suspend.failed), c.warn);
    runningCard_->setRichRow(QStringLiteral("suspend"), tr("Suspended"), sus,
                             s.suspend.lastFailedDevice.empty()
                                 ? QString()
                                 : tr("Last failure caused by %1").arg(q(s.suspend.lastFailedDevice)));
  }
  if (s.clockSync)
    desktopCard_->setRichRow(
        QStringLiteral("clock"), tr("Clock"),
        *s.clockSync ? tr("Synchronised with a time server") : colored(tr("Not synchronised"), c.warn));

  // Security: one row per taint flag, rebuilt only when they change.
  if (s.taint != taint_) {
    taint_ = s.taint;
    fillSecurity();
  }
  fillModules(s.modules);
}
