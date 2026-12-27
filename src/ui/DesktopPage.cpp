#include "DesktopPage.h"

#include <QCheckBox>
#include <QComboBox>
#include <QGridLayout>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QSpinBox>
#include <QStyle>
#include <QVBoxLayout>

#include "ChannelPicker.h"
#include "Channels.h"
#include "Desktop.h"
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

DesktopPage::DesktopPage(ChannelCatalog* catalog, DesktopManager* desktop, QWidget* parent)
    : QWidget(parent), catalog_(catalog), desktop_(desktop) {
  const auto& c = theme::colors();
  auto* h = new QHBoxLayout(this);
  h->setContentsMargins(0, 0, 0, 0);
  h->setSpacing(16);

  // What the panel shows.
  auto* channels = new SectionCard(QStringLiteral("sensors"), tr("What the panel shows"));
  picker_ = new ChannelPicker(catalog_);
  channels->body()->addWidget(picker_, 1);
  channels->body()->addWidget(faintLabel(tr("The same readings are listed when you hover the tray icon.")));
  h->addWidget(channels, 1);

  auto* right = new QVBoxLayout;
  right->setSpacing(16);
  const auto grid = [] {
    auto* g = new QGridLayout;
    g->setContentsMargins(0, 0, 0, 0);
    g->setHorizontalSpacing(12);
    g->setVerticalSpacing(10);
    g->setColumnStretch(1, 1);
    return g;
  };
  const auto label = [&c](const QString& text) {
    auto* l = new QLabel(text);
    l->setStyleSheet(QStringLiteral("color: %1;").arg(c.muted.name()));
    return l;
  };

  // Tray.
  auto* trayCard = new SectionCard(QStringLiteral("tray"), tr("Tray"));
  auto* tg = grid();
  int row = 0;
  tray_ = new WrapCheckBox(tr("Show an icon in the tray"));
  tg->addWidget(tray_, row++, 0, 1, 2);
  auto* iconRow = new QWidget;
  auto* il = new QHBoxLayout(iconRow);
  il->setContentsMargins(0, 0, 0, 0);
  il->setSpacing(8);
  trayChannel_ = new QComboBox;
  trayChannel_->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);  // names can be long
  trayChannel_->setMinimumContentsLength(10);
  trayChannel_->setToolTip(tr("The tray icon shows this reading, and turns red while an alert is raised"));
  trayPreview_ = new QLabel;
  trayPreview_->setFixedSize(24, 24);
  il->addWidget(trayChannel_, 1);
  il->addWidget(trayPreview_);
  tg->addWidget(label(tr("Icon shows")), row, 0);
  tg->addWidget(iconRow, row++, 1);
  closeToTray_ = new WrapCheckBox(tr("Closing the window keeps lhwmon in the tray"));
  closeToTray_->setToolTip(tr("Alerts, recording and the panel go on; quit from the tray menu"));
  tg->addWidget(closeToTray_, row++, 0, 1, 2);
  startInTray_ = new WrapCheckBox(tr("Start in the tray, without the window"));
  tg->addWidget(startInTray_, row++, 0, 1, 2);
  trayCard->body()->addLayout(tg);
  noTray_ = faintLabel(tr("This desktop shows no tray. On GNOME the AppIndicator extension adds one."));
  trayCard->body()->addWidget(noTray_);
  right->addWidget(trayCard);

  // Panel.
  auto* panelCard = new SectionCard(QStringLiteral("panel"), tr("Compact panel"));
  panelCard->body()->addWidget(
      faintLabel(tr("A small window with the chosen readings, to keep in a corner of the screen. Drag it anywhere; "
                    "double click opens lhwmon, right click shows its options.")));
  panelButton_ = new QPushButton;
  panelButton_->setCursor(Qt::PointingHandCursor);
  auto* buttonRow = new QHBoxLayout;
  buttonRow->addWidget(panelButton_);
  buttonRow->addStretch(1);
  panelCard->body()->addLayout(buttonRow);
  auto* pg = grid();
  row = 0;
  onTop_ = new WrapCheckBox(tr("Always on top of other windows"));
  pg->addWidget(onTop_, row++, 0, 1, 2);
  const auto addRow = [&](const QString& text, QWidget* field) {
    auto* l = label(text);
    pg->addWidget(l, row, 0);
    pg->addWidget(field, row++, 1);
    expertRows_ << l << field;
  };
  layout_ = new QComboBox;
  layout_->addItem(tr("A column"));
  layout_->addItem(tr("One row"));
  addRow(tr("Layout"), layout_);
  scale_ = new QComboBox;
  scale_->addItem(tr("Small"));
  scale_->addItem(tr("Normal"));
  scale_->addItem(tr("Large"));
  addRow(tr("Text size"), scale_);
  opacity_ = new QSpinBox;
  opacity_->setRange(20, 100);
  opacity_->setSingleStep(10);
  opacity_->setSuffix(tr(" %"));
  opacity_->setToolTip(tr("How solid the panel's background is; the readings stay sharp"));
  addRow(tr("Background"), opacity_);
  panelAtStart_ = new WrapCheckBox(tr("Show the panel when lhwmon starts"));
  pg->addWidget(panelAtStart_, row++, 0, 1, 2);
  panelCard->body()->addLayout(pg);
  if (QGuiApplication::platformName() == QLatin1String("wayland")) {
    panelCard->body()->addWidget(
        faintLabel(tr("On Wayland the desktop places the panel and may not keep it on top. In KDE Plasma, Alt+F3 "
                      "on the panel › More Actions › Keep Above Others does.")));
  }
  right->addWidget(panelCard);
  right->addStretch(1);
  prefersWidth(right, 440);
  right->setContentsMargins(0, 0, 0, 0);
  auto* rightBox = new QWidget;
  rightBox->setLayout(right);
  rightBox->setMaximumWidth(440);
  h->addWidget(rightBox, 0);

  connect(picker_, &ChannelPicker::chosenChanged, this, [this](const QStringList& ids) {
    DesktopSettings s = desktop_->settings();
    s.panelChannels = ids;
    s.panelUsual = false;
    desktop_->setSettings(s);
  });
  for (auto* box : {tray_, closeToTray_, startInTray_, onTop_, panelAtStart_})
    connect(box, &QCheckBox::toggled, this, &DesktopPage::save);
  for (auto* combo : {trayChannel_, layout_, scale_})
    connect(combo, qOverload<int>(&QComboBox::currentIndexChanged), this, &DesktopPage::save);
  connect(opacity_, qOverload<int>(&QSpinBox::valueChanged), this, &DesktopPage::save);
  connect(panelButton_, &QPushButton::clicked, this, [this] { desktop_->showPanel(!desktop_->panelShown()); });
  connect(desktop_, &DesktopManager::panelShownChanged, this, &DesktopPage::updatePanelButton);
  connect(desktop_, &DesktopManager::settingsChanged, this, &DesktopPage::load);
  connect(desktop_, &DesktopManager::trayChanged, this, &DesktopPage::load);
  connect(catalog_, &ChannelCatalog::appeared, this, &DesktopPage::fillTrayChannels);
  connect(catalog_, &ChannelCatalog::namesChanged, this, &DesktopPage::fillTrayChannels);

  load();
  updatePanelButton();
}

