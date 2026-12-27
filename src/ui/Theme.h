#pragma once

#include <QColor>
#include <QGradient>
#include <QObject>
#include <QPixmap>
#include <QString>
#include <optional>

#include "Palette.h"

class QApplication;
class QDBusVariant;
class QPainter;
class QWidget;

// Design tokens of the app's look (a dark and a light scheme, each also with
// high contrast, see Palette.h) and the application-wide style sheet built from
// them. Widgets that paint by hand (charts, cards, gauges) take their colours
// from here at paint time, so the whole UI stays one palette.
//
// Switching scheme while the app runs: the palette and the style sheet are
// rebuilt, every widget's own style sheet has its colours swapped for the
// same role in the new scheme, icons made by icons::icon() and
// icons::setLabelIcon() redraw themselves, and changed() is emitted.
namespace theme {

struct Colors {
  QColor window, sidebar, surface, card, cardHover, border, grid;
  QColor text, muted, faint;
  // The hues of quantities, the same on every page: accent for loads and what
  // is read or received, violet for memory and what is written or sent, heat
  // for temperatures, pink for power, blue and sky for clocks and fans.
  QColor accent, sky, blue, violet, pink, heat;
  // How things stand, and nothing else.
  QColor ok, warn, danger;
};

// The colours in use now, and the scheme they are of.
const Colors& colors();
const lhw::PaletteTokens& tokens();
lhw::ColorScheme scheme();
// Everything plain and sharp: no gradients, no light on the cards, edges that
// are seen.
bool highContrast();
// Another number whenever the colours change: for what is drawn once and kept.
int revision();

// `color` in the scheme in use when it is a role colour of any of them (alpha
// kept); otherwise unchanged. For colours kept from an earlier scheme.
QColor live(const QColor& color);

// Fusion style + palette + the style sheet, for the saved choices (or
// `choice`, which is then saved). Follows the desktop's preferences, light or
// dark and how much contrast, while the choice is "system".
void apply(QApplication& app, std::optional<lhw::ThemeChoice> choice = std::nullopt);

lhw::ThemeChoice choice();
// Saves the choice and switches scheme if it changes.
void setChoice(lhw::ThemeChoice choice);
// The desktop's preference, if it says one (XDG portal, then Qt).
std::optional<lhw::ColorScheme> desktopScheme();

lhw::ContrastChoice contrastChoice();
void setContrastChoice(lhw::ContrastChoice choice);  // the same

class Notifier : public QObject {
  Q_OBJECT
 signals:
  void changed();  // the colours in use changed (after everything was recoloured)
  void choiceChanged();

 public slots:
  // org.freedesktop.portal.Settings.SettingChanged
  void portalSettingChanged(const QString& ns, const QString& key, const QDBusVariant& value);
};
Notifier* notifier();

// Colour for a temperature: calm, warm, hot, too hot, relative to `crit` (or
// 95 °C when the driver gives no limit). For lines, dots and bars.
QColor temperatureColor(double celsius, double crit = 0);
// The same for text, which has to be read.
QColor temperatureText(double celsius, double crit = 0);
// For a value in large type: plain ink until it is warm.
QColor temperatureInk(double celsius, double crit = 0);
// Colour for a 0..100 load/usage value.
QColor loadColor(double percent);

// ---- Gradients

// What `color` fades into (see lhw::partnerOf()); itself when it is no role's,
// and with high contrast.
QColor partner(const QColor& color);
// From `color` to its partner, clean all the way; `reach`: how much of the way.
QGradientStops duotone(const QColor& color, double reach = 1);
// The same with an opacity of its own at each end.
QGradientStops duotone(const QColor& color, double reach, double from, double to);
// The colours of the values from `lo` to `hi` along a line.
QGradientStops loadStops(double lo, double hi);
QGradientStops temperatureStops(double lo, double hi, double crit = 0);

// What the pages lie on: the window's colour, with a faint light at the top
// that goes along the line of the app's icon. `origin`: where the painter's
// (0, 0) is on it.
void paintBackdrop(QPainter& p, const QRect& area, const QPoint& origin = {});
// The surface of a card of that size, `hue` (if valid) its light in the top left
// corner: to be kept, for it is made pixel by pixel.
QPixmap cardSurface(const QSize& size, const QColor& hue = {});
// The card itself.
void paintCard(QPainter& p, const QRectF& rect, qreal radius, const QPixmap& surface);

}  // namespace theme
