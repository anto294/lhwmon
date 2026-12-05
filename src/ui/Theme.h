#pragma once

#include <QColor>
#include <QString>

class QApplication;

// Design tokens of the app's look (a single dark theme for now) and the
// application-wide style sheet built from them. Widgets that paint by hand
// (charts, cards, gauges) take their colours from here too, so the whole UI
// stays one palette.
namespace theme {

struct Colors {
  QColor window{0x0d, 0x10, 0x16};
  QColor sidebar{0x11, 0x14, 0x1b};
  QColor surface{0x16, 0x1a, 0x23};
  QColor card{0x1a, 0x1f, 0x2a};
  QColor cardHover{0x20, 0x26, 0x33};
  QColor border{0x26, 0x2c, 0x3a};
  QColor grid{0x22, 0x28, 0x34};
  QColor text{0xe8, 0xeb, 0xf1};
  QColor muted{0x8b, 0x94, 0xa8};
  QColor faint{0x5c, 0x65, 0x78};
  QColor accent{0x2d, 0xd4, 0xbf};  // teal
  QColor blue{0x60, 0xa5, 0xfa};
  QColor violet{0xa7, 0x8b, 0xfa};
  QColor pink{0xf4, 0x72, 0xb6};
  QColor ok{0x34, 0xd3, 0x99};
  QColor warn{0xfb, 0xbf, 0x24};
  QColor danger{0xfb, 0x71, 0x85};
};

const Colors& colors();

// Fusion style + dark QPalette + the style sheet.
void apply(QApplication& app);

// Colour for a temperature: cool teal -> amber -> red, relative to `crit`
// (or 95 °C when the driver gives no limit).
QColor temperatureColor(double celsius, double crit = 0);
// Colour for a 0..100 load/usage value.
QColor loadColor(double percent);

}  // namespace theme
