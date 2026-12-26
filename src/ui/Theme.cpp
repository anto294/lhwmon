#include "Theme.h"

#include <QApplication>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusVariant>
#include <QFont>
#include <QLabel>
#include <QPalette>
#include <QRegularExpression>
#include <QSettings>
#include <QStyleFactory>
#include <QStyleHints>
#include <QTreeWidget>
#include <QWidget>

#include "Icons.h"

namespace theme {

namespace {

Colors fromTokens(const lhw::PaletteTokens& t) {
  auto q = [&t](lhw::ColorRole r) { return QColor(t[r].r, t[r].g, t[r].b); };
  using R = lhw::ColorRole;
  return {q(R::Window), q(R::Sidebar), q(R::Surface), q(R::Card),  q(R::CardHover), q(R::Border),
          q(R::Grid),   q(R::Text),    q(R::Muted),   q(R::Faint), q(R::Accent),    q(R::Blue),
          q(R::Violet), q(R::Pink),    q(R::Ok),      q(R::Warn),  q(R::Danger)};
}

struct State {
  lhw::ColorScheme scheme = lhw::ColorScheme::Dark;
  Colors colors = fromTokens(lhw::paletteFor(lhw::ColorScheme::Dark));
  lhw::ThemeChoice choice = lhw::ThemeChoice::System;
  std::optional<lhw::ColorScheme> portal;  // last value the portal gave
  bool portalKnown = false;                // it answered at all
  QApplication* app = nullptr;
};

State& state() {
  static State s;
  return s;
}

const char* const kSetting = "ui/theme";

QString hex(const QColor& c) { return c.name(QColor::HexRgb); }

QString rgba(const QColor& c, double alpha) {
  return QStringLiteral("rgba(%1, %2, %3, %4)").arg(c.red()).arg(c.green()).arg(c.blue()).arg(alpha);
}

QColor mix(const QColor& a, const QColor& b, double t) {
  t = qBound(0.0, t, 1.0);
  return QColor::fromRgbF(static_cast<float>(a.redF() + (b.redF() - a.redF()) * t),
                          static_cast<float>(a.greenF() + (b.greenF() - a.greenF()) * t),
                          static_cast<float>(a.blueF() + (b.blueF() - a.blueF()) * t));
}

QPalette palette(const Colors& c, lhw::ColorScheme s) {
  QPalette p;
  p.setColor(QPalette::Window, c.window);
  p.setColor(QPalette::WindowText, c.text);
  p.setColor(QPalette::Base, c.surface);
  p.setColor(QPalette::AlternateBase, c.card);
  p.setColor(QPalette::Text, c.text);
  p.setColor(QPalette::Button, c.card);
  p.setColor(QPalette::ButtonText, c.text);
  p.setColor(QPalette::Highlight, s == lhw::ColorScheme::Light ? mix(c.surface, c.accent, 0.3) : c.accent.darker(160));
  p.setColor(QPalette::HighlightedText, c.text);
  p.setColor(QPalette::ToolTipBase, c.card);
  p.setColor(QPalette::ToolTipText, c.text);
  p.setColor(QPalette::PlaceholderText, c.faint);
  p.setColor(QPalette::Link, c.accent);
  p.setColor(QPalette::Light, c.cardHover);
  p.setColor(QPalette::Midlight, c.cardHover);
  p.setColor(QPalette::Mid, c.border);
  p.setColor(QPalette::Dark, s == lhw::ColorScheme::Light ? c.border : c.window);
  p.setColor(QPalette::Shadow, s == lhw::ColorScheme::Light ? c.faint : QColor(Qt::black));
  p.setColor(QPalette::Disabled, QPalette::Text, c.faint);
  p.setColor(QPalette::Disabled, QPalette::WindowText, c.faint);
  p.setColor(QPalette::Disabled, QPalette::ButtonText, c.faint);
  return p;
}

QString styleSheet(const Colors& c, lhw::ColorScheme s) {
  return QStringLiteral(R"(
    QMainWindow, #Content { background: %1; }
    QToolTip { background: %4; color: %6; border: 1px solid %5; padding: 6px 8px; border-radius: 6px; }

    #Sidebar { background: %2; border-right: 1px solid %5; }
    #Brand { color: %6; font-size: 15pt; font-weight: 700; }
    #BrandSub { color: %7; font-size: 8.5pt; letter-spacing: 1px; }
    #NavTree { background: transparent; border: none; outline: 0; color: %7; padding-left: 4px; }
    #NavTree::item { padding: 4px 5px; border: 1px solid transparent; border-radius: 8px; margin: 1px 8px 1px 0; }
    #NavTree::item:hover { background: %4; color: %6; }
    #NavTree::item:selected { background: %9; color: %6; }
    #NavTree::item:selected:focus { border-color: %8; }
    #NavTree::branch { background: transparent; image: none; border-image: none; }

    QLineEdit { background: %3; border: 1px solid %5; border-radius: 8px; padding: 6px 10px; color: %6;
                selection-background-color: %9; }
    QLineEdit:focus { border-color: %8; }

    #PageTitle { color: %6; font-size: 18pt; font-weight: 700; }
    #PageSubtitle { color: %7; }
    #PageTab { color: %7; background: transparent; border: 1px solid transparent; border-radius: 15px;
               padding: 5px 14px; font-weight: 600; }
    #PageTab:hover { color: %6; background: %4; }
    #PageTab:checked { color: %6; background: %9; border-color: transparent; }
    #ModeSwitch { background: %3; border: 1px solid %5; border-radius: 10px; }
    #ModeButton { color: %7; background: transparent; border: none; border-radius: 8px; padding: 5px 4px;
                  font-weight: 600; }
    #ModeButton:hover { color: %6; }
    #ModeButton:checked { color: %6; background: %9; }
    #AccessPill { color: %7; background: %4; border: 1px solid %5; border-radius: 14px; padding: 4px 12px 4px 9px;
                  font-weight: 600; }
    #AccessPill:hover { background: %12; color: %6; }
    #AboutButton { color: %7; background: transparent; border: none; border-radius: 7px; padding: 3px 6px; }
    #AboutButton:hover { color: %6; background: %12; }
    #UpdateBell { color: %7; background: transparent; border: none; border-radius: 7px; padding: 3px 6px; }
    #UpdateBell[lit="true"] { color: %8; background: %10; font-weight: 600; }
    #UpdateBell:hover { color: %6; background: %12; }
    #AccessPill[elevated="true"] { color: %8; background: %10; border-color: transparent; }

