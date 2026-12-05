#pragma once

#include <QColor>
#include <QIcon>
#include <QPixmap>
#include <QString>

// The app's own line icons (24x24 viewBox, 1.75 stroke), drawn as SVG paths
// and recoloured at render time, so every icon follows the theme without
// shipping a pixmap per colour or depending on the desktop's icon theme
// (which varies wildly between distributions).
namespace icons {

// Names: summary, sensors, cpu, memory, board, gpu, disk, network, os,
// thermometer, fan, bolt, power, pulse, search, chip, clock, gauge, shield,
// layers.
QPixmap pixmap(const QString& name, const QColor& color, int size, qreal dpr = 1.0);
// Icon with the normal colour and a brighter one for the selected state.
QIcon icon(const QString& name, const QColor& normal, const QColor& selected);

}  // namespace icons
