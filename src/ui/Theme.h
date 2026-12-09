#pragma once

#include <QColor>
#include <QObject>
#include <QString>
#include <optional>

#include "Palette.h"

class QApplication;
class QDBusVariant;

// Design tokens of the app's look (a dark and a light scheme, see
// Palette.h) and the application-wide style sheet built from them. Widgets
// that paint by hand (charts, cards, gauges) take their colours from here
// at paint time, so the whole UI stays one palette.
//
// Switching scheme while the app runs: the palette and the style sheet are
// rebuilt, every widget's own style sheet has its colours swapped for the
// same role in the new scheme, icons made by icons::icon() and
// icons::setLabelIcon() redraw themselves, and changed() is emitted.
namespace theme {

struct Colors {
  QColor window, sidebar, surface, card, cardHover, border, grid;
  QColor text, muted, faint;
  QColor accent, blue, violet, pink, ok, warn, danger;
};

// The scheme in use now.
const Colors& colors();
lhw::ColorScheme scheme();

// `color` in the scheme in use when it is a role colour of either scheme
// (alpha kept); otherwise unchanged. For colours kept from an earlier scheme.
QColor live(const QColor& color);

// Fusion style + palette + the style sheet, for the saved choice (or
// `choice`, which is then saved). Follows the desktop's light or dark
// preference while the choice is "system".
void apply(QApplication& app, std::optional<lhw::ThemeChoice> choice = std::nullopt);

lhw::ThemeChoice choice();
// Saves the choice and switches scheme if it changes.
void setChoice(lhw::ThemeChoice choice);
// The desktop's preference, if it says one (XDG portal, then Qt).
std::optional<lhw::ColorScheme> desktopScheme();

class Notifier : public QObject {
  Q_OBJECT
 signals:
  void changed();  // the scheme in use changed (after everything was recoloured)
  void choiceChanged();

 public slots:
  // org.freedesktop.portal.Settings.SettingChanged
  void portalSettingChanged(const QString& ns, const QString& key, const QDBusVariant& value);
};
Notifier* notifier();

// Colour for a temperature: cool teal -> amber -> red, relative to `crit`
// (or 95 °C when the driver gives no limit).
QColor temperatureColor(double celsius, double crit = 0);
// Colour for a 0..100 load/usage value.
QColor loadColor(double percent);

}  // namespace theme
