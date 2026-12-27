#include "Theme.h"

#include <QApplication>
#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusMetaType>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusVariant>
#include <QFont>
#include <QHash>
#include <QImage>
#include <QLabel>
#include <QMap>
#include <QPainter>
#include <QPalette>
#include <QPixmap>
#include <QRegularExpression>
#include <QSettings>
#include <QSignalBlocker>
#include <QStyleFactory>
#include <QStyleHints>
#include <QTreeWidget>
#include <QWidget>
#include <algorithm>
#include <array>
#include <cmath>
#include <functional>

#include "Icons.h"
#include "Motion.h"

namespace theme {

namespace {

Colors fromTokens(const lhw::PaletteTokens& t) {
  auto q = [&t](lhw::ColorRole r) { return QColor(t[r].r, t[r].g, t[r].b); };
  using R = lhw::ColorRole;
  return {q(R::Window), q(R::Sidebar), q(R::Surface), q(R::Card),   q(R::CardHover), q(R::Border), q(R::Grid),
          q(R::Text),   q(R::Muted),   q(R::Faint),   q(R::Accent), q(R::Sky),       q(R::Blue),   q(R::Violet),
          q(R::Pink),   q(R::Heat),    q(R::Ok),      q(R::Warn),   q(R::Danger)};
}

struct State {
  lhw::ColorScheme scheme = lhw::ColorScheme::Dark;
  lhw::Contrast contrast = lhw::Contrast::Normal;
  Colors colors = fromTokens(lhw::paletteFor(lhw::ColorScheme::Dark, lhw::Contrast::Normal));
  int revision = 0;
  lhw::ThemeChoice choice = lhw::ThemeChoice::System;
  lhw::ContrastChoice contrastChoice = lhw::ContrastChoice::System;
  lhw::Contrast desktopContrast = lhw::Contrast::Normal;  // as the portal says
  std::optional<lhw::ColorScheme> portal;                 // last value the portal gave
  bool portalKnown = false;                               // it answered at all
  QPixmap light;                                          // at the top of the pages, see light()
  QApplication* app = nullptr;
};

State& state() {
  static State s;
  return s;
}

const char* const kSetting = "ui/theme";
const char* const kContrast = "ui/contrast";

QString hex(const QColor& c) { return c.name(QColor::HexRgb); }

QString rgba(const QColor& c, double alpha) {
  return QStringLiteral("rgba(%1, %2, %3, %4)").arg(c.red()).arg(c.green()).arg(c.blue()).arg(alpha);
}

lhw::Rgb rgb(const QColor& c) {
  return {static_cast<uint8_t>(c.red()), static_cast<uint8_t>(c.green()), static_cast<uint8_t>(c.blue())};
}
QColor colour(lhw::Rgb c, double alpha = 1) {
  QColor out(c.r, c.g, c.b);
  out.setAlphaF(static_cast<float>(alpha));
  return out;
}

QColor mix(const QColor& a, const QColor& b, double t) { return colour(lhw::blend(rgb(a), rgb(b), t)); }

QPalette palette(const Colors& c, lhw::ColorScheme s) {
  QPalette p;
  p.setColor(QPalette::Window, c.window);
  p.setColor(QPalette::WindowText, c.text);
  p.setColor(QPalette::Base, c.surface);
  p.setColor(QPalette::AlternateBase, c.card);
  p.setColor(QPalette::Text, c.text);
  p.setColor(QPalette::Button, c.card);
  p.setColor(QPalette::ButtonText, c.text);
  p.setColor(QPalette::Highlight, highContrast()                 ? mix(c.surface, c.accent, 0.4)
                                  : s == lhw::ColorScheme::Light ? mix(c.surface, c.accent, 0.3)
                                                                 : c.accent.darker(160));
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

// A gradient as a style sheet writes it, left to right.
QString linear(const QGradientStops& stops) {
  QString out = QStringLiteral("qlineargradient(x1:0, y1:0, x2:1, y2:0");
  for (const auto& [at, color] : stops)
    out += QStringLiteral(", stop:%1 rgba(%2, %3, %4, %5)")
               .arg(at, 0, 'f', 3)
               .arg(color.red())
               .arg(color.green())
               .arg(color.blue())
               .arg(color.alpha());
  return out + QLatin1Char(')');
}

// {names} in the sheet below stand for colours, and the like.
QString styleSheet(const Colors& c, lhw::ColorScheme s) {
  const bool light = s == lhw::ColorScheme::Light, sharp = highContrast();
  // Text on the accent's gradient, and what is brighter under the mouse.
  const QColor ink = light ? QColor(Qt::white) : c.window;
  const auto lit = [&](const QGradientStops& stops) {
    QGradientStops out;
    for (const auto& [at, color] : stops) out.push_back({at, mix(color, light ? c.text : QColor(Qt::white), 0.14)});
    return out;
  };
  const QGradientStops accent = duotone(c.accent);
  const QHash<QString, QString> values{
      {"window", hex(c.window)},
      {"sidebar", hex(c.sidebar)},
      {"surface", hex(c.surface)},
      {"card", hex(c.card)},
      {"hover", hex(c.cardHover)},
      {"border", hex(c.border)},
      {"text", hex(c.text)},
      {"muted", hex(c.muted)},
      {"faint", hex(c.faint)},
      {"accent", hex(c.accent)},
      // Filled with the colour of an edge, where that is a quiet one.
      {"trough", hex(sharp ? c.grid : c.border)},
      {"tint", rgba(c.accent, sharp   ? 0.30
                              : light ? 0.16
                                      : 0.18)},
      {"tint-light", rgba(c.accent, light ? 0.10 : 0.12)},
      {"edge", rgba(c.accent, sharp   ? 1
                              : light ? 0.28
                                      : 0.30)},
      {"wash", linear(sharp ? duotone(c.accent, 1, 0.24, 0.24)
                            : duotone(c.accent, 1, light ? 0.18 : 0.24, light ? 0.08 : 0.10))},
      {"gradient", linear(accent)},
      {"gradient-lit", linear(lit(accent))},
      {"ink", hex(ink)},
      {"scheme", light ? QStringLiteral("light") : QStringLiteral("dark")},
#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
      {"hint", QStringLiteral("placeholder-text-color: %1;").arg(hex(c.faint))},
#endif
  };
  const QString sheet = QStringLiteral(R"(
    QMainWindow { background: {window}; }
    QToolTip { background: {card}; color: {text}; border: 1px solid {border}; padding: 6px 8px; border-radius: 6px; }

    #Sidebar { background: {sidebar}; border-right: 1px solid {border}; }
    #Brand { color: {text}; font-size: 15pt; font-weight: 700; }
    #BrandSub { color: {faint}; font-size: 9pt; }
    #NavTree { background: transparent; border: none; outline: 0; color: {muted}; padding-left: 4px; }
    #NavTree::item { padding: 4px 5px; border: 1px solid transparent; border-radius: 8px; margin: 1px 8px 1px 0; }
    #NavTree::item:hover { background: {hover}; color: {text}; }
    #NavTree::item:selected { background: transparent; color: {text}; }
    #NavTree::item:selected:focus { border-color: {accent}; }
    #NavTree::branch { background: transparent; image: none; border-image: none; }

    QLineEdit { background: {surface}; border: 1px solid {border}; border-radius: 8px; padding: 6px 10px;
                color: {text}; {hint} selection-background-color: {tint}; }
    QLineEdit:hover { border-color: {faint}; }
    QLineEdit:focus { border-color: {accent}; }

    #PageTitle { color: {text}; font-size: 19pt; font-weight: 700; }
    #PageSubtitle { color: {muted}; }
    #PageTab { color: {muted}; background: transparent; border: 1px solid transparent; border-radius: 15px;
               padding: 5px 14px; font-weight: 600; }
    #PageTab:hover { color: {text}; background: {hover}; }
    #PageTab:checked { color: {text}; background: {wash}; border-color: {edge}; }
    #PageTab[slides="true"]:checked { background: transparent; border-color: transparent; }
    #ModeSwitch { background: {surface}; border: 1px solid {border}; border-radius: 10px; }
    #ModeButton { color: {muted}; background: transparent; border: none; border-radius: 8px; padding: 5px 4px;
                  font-weight: 600; }
    #ModeButton:hover, #ModeButton:checked { color: {text}; }
    #AccessPill { color: {muted}; background: {card}; border: 1px solid {border}; border-radius: 14px;
                  padding: 4px 6px 4px 11px; font-weight: 600; }
    #AccessPill:hover { background: {hover}; color: {text}; }
    #AboutButton { color: {muted}; background: transparent; border: none; border-radius: 7px;
                   padding: 3px 2px 3px 6px; }
    #AboutButton:hover { color: {text}; background: {hover}; }
    #UpdateBell { color: {muted}; background: transparent; border: none; border-radius: 7px; padding: 3px 6px; }
    #UpdateBell[lit="true"] { color: {accent}; background: {tint-light}; font-weight: 600; }
    #UpdateBell:hover { color: {text}; background: {hover}; }
    #AccessPill[elevated="true"] { color: {accent}; background: {tint-light}; border-color: transparent; }