    QScrollArea, QScrollArea > QWidget > QWidget { background: transparent; border: none; }
    QScrollBar:vertical { background: transparent; width: 10px; margin: 2px; }
    QScrollBar::handle:vertical { background: %5; border-radius: 4px; min-height: 30px; }
    QScrollBar::handle:vertical:hover { background: %11; }
    QScrollBar:horizontal { background: transparent; height: 10px; margin: 2px; }
    QScrollBar::handle:horizontal { background: %5; border-radius: 4px; min-width: 30px; }
    QScrollBar::add-line, QScrollBar::sub-line { width: 0; height: 0; }
    QScrollBar::add-page, QScrollBar::sub-page { background: none; }

    QTreeView, QTableView { background: %3; border: 1px solid %5; border-radius: 12px; color: %6;
                            alternate-background-color: %3; outline: 0; }
    QTreeView::item { padding: 5px 4px; border: none; }
    QTreeView::item:hover { background: %4; }
    QTreeView::item:selected { background: %4; color: %6; }
    QHeaderView { background: transparent; }
    QHeaderView::section { background: %3; color: %7; border: none; border-bottom: 1px solid %5;
                           padding: 8px 6px; font-weight: 600; }
    QHeaderView::section:first { border-top-left-radius: 12px; }

    QCheckBox { color: %6; spacing: 9px; padding: 2px 0; }
    QCheckBox:disabled { color: %11; }
    QCheckBox::indicator, QTreeView::indicator, QListView::indicator {
        width: 14px; height: 14px; border-radius: 5px; border: 2px solid %11; background: %3; }
    QCheckBox::indicator:hover, QCheckBox::indicator:focus, QTreeView::indicator:hover, QListView::indicator:hover {
        border-color: %8; }
    QCheckBox::indicator:checked, QTreeView::indicator:checked, QListView::indicator:checked {
        background: %8; border-color: %8; image: url(:/icons/check-%13.svg); }
    QCheckBox::indicator:indeterminate, QTreeView::indicator:indeterminate, QListView::indicator:indeterminate {
        background: %8; border-color: %8; image: url(:/icons/dash-%13.svg); }
    QCheckBox::indicator:checked:hover, QCheckBox::indicator:checked:focus { border-color: %6; }
    QCheckBox::indicator:disabled { border-color: %5; background: %4; }
    QCheckBox::indicator:checked:disabled { border-color: %11; background: %11; }

