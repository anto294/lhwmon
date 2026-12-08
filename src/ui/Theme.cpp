#include "Theme.h"

#include <QApplication>
#include <QFont>
#include <QPalette>
#include <QStyleFactory>

namespace theme {

const Colors& colors() {
  static const Colors c;
  return c;
}

namespace {

QString hex(const QColor& c) { return c.name(QColor::HexRgb); }

QColor mix(const QColor& a, const QColor& b, double t) {
  t = qBound(0.0, t, 1.0);
  return QColor::fromRgbF(static_cast<float>(a.redF() + (b.redF() - a.redF()) * t),
                          static_cast<float>(a.greenF() + (b.greenF() - a.greenF()) * t),
                          static_cast<float>(a.blueF() + (b.blueF() - a.blueF()) * t));
}

}  // namespace

void apply(QApplication& app) {
  const Colors& c = colors();
  app.setStyle(QStyleFactory::create("Fusion"));

  QPalette p;
  p.setColor(QPalette::Window, c.window);
  p.setColor(QPalette::WindowText, c.text);
  p.setColor(QPalette::Base, c.surface);
  p.setColor(QPalette::AlternateBase, c.card);
  p.setColor(QPalette::Text, c.text);
  p.setColor(QPalette::Button, c.card);
  p.setColor(QPalette::ButtonText, c.text);
  p.setColor(QPalette::Highlight, c.accent.darker(160));
  p.setColor(QPalette::HighlightedText, c.text);
  p.setColor(QPalette::ToolTipBase, c.card);
  p.setColor(QPalette::ToolTipText, c.text);
  p.setColor(QPalette::PlaceholderText, c.faint);
  p.setColor(QPalette::Link, c.accent);
  p.setColor(QPalette::Mid, c.border);
  p.setColor(QPalette::Dark, c.window);
  p.setColor(QPalette::Disabled, QPalette::Text, c.faint);
  p.setColor(QPalette::Disabled, QPalette::WindowText, c.faint);
  p.setColor(QPalette::Disabled, QPalette::ButtonText, c.faint);
  app.setPalette(p);

  QFont f = app.font();
  if (f.pointSizeF() > 0 && f.pointSizeF() < 10) f.setPointSizeF(10);
  app.setFont(f);

  const QString qss = QStringLiteral(R"(
    QMainWindow, #Content { background: %1; }
    QToolTip { background: %4; color: %6; border: 1px solid %5; padding: 6px 8px; border-radius: 6px; }

    #Sidebar { background: %2; border-right: 1px solid %5; }
    #Brand { color: %6; font-size: 15pt; font-weight: 700; }
    #BrandSub { color: %7; font-size: 8.5pt; letter-spacing: 1px; }
    #NavTree { background: transparent; border: none; outline: 0; color: %7; }
    #NavTree::item { padding: 5px 6px; border-radius: 8px; margin: 1px 8px 1px 4px; }
    #NavTree::item:hover { background: %4; color: %6; }
    #NavTree::item:selected { background: %9; color: %6; }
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
    #ModeButton { color: %7; background: transparent; border: none; border-radius: 8px; padding: 5px 8px;
                  font-weight: 600; }
    #ModeButton:hover { color: %6; }
    #ModeButton:checked { color: %6; background: %9; }
    #UnitButton { color: %7; background: transparent; border: none; border-radius: 7px; padding: 2px 7px; }
    #UnitButton:hover { color: %6; }
    #UnitButton:checked { color: %6; background: %9; }
    #AccessPill { color: %7; background: %4; border: 1px solid %5; border-radius: 14px; padding: 4px 12px 4px 9px;
                  font-weight: 600; }
    #AccessPill:hover { background: %12; color: %6; }
    #AboutButton { color: %7; background: transparent; border: none; border-radius: 7px; padding: 3px 6px; }
    #AboutButton:hover { color: %6; background: %12; }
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

    QCheckBox { color: %7; spacing: 8px; }
    QCheckBox::indicator { width: 16px; height: 16px; border-radius: 5px; border: 1px solid %11; background: %3; }
    QCheckBox::indicator:checked { background: %8; border-color: %8; }

    QComboBox { background: %3; border: 1px solid %5; border-radius: 8px; padding: 5px 10px; color: %6; }
    QComboBox:hover { border-color: %11; }
    QComboBox::drop-down { border: none; width: 22px; }
    QComboBox QAbstractItemView { background: %4; border: 1px solid %5; color: %6; selection-background-color: %9;
                                  outline: 0; }
    QDoubleSpinBox, QSpinBox { background: %3; border: 1px solid %5; border-radius: 8px; padding: 4px 8px; color: %6; }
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
                          .arg(hex(c.window), hex(c.sidebar), hex(c.surface), hex(c.card), hex(c.border), hex(c.text),
                               hex(c.muted), hex(c.accent))
                          .arg(QStringLiteral("rgba(45, 212, 191, 0.16)"), QStringLiteral("rgba(45, 212, 191, 0.12)"),
                               hex(c.faint), hex(c.cardHover));
  app.setStyleSheet(qss);
}

QColor temperatureColor(double celsius, double crit) {
  const Colors& c = colors();
  const double hot = crit > 30 ? crit : 95.0;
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
