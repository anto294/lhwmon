#include "FansPage.h"

#include <QButtonGroup>
#include <QCheckBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QProgressBar>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSlider>
#include <QToolButton>
#include <QVBoxLayout>
#include <algorithm>
#include <cmath>

#include "Format.h"
#include "Icons.h"
#include "Privileges.h"
#include "Theme.h"

using lhw::fan::CurvePoint;
using lhw::fan::Mode;

namespace {

constexpr double kTempMin = 20, kTempMax = 100;

QLabel* muted(const QString& text = {}) {
  auto* l = new QLabel(text);
  l->setWordWrap(true);
  l->setStyleSheet(QStringLiteral("color: %1;").arg(theme::colors().muted.name()));
  return l;
}

QToolButton* segment(const QString& text, QButtonGroup* group, int id, QLayout* row) {
  auto* b = new QToolButton;
  b->setObjectName(QStringLiteral("PageTab"));
  b->setText(text);
  b->setCheckable(true);
  b->setCursor(Qt::PointingHandCursor);
  group->addButton(b, id);
  row->addWidget(b);
  return b;
}

QDoubleSpinBox* spin(double min, double max, double step, const QString& suffix) {
  auto* s = new QDoubleSpinBox;
  s->setRange(min, max);
  s->setSingleStep(step);
  s->setDecimals(step < 1 ? 1 : 0);
  s->setSuffix(suffix);
  s->setMaximumWidth(120);
  return s;
}

}  // namespace

// ---- CurveEditor -------------------------------------------------------

CurveEditor::CurveEditor(QWidget* parent) : QWidget(parent) {
  setMouseTracking(true);
  setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
  setToolTip(tr("Drag a point to move it · double-click to add one · right-click to remove it"));
}

void CurveEditor::setPoints(std::vector<CurvePoint> points) {
  points_ = std::move(points);
  drag_ = hover_ = -1;  // they point into the old curve
  sortPoints();
  update();
}

void CurveEditor::setLive(double temp, double duty) {
  liveTemp_ = temp;
  liveDuty_ = duty;
  update();
}

void CurveEditor::sortPoints() {
  std::sort(points_.begin(), points_.end(), [](const CurvePoint& a, const CurvePoint& b) { return a.temp < b.temp; });
}

QRectF CurveEditor::plot() const { return QRectF(44, 10, width() - 56, height() - 38); }

QPointF CurveEditor::toPixel(double temp, double duty) const {
  const QRectF r = plot();
  return {r.left() + (temp - kTempMin) / (kTempMax - kTempMin) * r.width(), r.bottom() - duty / 100.0 * r.height()};
}

CurvePoint CurveEditor::fromPixel(QPointF p) const {
  const QRectF r = plot();
  const double t = kTempMin + (p.x() - r.left()) / r.width() * (kTempMax - kTempMin);
  const double d = (r.bottom() - p.y()) / r.height() * 100.0;
  return {std::round(std::clamp(t, kTempMin, kTempMax)), std::round(std::clamp(d, 0.0, 100.0))};
}

int CurveEditor::hit(QPointF p) const {
  for (int i = 0; i < static_cast<int>(points_.size()); i++) {
    const QPointF q = toPixel(points_[static_cast<size_t>(i)].temp, points_[static_cast<size_t>(i)].duty);
    if (QLineF(p, q).length() <= 10) return i;
  }
  return -1;
}