    QScrollArea, QScrollArea > QWidget > QWidget { background: transparent; border: none; }
    QScrollBar:vertical { background: transparent; width: 10px; margin: 2px; }
    QScrollBar::handle:vertical { background: {border}; border-radius: 3px; min-height: 30px; }
    QScrollBar::handle:vertical:hover { background: {faint}; }
    QScrollBar:horizontal { background: transparent; height: 10px; margin: 2px; }
    QScrollBar::handle:horizontal { background: {border}; border-radius: 3px; min-width: 30px; }
    QScrollBar::handle:horizontal:hover { background: {faint}; }
    QScrollBar::add-line, QScrollBar::sub-line { width: 0; height: 0; }
    QScrollBar::add-page, QScrollBar::sub-page { background: none; }

    QTreeView, QTableView { background: {surface}; border: 1px solid {border}; border-radius: 12px; color: {text};
                            alternate-background-color: {surface}; outline: 0; }
    QTreeView::item { padding: 5px 4px; border: none; }
    QTreeView::item:hover { background: {card}; }
    QTreeView::item:selected { background: {hover}; color: {text}; }
    QHeaderView { background: transparent; }
    QHeaderView::section { background: {surface}; color: {muted}; border: none; border-bottom: 1px solid {border};
                           padding: 8px 6px; font-weight: 600; }
    QHeaderView::section:first, QHeaderView::section:only-one { border-top-left-radius: 12px; }
    QHeaderView::section:last, QHeaderView::section:only-one { border-top-right-radius: 12px; }

