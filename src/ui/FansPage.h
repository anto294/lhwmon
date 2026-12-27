#pragma once

#include <QList>
#include <QWidget>
#include <vector>

#include "FanControl.h"
#include "FanManager.h"
#include "Widgets.h"

class Privileges;
class QButtonGroup;
class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
class QLabel;
class QProgressBar;
class QPushButton;
class QSlider;

// Temperature -> duty curve with draggable points. Double-click adds a
// point, right-click removes one (two stay at least); the marker shows the
// live temperature and the duty the curve gives it.
class CurveEditor : public QWidget {
  Q_OBJECT
 public:
  explicit CurveEditor(QWidget* parent = nullptr);
  void setPoints(std::vector<lhw::fan::CurvePoint> points);
  const std::vector<lhw::fan::CurvePoint>& points() const { return points_; }
  void setLive(double temp, double duty);
  void setMinDuty(double minDuty) {
    minDuty_ = minDuty;
    update();
  }

  QSize sizeHint() const override { return {520, 260}; }
  QSize minimumSizeHint() const override { return {280, 200}; }

 signals:
  void pointsChanged();

 protected:
  void paintEvent(QPaintEvent*) override;
  void mousePressEvent(QMouseEvent* e) override;
  void mouseMoveEvent(QMouseEvent* e) override;
  void mouseReleaseEvent(QMouseEvent* e) override;
  void mouseDoubleClickEvent(QMouseEvent* e) override;

 private:
  QRectF plot() const;
  QPointF toPixel(double temp, double duty) const;
  lhw::fan::CurvePoint fromPixel(QPointF p) const;
  int hit(QPointF p) const;
  void sortPoints();

  std::vector<lhw::fan::CurvePoint> points_;
  int drag_ = -1;
  int hover_ = -1;
  double liveTemp_ = qQNaN(), liveDuty_ = qQNaN();
  double minDuty_ = 0;
};

// One fan header on the overview: speed, duty bar, what drives it.
class FanCard : public Card {
  Q_OBJECT
 public:
  explicit FanCard(QWidget* parent = nullptr);
  void display(const FanChannel& ch, bool calibrating);

 private:
  SpinningIcon* icon_;
  QLabel* title_;
  QLabel* chip_;
  QLabel* rpm_;
  QLabel* rpmUnit_;
  Meter* duty_;
  QLabel* dutyText_;
  QLabel* mode_;
  QLabel* problem_;
};

// Fans page: Overview (profiles and every fan, live) and, in Expert mode,
// Tuning (per-fan mode, curve, limits and calibration).
class FansPage : public TabbedPage {
  Q_OBJECT
 public:
  FansPage(FanManager* fans, Privileges* privileges, QWidget* parent = nullptr);
  void setExpert(bool expert);
  // Shows temperatures (labels, curve, hysteresis) in the current unit.
  void updateTemperatureUnit();

 private:
  QWidget* buildOverview();
  QWidget* buildTuning();
  // Cards and choices for the fans and temperatures that have none yet.
  void addFans();
  void refresh();
  void loadEditor();
  // `source`: it is the temperature to follow that was chosen.
  void editorChanged(bool source = false);

  FanManager* fans_;
  Privileges* privileges_;
  bool expert_ = false;
  int tuningTab_ = -1;
  bool loading_ = false;

  // Overview.
  Card* lockBanner_;
  QButtonGroup* profiles_;
  QLabel* profileNote_;
  QList<FanCard*> cards_;
  ResponsiveGrid* cardGrid_;
  QWidget* profileCard_;
  QLabel* noFans_;

  // Tuning.
  QComboBox* channel_;
  QButtonGroup* mode_;
  QList<QWidget*> modePages_;  // one per Mode, only the current one shown
  void showMode(int mode);
  QSlider* fixed_;
  QLabel* fixedLabel_;
  CurveEditor* curve_;
  QComboBox* source_;
  QDoubleSpinBox* hysteresis_;
  QDoubleSpinBox* minDuty_;
  QCheckBox* allowStop_;
  QDoubleSpinBox* spinUpDuty_;
  QDoubleSpinBox* spinUpSeconds_;
  QDoubleSpinBox* stepUp_;
  QDoubleSpinBox* stepDown_;
  QPushButton* calibrate_;
  QProgressBar* calibrationBar_;
  QLabel* calibrationText_;
  FanManager::Profile shownProfile_ = FanManager::Profile::Custom;  // the one the editor was loaded for
  QLabel* calibrationNote_;
  QLabel* emergency_;
  QLabel* tuningStatus_;
  // What there is to choose depends on how the fan can be set.
  void showDrive(const FanChannel& ch);
  QWidget* behaviour_;
  QWidget* calibration_;
  QWidget* follows_;
  QLabel* cardFixed_;
  QLabel* cardCurve_;
};