void CurveEditor::paintEvent(QPaintEvent*) {
  const auto& c = theme::colors();
  QPainter p(this);
  p.setRenderHint(QPainter::Antialiasing);
  const QRectF r = plot();

  // Grid and axes labels.
  QFont f = font();
  f.setPointSizeF(f.pointSizeF() * 0.85);
  p.setFont(f);
  for (int d = 0; d <= 100; d += 25) {
    const QPointF a = toPixel(kTempMin, d);
    p.setPen(QPen(c.grid, 1));
    p.drawLine(QPointF(r.left(), a.y()), QPointF(r.right(), a.y()));
    p.setPen(c.faint);
    p.drawText(QRectF(0, a.y() - 8, r.left() - 8, 16), Qt::AlignRight | Qt::AlignVCenter, QStringLiteral("%1%").arg(d));
  }
  for (int t = 20; t <= 100; t += 10) {
    const QPointF a = toPixel(t, 0);
    p.setPen(QPen(c.grid, 1));
    p.drawLine(QPointF(a.x(), r.top()), QPointF(a.x(), r.bottom()));
    p.setPen(c.faint);
    p.drawText(QRectF(a.x() - 20, r.bottom() + 4, 40, 16), Qt::AlignCenter,
               QStringLiteral("%1°").arg(fmt::temperatureNumber(t, 0)));
  }

  // Stall zone below the minimum duty.
  if (minDuty_ > 0) {
    QColor zone = c.warn;
    zone.setAlphaF(0.06f);
    p.fillRect(QRectF(QPointF(r.left(), toPixel(0, minDuty_).y()), r.bottomRight()), zone);
  }
  // Emergency band.
  QColor hot = c.danger;
  hot.setAlphaF(0.08f);
  p.fillRect(QRectF(QPointF(toPixel(lhw::fan::kEmergencyTemp, 0).x(), r.top()), r.bottomRight()), hot);

  if (points_.empty()) return;
  // Curve, flat beyond the end points, with a soft fill.
  QPainterPath line;
  line.moveTo(toPixel(kTempMin, points_.front().duty));
  for (const auto& pt : points_) line.lineTo(toPixel(pt.temp, pt.duty));
  line.lineTo(toPixel(kTempMax, points_.back().duty));
  QPainterPath fill = line;
  fill.lineTo(r.bottomRight());
  fill.lineTo(r.bottomLeft());
  fill.closeSubpath();
  // From cool to hot, as the temperatures it goes through.
  QLinearGradient heat(r.topLeft(), r.topRight());
  heat.setStops(theme::temperatureStops(kTempMin, kTempMax));
  p.save();
  p.setClipPath(fill);
  p.setOpacity(0.22);
  p.fillRect(r, heat);
  p.restore();
  p.setPen(QPen(heat, 2.5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
  p.drawPath(line);

  for (int i = 0; i < static_cast<int>(points_.size()); i++) {
    const auto& pt = points_[static_cast<size_t>(i)];
    const QPointF a = toPixel(pt.temp, pt.duty);
    const bool active = i == drag_ || i == hover_;
    p.setPen(QPen(c.window, 2));
    p.setBrush(active ? c.text : theme::temperatureColor(pt.temp));
    p.drawEllipse(a, active ? 7 : 5.5, active ? 7 : 5.5);
    if (active) {
      p.setPen(c.text);
      p.drawText(QRectF(a.x() - 50, a.y() - 28, 100, 16), Qt::AlignCenter,
                 QStringLiteral("%1 · %2 %").arg(fmt::temperature(pt.temp, 0)).arg(pt.duty, 0, 'f', 0));
    }
  }

  // Live operating point.
  if (std::isfinite(liveTemp_)) {
    const double t = std::clamp(liveTemp_, kTempMin, kTempMax);
    const double d = std::isfinite(liveDuty_) ? liveDuty_ : lhw::fan::evaluateCurve(points_, t);
    const QPointF a = toPixel(t, d);
    const QColor now = theme::temperatureColor(t);
    p.setPen(QPen(c.muted, 1, Qt::DashLine));
    p.drawLine(QPointF(a.x(), r.bottom()), a);
    QRadialGradient light(a, 14);
    QColor glow = now;
    glow.setAlphaF(0.5f);
    light.setColorAt(0, glow);
    glow.setAlphaF(0);
    light.setColorAt(1, glow);
    p.setPen(Qt::NoPen);
    p.setBrush(light);
    p.drawEllipse(a, 14, 14);
    p.setPen(QPen(c.window, 2));
    p.setBrush(now);
    p.drawEllipse(a, 5, 5);
  }
}

void CurveEditor::mousePressEvent(QMouseEvent* e) {
  const int i = hit(e->position());
  if (e->button() == Qt::RightButton) {
    if (i >= 0 && points_.size() > 2) {
      points_.erase(points_.begin() + i);
      // Also the point being dragged, with the left button still down.
      drag_ = hover_ = -1;
      update();
      emit pointsChanged();
    }
    return;
  }
  drag_ = i;
  update();
}

void CurveEditor::mouseMoveEvent(QMouseEvent* e) {
  if (drag_ < 0) {
    const int h = hit(e->position());
    if (h != hover_) {
      hover_ = h;
      setCursor(h >= 0 ? Qt::OpenHandCursor : Qt::ArrowCursor);
      update();
    }
    return;
  }
  CurvePoint pt = fromPixel(e->position());
  // A point stays between its neighbours: the curve must stay a function.
  const auto i = static_cast<size_t>(drag_);
  if (i > 0) pt.temp = std::max(pt.temp, points_[i - 1].temp + 1);
  if (i + 1 < points_.size()) pt.temp = std::min(pt.temp, points_[i + 1].temp - 1);
  points_[i] = pt;
  update();
  emit pointsChanged();
}

void CurveEditor::mouseReleaseEvent(QMouseEvent*) {
  drag_ = -1;
  update();
}

void CurveEditor::mouseDoubleClickEvent(QMouseEvent* e) {
  if (hit(e->position()) >= 0 || points_.size() >= 8) return;
  const CurvePoint pt = fromPixel(e->position());
  for (const auto& p : points_)
    if (std::abs(p.temp - pt.temp) < 1) return;
  points_.push_back(pt);
  sortPoints();
  update();
  emit pointsChanged();
}

// ---- FanCard -----------------------------------------------------------

FanCard::FanCard(QWidget* parent) : Card(parent) {
  const auto& c = theme::colors();
  auto* v = new QVBoxLayout(this);
  v->setContentsMargins(16, 14, 16, 14);
  v->setSpacing(6);
  auto* top = new QHBoxLayout;
  setHue(c.sky);
  icon_ = new SpinningIcon(QStringLiteral("fan"), c.sky);
  auto* names = new QVBoxLayout;
  names->setSpacing(0);
  title_ = new QLabel;
  title_->setStyleSheet(QStringLiteral("color: %1; font-weight: 600;").arg(c.text.name()));
  chip_ = new QLabel;
  chip_->setStyleSheet(QStringLiteral("color: %1;").arg(c.faint.name()));
  names->addWidget(title_);
  names->addWidget(chip_);
  top->setSpacing(10);
  top->addWidget(icon_);
  top->addLayout(names, 1);
  v->addLayout(top);

  auto* valueRow = new QHBoxLayout;
  valueRow->setSpacing(4);
  rpm_ = new QLabel(QStringLiteral("—"));
  rpm_->setFont(figures(rpm_->font(), 2.1));
  rpmUnit_ = new QLabel(QStringLiteral("RPM"));
  rpmUnit_->setStyleSheet(QStringLiteral("color: %1; font-weight: 600;").arg(c.muted.name()));
  valueRow->addWidget(rpm_, 0, Qt::AlignBaseline);
  valueRow->addWidget(rpmUnit_, 0, Qt::AlignBaseline);
  valueRow->addStretch(1);
  v->addLayout(valueRow);

  auto* dutyRow = new QHBoxLayout;
  duty_ = new Meter;
  dutyText_ = new QLabel;
  dutyText_->setStyleSheet(QStringLiteral("color: %1;").arg(c.muted.name()));
  dutyText_->setMinimumWidth(42);
  dutyText_->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
  dutyRow->addWidget(duty_, 1);
  dutyRow->addWidget(dutyText_);
  v->addLayout(dutyRow);

  mode_ = muted();
  problem_ = new QLabel;
  problem_->setWordWrap(true);
  problem_->setStyleSheet(QStringLiteral("color: %1;").arg(c.warn.name()));
  v->addWidget(mode_);
  v->addWidget(problem_);
  v->addStretch(1);
}

void FanCard::display(const FanChannel& ch, bool calibrating) {
  const auto& c = theme::colors();
  title_->setText(ch.name);
  chip_->setText(ch.chip);
  icon_->setRpm(ch.rpm);
  rpm_->setText(std::isfinite(ch.rpm) ? fmt::number(ch.rpm, 0) : QStringLiteral("—"));
  rpm_->setStyleSheet(
      QStringLiteral("color: %1;").arg((std::isfinite(ch.rpm) && ch.rpm > 0 ? c.text : c.faint).name()));
  if (std::isfinite(ch.duty)) {
    duty_->setValue(ch.duty / 100.0, ch.controlled ? c.accent : c.sky);
    dutyText_->setText(QStringLiteral("%1 %").arg(fmt::number(ch.duty, 0)));
  } else {
    duty_->setValue(0, c.sky);
    dutyText_->setText(QStringLiteral("—"));
  }
  if (calibrating) {
    mode_->setText(tr("Calibrating…"));
  } else {
    switch (ch.config.mode) {
      case Mode::Firmware:
        mode_->setText(tr("Firmware control"));
        break;
      case Mode::Fixed:
        mode_->setText(tr("Fixed at %1 %").arg(fmt::number(ch.config.fixedDuty, 0)));
        break;
      case Mode::Curve:
        mode_->setText(std::isfinite(ch.temp) ? tr("Curve · source at %1").arg(fmt::temperature(ch.temp, 1))
                                              : tr("Curve"));
        break;
    }
  }
  problem_->setText(ch.problem);
  problem_->setVisible(!ch.problem.isEmpty());
}

// ---- FansPage ----------------------------------------------------------

FansPage::FansPage(FanManager* fans, Privileges* privileges, QWidget* parent)
    : TabbedPage(parent), fans_(fans), privileges_(privileges) {
  addTab(QStringLiteral("overview"), tr("Overview"), buildOverview());
  tuningTab_ = addTab(QStringLiteral("tuning"), tr("Tuning"), buildTuning());
  connect(fans_, &FanManager::changed, this, &FansPage::refresh);
  connect(fans_, &FanManager::namesChanged, this, [this] {
    const auto& chans = fans_->channels();
    for (int i = 0; i < chans.size() && i < channel_->count(); i++)
      channel_->setItemText(i, QStringLiteral("%1 · %2").arg(chans[i].name, chans[i].chip));
    const auto& sources = fans_->temperatureSources();
    for (int i = 0; i < sources.size() && i + 1 < source_->count(); i++) source_->setItemText(i + 1, sources[i].label);
  });
  connect(fans_, &FanManager::grew, this, [this] {
    addFans();
    setExpert(expert_);  // the Tuning tab has something to tune
  });
  connect(privileges_, &Privileges::stateChanged, this, &FansPage::refresh);
  connect(fans_, &FanManager::calibrationFinished, this, [this](int channel, bool ok, const QString& message) {
    if (channel == channel_->currentIndex()) {
      calibrationText_->setText(message);
      calibrationText_->setStyleSheet(
          QStringLiteral("color: %1;").arg((ok ? theme::colors().ok : theme::colors().warn).name()));
      loadEditor();
    }
  });
  addFans();
  updateTemperatureUnit();
  refresh();
}

void FansPage::addFans() {
  const auto& chans = fans_->channels();
  const bool wasLoading = loading_;
  loading_ = true;
  for (qsizetype i = cards_.size(); i < chans.size(); i++) {
    auto* card = new FanCard;
    cards_.push_back(card);
    cardGrid_->addWidget(card);
    const QSignalBlocker block(channel_);
    channel_->addItem(QStringLiteral("%1 · %2").arg(chans[i].name, chans[i].chip));
  }
  // The first entry is the processor.
  const auto& sources = fans_->temperatureSources();
  for (qsizetype i = source_->count() - 1; i < sources.size(); i++) source_->addItem(sources[i].label, sources[i].id);
  noFans_->setVisible(chans.isEmpty());
  loading_ = wasLoading;
  loadEditor();
}

QWidget* FansPage::buildOverview() {
  const auto& c = theme::colors();
  auto* page = new QWidget;
  auto* v = new QVBoxLayout(page);
  v->setContentsMargins(0, 0, 0, 0);
  v->setSpacing(16);

  // Without administrator access: say so, with the button right there.
  lockBanner_ = new Card;
  auto* bl = new QHBoxLayout(lockBanner_);
  bl->setContentsMargins(16, 12, 12, 12);
  auto* lockIcon = new QLabel;
  icons::setLabelIcon(lockIcon, QStringLiteral("lock"), c.warn, 20);
  auto* lockText =
      muted(Privileges::available() ? tr("Fan speeds stay live, but changing them needs administrator access.")
                                    : tr("Fan speeds stay live, but the Flatpak version cannot change them: the "
                                         "sandbox does not allow administrator access. Use the AppImage for fan "
                                         "control."));
  lockText->setWordWrap(true);
  bl->addWidget(lockIcon);
  bl->addWidget(lockText, 1);
  if (Privileges::available()) {
    auto* unlock = new QPushButton(tr("Unlock"));
    unlock->setCursor(Qt::PointingHandCursor);
    connect(unlock, &QPushButton::clicked, privileges_, &Privileges::unlock);
    bl->addWidget(unlock);
  }
  v->addWidget(lockBanner_);

  // Profiles.
  auto* profileCard = new SectionCard(QStringLiteral("gauge"), tr("Profile"));
  auto* row = new FlowLayout;
  profiles_ = new QButtonGroup(this);
  profiles_->setExclusive(true);
  auto* pill = new SlidingPill(profileCard);
  segment(tr("Firmware"), profiles_, static_cast<int>(FanManager::Profile::Firmware), row)
      ->setToolTip(tr("The motherboard decides, as without lhwmon"));
  segment(tr("Silent"), profiles_, static_cast<int>(FanManager::Profile::Silent), row)
      ->setToolTip(tr("Low speeds until the CPU gets warm"));
  segment(tr("Balanced"), profiles_, static_cast<int>(FanManager::Profile::Balanced), row)
      ->setToolTip(tr("A middle ground between noise and temperature"));
  segment(tr("Performance"), profiles_, static_cast<int>(FanManager::Profile::Performance), row)
      ->setToolTip(tr("Cool first, noise second"));
  segment(tr("Full speed"), profiles_, static_cast<int>(FanManager::Profile::FullSpeed), row)
      ->setToolTip(tr("Every fan at 100 %"));
  auto* custom = segment(tr("Custom"), profiles_, static_cast<int>(FanManager::Profile::Custom), row);
  custom->setToolTip(tr("Set per fan in the Tuning tab"));
  custom->setEnabled(false);
  profileCard->body()->addLayout(row);
  for (QAbstractButton* b : profiles_->buttons()) pill->follow(b);
  profileNote_ = muted();
  profileCard->body()->addWidget(profileNote_);
  connect(profiles_, &QButtonGroup::idClicked, this,
          [this](int id) { fans_->applyProfile(static_cast<FanManager::Profile>(id)); });
  v->addWidget(profileCard);

  cardGrid_ = new ResponsiveGrid(230, 4);
  v->addWidget(cardGrid_);
  noFans_ =
      muted(tr("No controllable fan outputs found. Fan control needs a hardware monitoring driver that "
               "exposes pwm outputs (for many motherboards: nct6775, it87)."));
  v->addWidget(noFans_);
  return page;
}

QWidget* FansPage::buildTuning() {
  const auto& c = theme::colors();
  auto* page = new QWidget;
  auto* v = new QVBoxLayout(page);
  v->setContentsMargins(0, 0, 0, 0);
  v->setSpacing(16);

  auto* top = new FlowLayout;
  channel_ = new QComboBox;
  channel_->setMinimumWidth(280);
  top->addWidget(channel_);
  mode_ = new QButtonGroup(this);
  segment(tr("Firmware"), mode_, static_cast<int>(Mode::Firmware), top);
  segment(tr("Fixed"), mode_, static_cast<int>(Mode::Fixed), top);
  segment(tr("Curve"), mode_, static_cast<int>(Mode::Curve), top);
  auto* pill = new SlidingPill(page);
  for (QAbstractButton* b : mode_->buttons()) pill->follow(b);
  v->addLayout(top);
  tuningStatus_ = new QLabel;
  tuningStatus_->setWordWrap(true);
  tuningStatus_->setStyleSheet(QStringLiteral("color: %1;").arg(c.warn.name()));
  v->addWidget(tuningStatus_);

  // Firmware.
  modePages_.push_back(
      muted(tr("The motherboard (or the device's own firmware) controls this fan, as it did "
               "before lhwmon touched it.")));
  // Fixed.
  auto* fixedCard = new SectionCard(QStringLiteral("fan"), tr("Fixed duty"));
  auto* fr = new QHBoxLayout;
  fixed_ = new QSlider(Qt::Horizontal);
  fixed_->setRange(0, 100);
  fixedLabel_ = new QLabel;
  fixedLabel_->setMinimumWidth(48);
  fr->addWidget(fixed_, 1);
  fr->addWidget(fixedLabel_);
  fixedCard->body()->addLayout(fr);
  cardFixed_ = muted();
  fixedCard->body()->addWidget(cardFixed_);
  auto* fixedPage = new QWidget;
  auto* fpl = new QVBoxLayout(fixedPage);
  fpl->setContentsMargins(0, 0, 0, 0);
  fpl->addWidget(fixedCard);
  fpl->addStretch(1);
  modePages_.push_back(fixedPage);
  // Curve.
  auto* curvePage = new SideBySide(860);
  auto* curveCard = new SectionCard(QStringLiteral("thermometer"), tr("Curve"));
  curveCard->setNote(tr("double-click adds a point · right-click removes"));
  source_ = new QComboBox;
  source_->addItem(tr("CPU package (automatic)"), QString());
  follows_ = new QWidget;
  auto* sr = new QHBoxLayout(follows_);
  sr->setContentsMargins(0, 0, 0, 0);
  sr->addWidget(muted(tr("Follows")));
  sr->addWidget(source_, 1);
  curveCard->body()->addWidget(follows_);
  cardCurve_ =
      muted(tr("This graphics card drives its fan by itself, along this curve and by its hottest spot, also "
               "when lhwmon is busy. It has a few points only, and always ends at full speed; while the card "
               "is cool it may stop the fan, as it does on its own."));
  curveCard->body()->addWidget(cardCurve_);
  curve_ = new CurveEditor;
  curveCard->body()->addWidget(curve_, 1);
  auto* presetRow = new FlowLayout;
  auto* from = muted(tr("Start from"));
  from->setWordWrap(false);
  presetRow->addWidget(from);
  for (auto [name, preset] :
       {std::pair{tr("Silent"), lhw::fan::Preset::Silent}, std::pair{tr("Balanced"), lhw::fan::Preset::Balanced},
        std::pair{tr("Performance"), lhw::fan::Preset::Performance}}) {
    auto* b = new QPushButton(name);
    b->setCursor(Qt::PointingHandCursor);
    connect(b, &QPushButton::clicked, this, [this, preset = preset] {
      curve_->setPoints(lhw::fan::presetCurve(preset));
      editorChanged();
    });
    presetRow->addWidget(b);
  }
  curveCard->body()->addLayout(presetRow);
  curvePage->addWidget(curveCard, 3);

  auto* adv = new SectionCard(QStringLiteral("layers"), tr("Behaviour"));
  behaviour_ = adv;
  auto* form = new QFormLayout;
  form->setLabelAlignment(Qt::AlignLeft);
  form->setHorizontalSpacing(14);
  hysteresis_ = spin(0, 15, 0.5, QString());
  hysteresis_->setToolTip(
      tr("How far the temperature must fall before the fan slows down: stops the speed from "
         "hunting up and down around a point."));
  minDuty_ = spin(0, 60, 1, QStringLiteral(" %"));
  minDuty_->setToolTip(tr("Lowest duty while the fan runs. Below its stall point a fan stops, or buzzes."));
  allowStop_ = new WrapCheckBox(tr("Stop the fan where the curve reaches 0 %"));
  spinUpDuty_ = spin(0, 100, 5, QStringLiteral(" %"));
  spinUpDuty_->setToolTip(tr("A stopped fan gets this duty for a moment, so it actually starts."));
  spinUpSeconds_ = spin(0, 10, 0.5, QStringLiteral(" s"));
  stepUp_ = spin(0, 100, 1, QStringLiteral(" %/s"));
  stepUp_->setToolTip(tr("Fastest speed-up per second; 0 = no limit."));
  stepDown_ = spin(0, 100, 1, QStringLiteral(" %/s"));
  stepDown_->setToolTip(tr("Fastest slow-down per second; slow values hide short load spikes."));
  form->addRow(tr("Hysteresis"), hysteresis_);
  form->addRow(tr("Minimum duty"), minDuty_);
  form->addRow(QString(), allowStop_);
  form->addRow(tr("Spin-up kick"), spinUpDuty_);
  form->addRow(tr("Kick length"), spinUpSeconds_);
  form->addRow(tr("Speed up at most"), stepUp_);
  form->addRow(tr("Slow down at most"), stepDown_);
  adv->body()->addLayout(form);
  emergency_ = muted(QString());
  adv->body()->addWidget(emergency_);
  adv->body()->addStretch(1);
  curvePage->addWidget(adv, 2);
  modePages_.push_back(curvePage);
  for (QWidget* w : modePages_) v->addWidget(w);
  // Calibration.
  auto* cal = new SectionCard(QStringLiteral("gauge"), tr("Calibration"));
  calibration_ = cal;
  cal->setNote(tr("about 1½ minutes"));
  calibrationNote_ = muted(QString());
  cal->body()->addWidget(calibrationNote_);
  auto* calRow = new QHBoxLayout;
  calibrate_ = new QPushButton(tr("Calibrate"));
  calibrate_->setCursor(Qt::PointingHandCursor);
  calibrationBar_ = new QProgressBar;
  calibrationBar_->setRange(0, 100);
  calibrationBar_->setTextVisible(false);
  calibrationBar_->setFixedHeight(8);
  calRow->addWidget(calibrate_);
  calRow->addWidget(calibrationBar_, 1);
  calRow->addStretch(0);
  calibrate_->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
  cal->body()->addLayout(calRow);
  calibrationText_ = muted();
  calibrationText_->setTextFormat(Qt::RichText);
  cal->body()->addWidget(calibrationText_);
  v->addWidget(cal);
  v->addStretch(1);

  connect(calibrate_, &QPushButton::clicked, this, [this] {
    if (fans_->calibratingChannel() >= 0)
      fans_->cancelCalibration();
    else
      fans_->startCalibration(channel_->currentIndex());
    calibrationText_->clear();
    refresh();
  });
  connect(channel_, qOverload<int>(&QComboBox::currentIndexChanged), this, [this] {
    calibrationText_->clear();
    loadEditor();
    refresh();
  });
  connect(mode_, &QButtonGroup::idClicked, this, [this] { editorChanged(); });
  connect(fixed_, &QSlider::valueChanged, this, [this] { editorChanged(); });
  connect(curve_, &CurveEditor::pointsChanged, this, [this] { editorChanged(); });
  connect(source_, qOverload<int>(&QComboBox::currentIndexChanged), this, [this] { editorChanged(true); });
  for (auto* s : {hysteresis_, minDuty_, spinUpDuty_, spinUpSeconds_, stepUp_, stepDown_})
    connect(s, qOverload<double>(&QDoubleSpinBox::valueChanged), this, [this] { editorChanged(); });
  connect(allowStop_, &QCheckBox::toggled, this, [this] { editorChanged(); });
  return page;
}

void FansPage::updateTemperatureUnit() {
  const auto unit = fmt::temperatureUnit();
  emergency_->setText(
      tr("Above %1, on its own sensor or on the processor, every controlled fan runs at full speed, fixed "
         "speed included.")
          .arg(fmt::temperature(lhw::fan::kEmergencyTemp, 0)));
  calibrationNote_->setText(
      tr("Runs the fan from full speed down to a stop and back up, measuring its speed at each step: finds "
         "which speed reading belongs to this output, the lowest duty it still turns at and the duty it "
         "needs to start. Stops by itself if the processor, or what this fan cools, reaches %1.")
          .arg(fmt::temperature(lhw::fan::kCalibrationAbortTemp, 0)));
  cardFixed_->setText(
      tr("This graphics card drives its fan by itself. It keeps this duty up to %1 at its hottest spot, then goes up "
         "to full speed; while it is cool it may stop the fan, as it does on its own.")
          .arg(fmt::temperature(lhw::fan::kEmergencyTemp, 0)));
  const bool wasLoading = loading_;
  loading_ = true;
  hysteresis_->setSuffix(QStringLiteral(" ") + fmt::temperatureSymbol());
  hysteresis_->setRange(0, lhw::deltaFromCelsius(15, unit));
  hysteresis_->setSingleStep(unit == lhw::TemperatureUnit::Fahrenheit ? 1.0 : 0.5);
  loading_ = wasLoading;
  loadEditor();
  curve_->update();
}

void FansPage::setExpert(bool expert) {
  expert_ = expert;
  setTabVisible(tuningTab_, expert && !fans_->channels().isEmpty());
  refresh();
}

void FansPage::loadEditor() {
  const int i = channel_->currentIndex();
  if (i < 0 || i >= fans_->channels().size()) return;
  const FanChannel& ch = fans_->channels()[i];
  const auto& cfg = ch.config;
  loading_ = true;
  mode_->button(static_cast<int>(cfg.mode))->setChecked(true);
  showMode(static_cast<int>(cfg.mode));
  fixed_->setValue(static_cast<int>(std::lround(cfg.fixedDuty)));
  fixedLabel_->setText(QStringLiteral("%1 %").arg(fixed_->value()));
  curve_->setPoints(cfg.points.size() >= 2 ? cfg.points : lhw::fan::presetCurve(lhw::fan::Preset::Balanced));
  curve_->setMinDuty(cfg.minDuty);
  const int src = source_->findData(QString::fromStdString(cfg.sourceId));
  source_->setCurrentIndex(src >= 0 ? src : 0);
  hysteresis_->setValue(lhw::deltaFromCelsius(cfg.hysteresis, fmt::temperatureUnit()));
  minDuty_->setValue(cfg.minDuty);
  allowStop_->setChecked(cfg.allowStop);
  spinUpDuty_->setValue(cfg.spinUpDuty);
  spinUpSeconds_->setValue(cfg.spinUpSeconds);
  stepUp_->setValue(cfg.maxStepUp);
  stepDown_->setValue(cfg.maxStepDown);
  if (calibrationText_->text().isEmpty() && ch.calibration && ch.calibration->ok) {
    const auto& r = *ch.calibration;
    QString text = tr("Full speed %1 RPM").arg(fmt::number(r.maxRpm, 0));
    text += QStringLiteral(" · ") +
            (r.stopDuty > 0 ? tr("stops below %1 %").arg(fmt::number(r.stopDuty, 0)) : tr("never stops"));
    if (r.startDuty > 0) text += QStringLiteral(" · ") + tr("starts at %1 %").arg(fmt::number(r.startDuty, 0));
    calibrationText_->setText(text);
    calibrationText_->setStyleSheet(QStringLiteral("color: %1;").arg(theme::colors().muted.name()));
  }
  loading_ = false;
}

void FansPage::showDrive(const FanChannel& ch) {
  using Drive = FanChannel::Drive;
  const bool duty = ch.drive == Drive::Duty, card = ch.drive == Drive::CardCurve;
  behaviour_->setVisible(duty);
  calibration_->setVisible(duty);
  follows_->setVisible(duty);
  cardFixed_->setVisible(card);
  cardCurve_->setVisible(card);
  curve_->setMinDuty(duty ? ch.config.minDuty : 0);
  for (const Mode m : {Mode::Fixed, Mode::Curve})
    mode_->button(static_cast<int>(m))->setEnabled(ch.drive != Drive::Nothing || ch.config.mode == m);
}

void FansPage::showMode(int mode) {
  for (int i = 0; i < modePages_.size(); i++) modePages_[i]->setVisible(i == mode);
}

void FansPage::editorChanged(bool source) {
  if (loading_) return;
  const int i = channel_->currentIndex();
  if (i < 0 || i >= fans_->channels().size()) return;
  lhw::fan::ChannelConfig cfg = fans_->channels()[i].config;
  cfg.mode = static_cast<Mode>(qMax(0, mode_->checkedId()));
  showMode(static_cast<int>(cfg.mode));
  cfg.fixedDuty = fixed_->value();
  fixedLabel_->setText(QStringLiteral("%1 %").arg(fixed_->value()));
  cfg.points = curve_->points();
  // The device it follows may not be plugged in, and the processor is shown
  // in its place: it is still followed, once back, unless another is chosen.
  if (source) cfg.sourceId = source_->currentData().toString().toStdString();
  cfg.hysteresis = lhw::deltaToCelsius(hysteresis_->value(), fmt::temperatureUnit());
  cfg.minDuty = minDuty_->value();
  curve_->setMinDuty(cfg.minDuty);
  cfg.allowStop = allowStop_->isChecked();
  cfg.spinUpDuty = spinUpDuty_->value();
  cfg.spinUpSeconds = spinUpSeconds_->value();
  cfg.maxStepUp = stepUp_->value();
  cfg.maxStepDown = stepDown_->value();
  fans_->setConfig(i, cfg);
}

void FansPage::refresh() {
  // A profile rewrites every fan's settings: the editor must show them, or
  // the next change there would put the old ones back.
  if (fans_->profile() != shownProfile_) {
    shownProfile_ = fans_->profile();
    if (shownProfile_ != FanManager::Profile::Custom) loadEditor();
  }
  const bool elevated = fans_->canControl();
  lockBanner_->setVisible(!elevated && !fans_->channels().isEmpty());
  if (auto* b = profiles_->button(static_cast<int>(fans_->profile()))) b->setChecked(true);
  profiles_->button(static_cast<int>(FanManager::Profile::Custom))
      ->setVisible(fans_->profile() == FanManager::Profile::Custom);
  if (!elevated && fans_->profile() != FanManager::Profile::Firmware)
    profileNote_->setText(tr("Saved: applies once administrator access is granted."));
  else if (fans_->profile() == FanManager::Profile::Firmware)
    profileNote_->setText(tr("Profiles drive the motherboard fan headers from the CPU temperature."));
  else
    profileNote_->setText(tr("Active. Fans go back to firmware control when lhwmon closes."));

  const auto& chans = fans_->channels();
  for (int i = 0; i < cards_.size() && i < chans.size(); i++) {
    const FanChannel& ch = chans[i];
    cards_[i]->display(ch, fans_->calibratingChannel() == i);
    // Basic mode: only headers with a fan that is turning (or under control).
    const bool connected = ch.fanIndex >= 0 && (!std::isfinite(ch.rpm) || ch.rpm > 0);
    cardGrid_->setItemVisible(cards_[i], expert_ || connected || ch.controlled || ch.config.mode != Mode::Firmware);
  }

  // Tuning.
  const int sel = channel_->currentIndex();
  if (sel >= 0 && sel < chans.size()) {
    const FanChannel& ch = chans[sel];
    curve_->setLive(ch.temp, ch.controlled ? ch.duty : qQNaN());
    showDrive(ch);
    QString status = FanManager::whyNot(ch);
    if (!status.isEmpty()) {
      // Nothing to wait for.
    } else if (!elevated)
      status = tr("Changes are saved and applied once administrator access is granted.");
    else
      status = ch.problem;
    tuningStatus_->setText(status);
    tuningStatus_->setVisible(!status.isEmpty());
  }
  const int calibrating = fans_->calibratingChannel();
  calibrate_->setEnabled(elevated && (calibrating < 0 || calibrating == sel));
  calibrate_->setText(calibrating >= 0 && calibrating == sel ? tr("Cancel") : tr("Calibrate"));
  calibrationBar_->setVisible(calibrating >= 0 && calibrating == sel);
  calibrationBar_->setValue(static_cast<int>(fans_->calibrationProgress() * 100));
  calibrationText_->setVisible(!calibrationText_->text().isEmpty());
  channel_->setEnabled(calibrating < 0);
}