    QListWidget { background: {surface}; border: 1px solid {border}; border-radius: 10px; padding: 4px;
                  color: {text}; outline: 0; }
    QListWidget::item { padding: 4px 6px; border-radius: 6px; }
    QListWidget::item:hover { background: {card}; }
    QListWidget::item:selected { background: {wash}; color: {text}; }
    QAbstractScrollArea::corner { background: transparent; }
    QPlainTextEdit, QTextEdit { background: {surface}; border: 1px solid {border}; border-radius: 10px; padding: 4px;
                                color: {text}; selection-background-color: {tint}; }

    QCheckBox { color: {text}; spacing: 9px; padding: 2px 0; }
    QCheckBox:disabled { color: {faint}; }
    QCheckBox::indicator, QTreeView::indicator, QListView::indicator {
        width: 14px; height: 14px; border-radius: 5px; border: 2px solid {faint}; background: {surface}; }
    QCheckBox::indicator:hover, QCheckBox::indicator:focus, QTreeView::indicator:hover, QListView::indicator:hover {
        border-color: {accent}; }
    QCheckBox::indicator:checked, QTreeView::indicator:checked, QListView::indicator:checked {
        background: {accent}; border-color: {accent}; image: url(:/icons/check-{scheme}.svg); }
    QCheckBox::indicator:indeterminate, QTreeView::indicator:indeterminate, QListView::indicator:indeterminate {
        background: {accent}; border-color: {accent}; image: url(:/icons/dash-{scheme}.svg); }
    QCheckBox::indicator:checked:hover, QCheckBox::indicator:checked:focus { border-color: {text}; }
    QCheckBox::indicator:disabled { border-color: {border}; background: {card}; }
    QCheckBox::indicator:checked:disabled { border-color: {faint}; background: {faint}; }