void DesktopPage::setExpert(bool expert) {
  for (auto* w : expertRows_) w->setVisible(expert);
}

void DesktopPage::fillTrayChannels() {
  const QString current = desktop_->settings().trayChannel;
  const bool wasLoading = loading_;
  loading_ = true;
  trayChannel_->clear();
  trayChannel_->addItem(tr("The lhwmon logo"), QString());
  for (const auto& ch : catalog_->channels()) {
    if (!ch.offered() && ch.id != current) continue;
    trayChannel_->addItem(QStringLiteral("%1 · %2").arg(ch.group, ch.name), ch.id);
  }
  trayChannel_->setCurrentIndex(std::max(0, trayChannel_->findData(current)));
  loading_ = wasLoading;
}

void DesktopPage::load() {
  const DesktopSettings& s = desktop_->settings();
  loading_ = true;
  picker_->setChosen(s.panelChannels);
  tray_->setChecked(s.tray);
  fillTrayChannels();
  closeToTray_->setChecked(s.closeToTray);
  startInTray_->setChecked(s.startInTray);
  onTop_->setChecked(s.panelOnTop);
  layout_->setCurrentIndex(s.panelRow ? 1 : 0);
  scale_->setCurrentIndex(s.panelScale);
  opacity_->setValue(s.panelOpacity);
  panelAtStart_->setChecked(s.panelAtStart);
  const bool hasTray = desktop_->trayAvailable() || desktop_->trayExpected();
  noTray_->setVisible(!hasTray);
  const bool trayOn = s.tray && hasTray;
  trayChannel_->setEnabled(trayOn);
  closeToTray_->setEnabled(trayOn);
  startInTray_->setEnabled(trayOn);
  tray_->setEnabled(hasTray);
  loading_ = false;
  onSnapshot();
}

void DesktopPage::save() {
  if (loading_) return;
  DesktopSettings s = desktop_->settings();
  s.tray = tray_->isChecked();
  // Of a device that is not plugged in: the logo stands there in its place,
  // and the choice is kept for when it is back.
  if (s.trayChannel.isEmpty() || trayChannel_->currentIndex() > 0 || trayChannel_->findData(s.trayChannel) >= 0)
    s.trayChannel = trayChannel_->currentData().toString();
  s.closeToTray = closeToTray_->isChecked();
  s.startInTray = startInTray_->isChecked();
  s.panelOnTop = onTop_->isChecked();
  s.panelRow = layout_->currentIndex() == 1;
  s.panelScale = scale_->currentIndex();
  s.panelOpacity = opacity_->value();
  s.panelAtStart = panelAtStart_->isChecked();
  desktop_->setSettings(s);
}

void DesktopPage::updatePanelButton() {
  const bool shown = desktop_->panelShown();
  panelButton_->setText(shown ? tr("Hide panel") : tr("Show panel"));
  panelButton_->setObjectName(shown ? QString() : QStringLiteral("Primary"));
  panelButton_->style()->unpolish(panelButton_);
  panelButton_->style()->polish(panelButton_);
  panelButton_->updateGeometry();  // bold takes more room
}

void DesktopPage::onSnapshot() {
  const QIcon icon = desktop_->trayIcon();
  trayPreview_->setPixmap(icon.isNull() ? QPixmap() : icon.pixmap(QSize(24, 24), devicePixelRatioF()));
}