    QComboBox { background: %3; border: 1px solid %5; border-radius: 8px; padding: 5px 10px; color: %6; }
    QComboBox:hover { border-color: %11; }
    QComboBox::drop-down { border: none; width: 22px; }
    QComboBox::down-arrow { image: url(:/icons/down-%13.svg); width: 12px; height: 12px; }
    QComboBox:disabled, QSpinBox:disabled, QDoubleSpinBox:disabled { color: %11; }
    QComboBox QAbstractItemView { background: %4; border: 1px solid %5; color: %6; selection-background-color: %9;
                                  outline: 0; }
    QDoubleSpinBox, QSpinBox { background: %3; border: 1px solid %5; border-radius: 8px; padding: 4px 22px 4px 8px;
                               color: %6; }
    QDoubleSpinBox:hover, QSpinBox:hover { border-color: %11; }
    QAbstractSpinBox::up-button, QAbstractSpinBox::down-button { subcontrol-origin: border; width: 20px; border: none;
                                                                 background: transparent; }
    QAbstractSpinBox::up-button { subcontrol-position: top right; margin-top: 2px; border-top-right-radius: 7px; }
    QAbstractSpinBox::down-button { subcontrol-position: bottom right; margin-bottom: 2px;
                                    border-bottom-right-radius: 7px; }
    QAbstractSpinBox::up-button:hover, QAbstractSpinBox::down-button:hover { background: %12; }
    QAbstractSpinBox::up-arrow { image: url(:/icons/up-%13.svg); width: 10px; height: 10px; }
    QAbstractSpinBox::down-arrow { image: url(:/icons/down-%13.svg); width: 10px; height: 10px; }
    QSlider::groove:horizontal { height: 6px; background: %5; border-radius: 3px; }
    QSlider::sub-page:horizontal { background: %8; border-radius: 3px; }
    QSlider::handle:horizontal { background: %6; width: 16px; height: 16px; margin: -5px 0; border-radius: 8px; }
    QProgressBar { background: %5; border: none; border-radius: 4px; }
    QProgressBar::chunk { background: %8; border-radius: 4px; }
    QPushButton { background: %4; border: 1px solid %5; border-radius: 8px; padding: 6px 14px; color: %6; }
    QPushButton:hover { background: %12; }
    QPushButton:pressed { background: %5; }
    QPushButton#Primary { background: %8; border-color: %8; color: %1; font-weight: 600; }
    QPushButton#Primary:hover { border-color: %6; }
    QPushButton:disabled { color: %11; }

    QMenu { background: %4; border: 1px solid %5; border-radius: 8px; padding: 4px; color: %6; }
    QMenu::item { padding: 6px 18px; border-radius: 6px; }
    QMenu::item:selected { background: %9; }
    QStatusBar { background: %2; color: %7; border-top: 1px solid %5; }
    QStatusBar::item { border: none; }
  )")
      .arg(hex(c.window), hex(c.sidebar), hex(c.surface), hex(c.card), hex(c.border), hex(c.text), hex(c.muted),
           hex(c.accent))
      .arg(rgba(c.accent, s == lhw::ColorScheme::Light ? 0.18 : 0.16),
           rgba(c.accent, s == lhw::ColorScheme::Light ? 0.14 : 0.12), hex(c.faint), hex(c.cardHover),
           s == lhw::ColorScheme::Light ? QStringLiteral("light") : QStringLiteral("dark"));
}