    QComboBox { background: {surface}; border: 1px solid {border}; border-radius: 8px; padding: 5px 10px;
                color: {text}; }
    QComboBox:hover { border-color: {faint}; }
    QComboBox::drop-down { border: none; width: 22px; }
    QComboBox::down-arrow { image: url(:/icons/down-{scheme}.svg); width: 12px; height: 12px; }
    QComboBox:disabled, QSpinBox:disabled, QDoubleSpinBox:disabled { color: {faint}; }
    QComboBox QAbstractItemView { background: {card}; border: 1px solid {border}; color: {text};
                                  selection-background-color: {tint}; outline: 0; }
    QDoubleSpinBox, QSpinBox { background: {surface}; border: 1px solid {border}; border-radius: 8px;
                               padding: 4px 22px 4px 8px; color: {text}; }
    QDoubleSpinBox:hover, QSpinBox:hover { border-color: {faint}; }
    QAbstractSpinBox::up-button, QAbstractSpinBox::down-button { subcontrol-origin: border; width: 20px; border: none;
                                                                 background: transparent; }
    QAbstractSpinBox::up-button { subcontrol-position: top right; margin-top: 2px; border-top-right-radius: 7px; }
    QAbstractSpinBox::down-button { subcontrol-position: bottom right; margin-bottom: 2px;
                                    border-bottom-right-radius: 7px; }
    QAbstractSpinBox::up-button:hover, QAbstractSpinBox::down-button:hover { background: {hover}; }
    QAbstractSpinBox::up-arrow { image: url(:/icons/up-{scheme}.svg); width: 10px; height: 10px; }
    QAbstractSpinBox::down-arrow { image: url(:/icons/down-{scheme}.svg); width: 10px; height: 10px; }
    QSlider::groove:horizontal { height: 6px; background: {trough}; border-radius: 3px; }
    QSlider::sub-page:horizontal { background: {gradient}; border-radius: 3px; }
    QSlider::handle:horizontal { background: {text}; width: 16px; height: 16px; margin: -5px 0; border-radius: 8px; }
    QSlider::handle:horizontal:hover { background: {accent}; }
    QProgressBar { background: {trough}; border: none; border-radius: 4px; }
    QProgressBar::chunk { background: {gradient}; border-radius: 4px; }
    QPushButton, QToolButton, QCheckBox, QComboBox { outline: 0; }
    QPushButton { background: {hover}; border: 1px solid {border}; border-radius: 8px; padding: 6px 14px;
                  color: {text}; }
    QPushButton:hover { border-color: {faint}; }
    QPushButton:pressed { background: {trough}; }
    QPushButton#Primary { background: {gradient}; border: 1px solid transparent; color: {ink}; font-weight: 600; }
    QPushButton#Primary:hover { background: {gradient-lit}; }
    QPushButton#Primary:pressed { background: {accent}; }
    QPushButton:disabled, QPushButton#Primary:disabled { background: {card}; border-color: {border}; color: {faint}; }

    QMenu { background: {card}; border: 1px solid {border}; border-radius: 8px; padding: 4px; color: {text}; }
    QMenu::item { padding: 6px 18px; border-radius: 6px; }
    QMenu::item:selected { background: {tint}; }
    QMenu::item:disabled { color: {faint}; background: transparent; }
    QMenu::separator { height: 1px; background: {border}; margin: 4px 8px; }
    QStatusBar { background: {sidebar}; color: {muted}; border-top: 1px solid {border}; }
    QStatusBar::item { border: none; }
  )");
  QString out;
  qsizetype last = 0;
  static const QRegularExpression name(QStringLiteral("\\{([a-z-]+)\\}"));
  auto it = name.globalMatch(sheet);
  while (it.hasNext()) {
    const auto m = it.next();
    out += sheet.mid(last, m.capturedStart() - last) + values.value(m.captured(1));
    last = m.capturedEnd();
  }
  return out + sheet.mid(last);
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

