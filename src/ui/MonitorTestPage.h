#pragma once

#include <QElapsedTimer>
#include <QImage>
#include <QPointer>
#include <QWidget>
#include <vector>

#include "SystemProfile.h"
#include "Widgets.h"

class QComboBox;
class QLabel;
class QListWidget;
class QPushButton;
class QScreen;
class QTimer;

// A full-screen test pattern on one screen. Right arrow, space or a click
// for the next pattern, left arrow or a right click for the previous one,
// H hides the line of help, Esc closes. Patterns are drawn in device
// pixels, so one line is one pixel of the panel at any scaling.
class PatternWindow : public QWidget {
  Q_OBJECT
 public:
  PatternWindow(QScreen* screen, int pattern);
  int pattern() const { return pattern_; }
  void setPattern(int index);
  // A still pattern at `size` device pixels (the motion test as one frame).
  static QImage render(const QString& id, QSize size, double dpr = 1.0);

 protected:
  void paintEvent(QPaintEvent*) override;
  void keyPressEvent(QKeyEvent* e) override;
  void mousePressEvent(QMouseEvent* e) override;
  void mouseMoveEvent(QMouseEvent* e) override;
  void resizeEvent(QResizeEvent* e) override;

 private:
  void showHint();
  void paintMotion(QPainter& p, QSize size);
  void paintHint(QPainter& p);

  int pattern_ = 0;
  QImage cache_;
  bool hintVisible_ = true;
  bool hintWanted_ = true;
  QTimer* hintTimer_;
  QElapsedTimer clock_;
  std::vector<double> frames_;  // motion: frame times, seconds
};

// Tools → Monitor test: calibration (black and white level, gamma, grey
// ramps, sharpness), geometry (grid, edges), colour (bars, ramps, solid
// colours for dead or stuck pixels and uniformity) and motion screens.
class MonitorTestPage : public QWidget {
  Q_OBJECT
 public:
  explicit MonitorTestPage(const SystemProfile& profile, QWidget* parent = nullptr);
  void setExpert(bool expert);
  // Opens a pattern full screen on the chosen screen (the command line's
  // --monitor-test); nullptr for an unknown id.
  PatternWindow* open(const QString& id);

  static QString patternName(const QString& id);
  static QString patternHint(const QString& id);

 private:
  void fillScreens();
  void updateDetails();
  QScreen* screen() const;
  void start(int pattern);

  const SystemProfile& profile_;
  bool expert_ = false;
  QComboBox* screenBox_;
  QLabel* details_;
  QListWidget* list_;
  QPushButton* start_;
  QPointer<PatternWindow> window_;
};