// Every colour of a widget's own style sheet, moved to the scheme in use.
QString recolour(const QString& sheet) {
  static const QRegularExpression re(QStringLiteral("#([0-9a-fA-F]{8}|[0-9a-fA-F]{6})\\b"));
  QString out;
  qsizetype last = 0;
  auto it = re.globalMatch(sheet);
  while (it.hasNext()) {
    const auto m = it.next();
    out += sheet.mid(last, m.capturedStart() - last);
    const QString h = m.captured(0);
    const QColor before(h);
    const QColor after = live(before);
    out += after == before ? h : after.name(h.size() == 9 ? QColor::HexArgb : QColor::HexRgb);
    last = m.capturedEnd();
  }
  out += sheet.mid(last);
  return out;
}

// Item colours set by the pages (warnings in red, quiet rows faint).
void recolour(QTreeWidgetItem* item) {
  for (int col = 0; col < item->columnCount(); col++) {
    for (const int role : {static_cast<int>(Qt::ForegroundRole), static_cast<int>(Qt::BackgroundRole)}) {
      const QVariant v = item->data(col, role);
      if (!v.isValid()) continue;
      QBrush b = v.value<QBrush>();
      const QColor moved = live(b.color());
      if (b.style() == Qt::SolidPattern && moved != b.color()) {
        b.setColor(moved);
        item->setData(col, role, b);
      }
    }
  }
  for (int i = 0; i < item->childCount(); i++) recolour(item->child(i));
}

void switchTo(lhw::ColorScheme scheme) {
  State& st = state();
  if (scheme == st.scheme && st.app != nullptr && !st.app->styleSheet().isEmpty()) return;
  st.scheme = scheme;
  st.colors = fromTokens(lhw::paletteFor(scheme));
  if (st.app == nullptr) return;
  st.app->setPalette(palette(st.colors, scheme));
  st.app->setStyleSheet(styleSheet(st.colors, scheme));
  for (QWidget* w : QApplication::allWidgets()) {
    if (const QString sheet = w->styleSheet(); !sheet.isEmpty()) {
      const QString moved = recolour(sheet);
      if (moved != sheet) w->setStyleSheet(moved);
    }
    if (auto* label = qobject_cast<QLabel*>(w)) icons::refreshLabelIcon(label);
    if (auto* tree = qobject_cast<QTreeWidget*>(w))
      for (int i = 0; i < tree->topLevelItemCount(); i++) recolour(tree->topLevelItem(i));
    w->update();
  }
  emit notifier() -> changed();
}

std::optional<lhw::ColorScheme> readPortal(bool* answered) {
  *answered = false;
  QDBusConnection bus = QDBusConnection::sessionBus();
  if (!bus.isConnected()) return std::nullopt;
  auto call = [&bus](const char* method) {
    QDBusMessage m = QDBusMessage::createMethodCall(
        QStringLiteral("org.freedesktop.portal.Desktop"), QStringLiteral("/org/freedesktop/portal/desktop"),
        QStringLiteral("org.freedesktop.portal.Settings"), QString::fromLatin1(method));
    m << QStringLiteral("org.freedesktop.appearance") << QStringLiteral("color-scheme");
    return bus.call(m, QDBus::Block, 1000);
  };
  QDBusMessage reply = call("ReadOne");
  if (reply.type() != QDBusMessage::ReplyMessage) reply = call("Read");  // portals before version 2
  if (reply.type() != QDBusMessage::ReplyMessage || reply.arguments().isEmpty()) return std::nullopt;
  QVariant v = reply.arguments().constFirst();
  // Read wraps the value in one more variant than ReadOne.
  for (int i = 0; i < 3 && v.userType() == qMetaTypeId<QDBusVariant>(); i++) v = v.value<QDBusVariant>().variant();
  bool ok = false;
  const uint value = v.toUInt(&ok);
  if (!ok) return std::nullopt;
  *answered = true;
  return lhw::schemeFromPortal(value);
}

void follow() {
  const State& st = state();
  switchTo(lhw::resolveScheme(st.choice, desktopScheme()));
}

}  // namespace

const Colors& colors() { return state().colors; }
lhw::ColorScheme scheme() { return state().scheme; }

QColor live(const QColor& color) {
  if (!color.isValid()) return color;
  const auto role = lhw::roleOf(
      {static_cast<uint8_t>(color.red()), static_cast<uint8_t>(color.green()), static_cast<uint8_t>(color.blue())});
  if (!role) return color;
  const lhw::Rgb now = lhw::paletteFor(state().scheme)[*role];
  QColor out(now.r, now.g, now.b);
  out.setAlpha(color.alpha());
  return out;
}