void use(lhw::ColorScheme scheme, lhw::Contrast contrast) {
  State& st = state();
  st.scheme = scheme;
  st.contrast = contrast;
  st.colors = fromTokens(tokens());
  st.revision++;
  st.light = {};
}

void switchTo(lhw::ColorScheme scheme, lhw::Contrast contrast) {
  State& st = state();
  if (scheme == st.scheme && contrast == st.contrast && st.app != nullptr && !st.app->styleSheet().isEmpty()) return;
  use(scheme, contrast);
  if (st.app == nullptr) return;
  st.app->setPalette(palette(st.colors, scheme));
  // Taken off first: to change it for another takes Qt four times as long.
  st.app->setStyleSheet({});
  st.app->setStyleSheet(styleSheet(st.colors, scheme));
  for (QWidget* w : QApplication::allWidgets()) {
    if (const QString sheet = w->styleSheet(); !sheet.isEmpty()) {
      const QString moved = recolour(sheet);
      if (moved != sheet) w->setStyleSheet(moved);
    }
    if (auto* label = qobject_cast<QLabel*>(w)) {
      icons::refreshLabelIcon(label);
      // The dots of a legend, words in colour.
      if (label->text().contains(QLatin1String("color:"))) label->setText(recolour(label->text()));
    }
    if (auto* tree = qobject_cast<QTreeWidget*>(w)) {
      // Another colour is no choice of the user's: a page would save it as one.
      const QSignalBlocker quiet(tree);
      for (int i = 0; i < tree->topLevelItemCount(); i++) recolour(tree->topLevelItem(i));
    }
    w->update();
  }
  emit notifier() -> changed();
}

// A preference of the desktop's; nothing when no portal says it.
std::optional<uint> readPortal(const char* key) {
  QDBusConnection bus = QDBusConnection::sessionBus();
  if (!bus.isConnected()) return std::nullopt;
  auto call = [&bus, key](const char* method) {
    QDBusMessage m = QDBusMessage::createMethodCall(
        QStringLiteral("org.freedesktop.portal.Desktop"), QStringLiteral("/org/freedesktop/portal/desktop"),
        QStringLiteral("org.freedesktop.portal.Settings"), QString::fromLatin1(method));
    m << QStringLiteral("org.freedesktop.appearance") << QString::fromLatin1(key);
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
  return ok ? std::optional(value) : std::nullopt;
}

// Whether the desktop asks for less movement. Nothing waits for the answer.
void askAboutMotion() {
  QDBusConnection bus = QDBusConnection::sessionBus();
  if (!bus.isConnected()) return;
  using Settings = QMap<QString, QVariantMap>;
  qDBusRegisterMetaType<Settings>();
  QDBusMessage m = QDBusMessage::createMethodCall(
      QStringLiteral("org.freedesktop.portal.Desktop"), QStringLiteral("/org/freedesktop/portal/desktop"),
      QStringLiteral("org.freedesktop.portal.Settings"), QStringLiteral("ReadAll"));
  m << QStringList{QStringLiteral("org.freedesktop.appearance"), QStringLiteral("org.gnome.desktop.interface"),
                   QStringLiteral("org.kde.kdeglobals.KDE")};
  auto* watcher = new QDBusPendingCallWatcher(bus.asyncCall(m, 5000), notifier());
  QObject::connect(watcher, &QDBusPendingCallWatcher::finished, notifier(), [](QDBusPendingCallWatcher* w) {
    const QDBusPendingReply<Settings> reply = *w;
    w->deleteLater();
    if (reply.isError()) return;
    const Settings all = reply.value();
    for (auto ns = all.begin(); ns != all.end(); ++ns)
      for (auto key = ns->begin(); key != ns->end(); ++key) motion::desktopSays(ns.key(), key.key(), key.value());
  });
}

void follow() {
  const State& st = state();
  switchTo(lhw::resolveScheme(st.choice, desktopScheme()), lhw::resolveContrast(st.contrastChoice, st.desktopContrast));
}

}  // namespace

