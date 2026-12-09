#pragma once

#include <QColor>
#include <QIcon>
#include <QPixmap>
#include <QString>

class QLabel;

// The app's own line icons (24x24 viewBox, 1.75 stroke), drawn as SVG paths
// and recoloured at render time, so every icon follows the theme without
// shipping a pixmap per colour or depending on the desktop's icon theme
// (which varies wildly between distributions).
namespace icons {

// Names: summary, sensors, cpu, memory, board, gpu, disk, network, os,
// thermometer, fan, bolt, power, pulse, search, chip, clock, gauge, shield,
// layers.
QPixmap pixmap(const QString& name, const QColor& color, int size, qreal dpr = 1.0);
// Icon with the normal colour and a brighter one for the selected state,
// drawn at whatever size is asked; role colours follow the theme.
QIcon icon(const QString& name, const QColor& normal, const QColor& selected);
QIcon icon(const QString& name, const QColor& color);
// A label showing an icon, drawn again when the theme changes.
void setLabelIcon(QLabel* label, const QString& name, const QColor& color, int size);
void refreshLabelIcon(QLabel* label);  // nothing for labels without one

}  // namespace icons