Notifier* notifier() {
  static auto* n = new Notifier;
  return n;
}

void Notifier::portalSettingChanged(const QString& ns, const QString& key, const QDBusVariant& value) {
  if (ns != QLatin1String("org.freedesktop.appearance") || key != QLatin1String("color-scheme")) return;
  bool ok = false;
  const uint v = value.variant().toUInt(&ok);
  State& st = state();
  st.portal = ok ? lhw::schemeFromPortal(v) : std::nullopt;
  st.portalKnown = ok;
  follow();
}

std::optional<lhw::ColorScheme> desktopScheme() {
  const State& st = state();
  if (st.portalKnown && st.portal) return st.portal;
#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
  // Without a portal (or with no preference there), what Qt's platform
  // integration knows, e.g. from the desktop's own settings.
  switch (QGuiApplication::styleHints()->colorScheme()) {
    case Qt::ColorScheme::Dark:
      return lhw::ColorScheme::Dark;
    case Qt::ColorScheme::Light:
      return lhw::ColorScheme::Light;
    default:
      break;
  }
#endif
  return std::nullopt;
}

lhw::ThemeChoice choice() { return state().choice; }

void setChoice(lhw::ThemeChoice choice) {
  State& st = state();
  QSettings().setValue(QLatin1String(kSetting), QString::fromLatin1(lhw::themeChoiceId(choice)));
  if (choice == st.choice) return;
  st.choice = choice;
  emit notifier() -> choiceChanged();
  follow();
}

void apply(QApplication& app, std::optional<lhw::ThemeChoice> chosen) {
  State& st = state();
  st.app = &app;
  app.setStyle(QStyleFactory::create(QStringLiteral("Fusion")));
  if (chosen) QSettings().setValue(QLatin1String(kSetting), QString::fromLatin1(lhw::themeChoiceId(*chosen)));
  st.choice = chosen.value_or(lhw::parseThemeChoice(QSettings().value(QLatin1String(kSetting)).toString().toStdString())
                                  .value_or(lhw::ThemeChoice::System));

  bool answered = false;
  st.portal = readPortal(&answered);
  st.portalKnown = answered;
  QDBusConnection::sessionBus().connect(
      QStringLiteral("org.freedesktop.portal.Desktop"), QStringLiteral("/org/freedesktop/portal/desktop"),
      QStringLiteral("org.freedesktop.portal.Settings"), QStringLiteral("SettingChanged"), notifier(),
      SLOT(portalSettingChanged(QString, QString, QDBusVariant)));
#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
  QObject::connect(QGuiApplication::styleHints(), &QStyleHints::colorSchemeChanged, notifier(), [] { follow(); });
#endif

  QFont f = app.font();
  if (f.pointSizeF() > 0 && f.pointSizeF() < 10) f.setPointSizeF(10);
  app.setFont(f);

  const lhw::ColorScheme s = lhw::resolveScheme(st.choice, desktopScheme());
  st.scheme = s;
  st.colors = fromTokens(lhw::paletteFor(s));
  app.setPalette(palette(st.colors, s));
  app.setStyleSheet(styleSheet(st.colors, s));
}

QColor temperatureColor(double celsius, double crit) {
  const Colors& c = colors();
  // 125 °C is what a board's chip starts with, not a limit of what it measures.
  const double hot = crit > 30 && crit < 120 ? crit : 95.0;
  const double t = celsius / hot;  // 0..1
  if (t < 0.55) return c.accent;
  if (t < 0.75) return mix(c.accent, c.warn, (t - 0.55) / 0.2);
  return mix(c.warn, c.danger, (t - 0.75) / 0.2);
}

QColor loadColor(double percent) {
  const Colors& c = colors();
  if (percent < 60) return mix(c.accent, c.blue, percent / 60.0);
  if (percent < 85) return mix(c.blue, c.warn, (percent - 60) / 25.0);
  return mix(c.warn, c.danger, (percent - 85) / 15.0);
}

}  // namespace theme