const Colors& colors() { return state().colors; }
const lhw::PaletteTokens& tokens() { return lhw::paletteFor(state().scheme, state().contrast); }
lhw::ColorScheme scheme() { return state().scheme; }
bool highContrast() { return state().contrast == lhw::Contrast::High; }
int revision() { return state().revision; }

QColor live(const QColor& color) {
  if (!color.isValid()) return color;
  const auto role = lhw::roleOf(
      {static_cast<uint8_t>(color.red()), static_cast<uint8_t>(color.green()), static_cast<uint8_t>(color.blue())});
  if (!role) return color;
  const lhw::Rgb now = tokens()[*role];
  QColor out(now.r, now.g, now.b);
  out.setAlpha(color.alpha());
  return out;
}

Notifier* notifier() {
  static auto* n = new Notifier;
  return n;
}

void Notifier::portalSettingChanged(const QString& ns, const QString& key, const QDBusVariant& value) {
  motion::desktopSays(ns, key, value.variant());
  if (ns != QLatin1String("org.freedesktop.appearance")) return;
  bool ok = false;
  const uint v = value.variant().toUInt(&ok);
  State& st = state();
  if (key == QLatin1String("color-scheme")) {
    st.portal = ok ? lhw::schemeFromPortal(v) : std::nullopt;
    st.portalKnown = ok;
  } else if (key == QLatin1String("contrast")) {
    st.desktopContrast = lhw::contrastFromPortal(ok ? v : 0);
  } else {
    return;
  }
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

lhw::ContrastChoice contrastChoice() { return state().contrastChoice; }

void setContrastChoice(lhw::ContrastChoice choice) {
  QSettings().setValue(QLatin1String(kContrast), QString::fromLatin1(lhw::contrastChoiceId(choice)));
  state().contrastChoice = choice;
  follow();
}

void apply(QApplication& app, std::optional<lhw::ThemeChoice> chosen) {
  State& st = state();
  st.app = &app;
  app.setStyle(QStyleFactory::create(QStringLiteral("Fusion")));
  if (chosen) QSettings().setValue(QLatin1String(kSetting), QString::fromLatin1(lhw::themeChoiceId(*chosen)));
  st.choice = chosen.value_or(lhw::parseThemeChoice(QSettings().value(QLatin1String(kSetting)).toString().toStdString())
                                  .value_or(lhw::ThemeChoice::System));
  st.contrastChoice = lhw::parseContrastChoice(QSettings().value(QLatin1String(kContrast)).toString().toStdString())
                          .value_or(lhw::ContrastChoice::System);

  const std::optional<uint> scheme = readPortal("color-scheme");
  st.portalKnown = scheme.has_value();
  st.portal = scheme ? lhw::schemeFromPortal(*scheme) : std::nullopt;
  // A portal that did not answer the first time is not waited for again.
  st.desktopContrast = lhw::contrastFromPortal(scheme ? readPortal("contrast").value_or(0) : 0);
  QDBusConnection::sessionBus().connect(
      QStringLiteral("org.freedesktop.portal.Desktop"), QStringLiteral("/org/freedesktop/portal/desktop"),
      QStringLiteral("org.freedesktop.portal.Settings"), QStringLiteral("SettingChanged"), notifier(),
      SLOT(portalSettingChanged(QString, QString, QDBusVariant)));
  askAboutMotion();
#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
  QObject::connect(QGuiApplication::styleHints(), &QStyleHints::colorSchemeChanged, notifier(), [] { follow(); });
#endif

  QFont f = app.font();
  if (f.pointSizeF() > 0 && f.pointSizeF() < 10) f.setPointSizeF(10);
  app.setFont(f);

  use(lhw::resolveScheme(st.choice, desktopScheme()), lhw::resolveContrast(st.contrastChoice, st.desktopContrast));
  app.setPalette(palette(st.colors, st.scheme));
  app.setStyleSheet(styleSheet(st.colors, st.scheme));
}

namespace {

// 125 °C is what a board's chip starts with, not a limit of what it measures.
double hotFor(double crit) { return crit > 30 && crit < 120 ? crit : 95.0; }

// Close enough that what lies between two of them, which Qt makes, is no mud.
constexpr int kSteps = 12;

QGradientStops stopsOf(const std::function<QColor(double)>& at) {
  QGradientStops out;
  for (int i = 0; i <= kSteps; i++)
    out.push_back({static_cast<double>(i) / kSteps, at(static_cast<double>(i) / kSteps)});
  return out;
}

}  // namespace

QColor temperatureColor(double celsius, double crit) {
  const State& st = state();
  return colour(lhw::onScale(lhw::heatScale(st.scheme, st.contrast), celsius / hotFor(crit)));
}

QColor temperatureText(double celsius, double crit) {
  const State& st = state();
  return colour(lhw::readable(lhw::onScale(lhw::heatScale(st.scheme, st.contrast), celsius / hotFor(crit)), st.scheme,
                              st.contrast));
}

QColor temperatureInk(double celsius, double crit) {
  return celsius / hotFor(crit) > lhw::kWarm ? temperatureText(celsius, crit) : colors().text;
}

QColor loadColor(double percent) {
  const State& st = state();
  return colour(lhw::onScale(lhw::loadScale(st.scheme, st.contrast), percent / 100));
}

QColor partner(const QColor& color) {
  const QColor now = live(color);
  const auto role = highContrast() ? std::nullopt : lhw::roleOf(rgb(now));
  if (!role) return now;
  QColor out = colour(tokens()[lhw::partnerOf(*role)]);
  out.setAlpha(now.alpha());
  return out;
}

QGradientStops duotone(const QColor& color, double reach) {
  const double alpha = color.alphaF();
  return duotone(color, reach, alpha, alpha);
}

QGradientStops duotone(const QColor& color, double reach, double from, double to) {
  const lhw::Rgb a = rgb(live(color)), b = rgb(partner(color));
  return stopsOf([&](double t) { return colour(lhw::blend(a, b, t * reach), from + (to - from) * t); });
}

QGradientStops loadStops(double lo, double hi) {
  return stopsOf([&](double t) { return loadColor(lo + (hi - lo) * t); });
}

QGradientStops temperatureStops(double lo, double hi, double crit) {
  return stopsOf([&](double t) { return temperatureColor(lo + (hi - lo) * t, crit); });
}

// ---- Surfaces

namespace {

constexpr int kLightHeight = 320;  // how far down the light at the top reaches

// Dark gradients this faint have few steps, seen as stripes: each is drawn as
// a fine mix of the two next to it (Jimenez's interleaved gradient noise).
double grain(int x, int y) {
  const auto fraction = [](double v) { return v - std::floor(v); };
  return fraction(52.9829189 * fraction(0.06711056 * x + 0.00583715 * y));
}

const QPixmap& light(int width) {
  State& st = state();
  if (st.light.width() >= width) return st.light;
  const bool dark = st.scheme == lhw::ColorScheme::Dark;
  // Wide enough for the next few sizes too.
  const int w = (width + 511) / 512 * 512;
  const lhw::PaletteTokens& p = tokens();
  const lhw::Rgb base = p[lhw::ColorRole::Window];
  std::vector<lhw::Rgb> along(static_cast<size_t>(w));
  constexpr double kSpan = 1500;  // from teal, through blue, to violet
  for (int x = 0; x < w; x++) {
    const double t = std::min(1.0, x / kSpan);
    along[static_cast<size_t>(x)] = t < 0.5 ? lhw::blend(p[lhw::ColorRole::Accent], p[lhw::ColorRole::Blue], t * 2)
                                            : lhw::blend(p[lhw::ColorRole::Blue], p[lhw::ColorRole::Violet], t * 2 - 1);
  }
  QImage image(w, kLightHeight, QImage::Format_RGB32);
  for (int y = 0; y < kLightHeight; y++) {
    const double left = 1 - static_cast<double>(y) / kLightHeight;
    const double alpha = (dark ? 0.085 : 0.075) * left * left;
    auto* line = reinterpret_cast<QRgb*>(image.scanLine(y));
    for (int x = 0; x < w; x++) {
      const lhw::Rgb c = along[static_cast<size_t>(x)];
      const double g = grain(x, y);
      const auto part = [&](uint8_t from, uint8_t to) { return static_cast<int>(from + (to - from) * alpha + g); };
      line[x] = qRgb(part(base.r, c.r), part(base.g, c.g), part(base.b, c.b));
    }
  }
  st.light = QPixmap::fromImage(image);
  return st.light;
}

}  // namespace

void paintBackdrop(QPainter& p, const QRect& area, const QPoint& origin) {
  p.fillRect(area, colors().window);
  if (highContrast()) return;
  const QRect lit = area.translated(origin).intersected(QRect(0, 0, 1 << 20, kLightHeight));
  if (!lit.isEmpty()) p.drawPixmap(lit.topLeft() - origin, light(lit.right() + 1), lit);
}

QPixmap cardSurface(const QSize& size, const QColor& hue) {
  const Colors& c = colors();
  if (highContrast()) {
    QPixmap plain(8, 8);  // repeated all over the card
    plain.fill(c.card);
    return plain;
  }
  const bool dark = scheme() == lhw::ColorScheme::Dark;
  const QColor top = dark ? mix(c.card, c.cardHover, 0.45) : c.card,
               bottom = dark ? c.card : mix(c.card, c.surface, 0.8);
  // The light, from its middle to where it ends.
  constexpr int kReach = 340;
  constexpr QPoint kMiddle(26, 22);
  std::array<std::array<double, 4>, kReach + 1> light{};
  if (hue.isValid()) {
    const lhw::Rgb from = rgb(live(hue)), to = rgb(partner(hue));
    for (int d = 0; d <= kReach; d++) {
      const double t = static_cast<double>(d) / kReach;
      const lhw::Rgb at = lhw::blend(from, to, t);
      light[static_cast<size_t>(d)] = {static_cast<double>(at.r), static_cast<double>(at.g), static_cast<double>(at.b),
                                       (dark ? 0.21 : 0.14) * (1 - t) * (1 - t)};
    }
  }
  // Without it a strip will do, repeated along the card.
  const int width = hue.isValid() ? std::max(1, size.width()) : 64, height = std::max(1, size.height());
  QImage image(width, height, QImage::Format_RGB32);
  for (int y = 0; y < height; y++) {
    const double down = static_cast<double>(y) / height;
    const std::array<double, 3> base{top.red() + (bottom.red() - top.red()) * down,
                                     top.green() + (bottom.green() - top.green()) * down,
                                     top.blue() + (bottom.blue() - top.blue()) * down};
    auto* line = reinterpret_cast<QRgb*>(image.scanLine(y));
    for (int x = 0; x < width; x++) {
      const double g = grain(x, y);
      const double dx = x - kMiddle.x(), dy = y - kMiddle.y();
      const auto d = static_cast<size_t>(std::sqrt(dx * dx + dy * dy));
      const std::array<double, 4> none{}, &l = d <= kReach ? light[d] : none;
      const auto part = [&](size_t i) { return static_cast<int>(base[i] + (l[i] - base[i]) * l[3] + g); };
      line[x] = qRgb(part(0), part(1), part(2));
    }
  }
  return QPixmap::fromImage(image);
}

void paintCard(QPainter& p, const QRectF& rect, qreal radius, const QPixmap& surface) {
  const Colors& c = colors();
  const bool dark = scheme() == lhw::ColorScheme::Dark;
  const QRectF r = rect.adjusted(0.5, 0.5, -0.5, -0.5);
  // The edge takes the light from above.
  QLinearGradient edge(r.topLeft(), r.bottomLeft());
  edge.setColorAt(0, dark ? mix(c.border, c.faint, 0.35) : c.border);
  edge.setColorAt(std::min(1.0, 60 / std::max(1.0, r.height())), c.border);
  edge.setColorAt(1, dark ? c.border : mix(c.border, c.faint, 0.18));
  p.setPen(highContrast() ? QPen(c.border, 1) : QPen(QBrush(edge), 1));
  p.setBrush(surface);
  p.setBrushOrigin(rect.topLeft());
  p.drawRoundedRect(r, radius, radius);
}

}  // namespace theme
