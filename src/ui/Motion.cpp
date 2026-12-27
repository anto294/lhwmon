#include "Motion.h"

#include <QCoreApplication>
#include <QEasingCurve>
#include <QList>
#include <QSettings>
#include <QTimer>
#include <QWidget>
#include <algorithm>
#include <optional>

namespace motion {

namespace {

const char* const kSetting = "ui/animations";

struct State {
  std::optional<Choice> choice;  // unset: not read yet
  // What each source says, if it says anything.
  std::optional<bool> portal, gnome, kde;
  bool still = false;
  int holds = 0;
};

State& state() {
  static State s;
  return s;
}

// Beats while something moves, and not a moment longer.
class Clock : public QObject {
 public:
  explicit Clock(QObject* parent) : QObject(parent) {
    timer_.setTimerType(Qt::PreciseTimer);
    connect(&timer_, &QTimer::timeout, this, &Clock::beat);
  }
  void add(Run* run) {
    if (!runs_.contains(run)) runs_.push_back(run);
    pace();
  }
  void remove(Run* run) { runs_.removeAll(run); }

 private:
  void pace() {
    int each = 1000;
    for (const Run* r : runs_) each = std::min(each, r->pace());
    if (!timer_.isActive() || timer_.interval() != each) timer_.start(each);
  }
  void beat() {
    // What a step starts or takes away must not upset the walk.
    const QList<Run*> now = runs_;
    for (Run* r : now)
      if (runs_.contains(r) && !r->step()) runs_.removeAll(r);
    if (runs_.isEmpty())
      timer_.stop();
    else
      pace();
  }

  QTimer timer_;
  QList<Run*> runs_;
};

// Gone with the application: a Run that outlives it moves nothing.
Clock* clock() {
  static QPointer<Clock> c;
  if (!c && QCoreApplication::instance() && !QCoreApplication::closingDown()) c = new Clock(qApp);
  return c;
}

}  // namespace

Choice choice() {
  State& s = state();
  if (!s.choice) {
    const QString saved = QSettings().value(QLatin1String(kSetting)).toString();
    s.choice = saved == QLatin1String("on") ? Choice::On : saved == QLatin1String("off") ? Choice::Off : Choice::System;
  }
  return *s.choice;
}

void setChoice(Choice choice) {
  state().choice = choice;
  if (choice == Choice::System)
    QSettings().remove(QLatin1String(kSetting));
  else
    QSettings().setValue(QLatin1String(kSetting), choice == Choice::On ? QStringLiteral("on") : QStringLiteral("off"));
}

void desktopSays(const QString& ns, const QString& key, const QVariant& value) {
  State& s = state();
  if (ns == QLatin1String("org.freedesktop.appearance") && key == QLatin1String("reduced-motion"))
    s.portal = value.toUInt() == 1;
  // Desktops from before that key.
  else if (ns == QLatin1String("org.gnome.desktop.interface") && key == QLatin1String("enable-animations"))
    s.gnome = !value.toBool();
  else if (ns == QLatin1String("org.kde.kdeglobals.KDE") && key == QLatin1String("AnimationDurationFactor")) {
    bool ok = false;
    const double factor = value.toString().toDouble(&ok);
    s.kde = ok && factor <= 0;
  }
}

bool desktopReduces() {
  const State& s = state();
  return s.portal.value_or(false) || s.gnome.value_or(false) || s.kde.value_or(false);
}

void setStill(bool still) { state().still = still; }

bool allowed(const QWidget* w) {
  const State& s = state();
  if (s.still || s.holds > 0 || w == nullptr || !w->isVisible() || !w->window()->isActiveWindow()) return false;
  const Choice c = choice();
  return c == Choice::On || (c == Choice::System && !desktopReduces());
}

Hold::Hold() { state().holds++; }
Hold::~Hold() { state().holds--; }

// ---- Run

Run::Run(QWidget* owner, int duration, int pace, std::function<void()> each)
    : owner_(owner), duration_(duration), pace_(pace), each_(std::move(each)) {}

Run::~Run() {
  if (on_ && clock()) clock()->remove(this);
}

void Run::start() {
  on_ = clock() != nullptr && allowed(owner_);
  if (on_) {
    since_.start();
    clock()->add(this);
  }
  if (each_)
    each_();
  else if (owner_)
    owner_->update();
}

void Run::finish() {
  if (!on_) return;
  on_ = false;
  if (clock()) clock()->remove(this);
}

double Run::at() const {
  if (!on_) return 1;
  static const QEasingCurve curve(QEasingCurve::OutCubic);
  return curve.valueForProgress(std::min(1.0, static_cast<double>(since_.elapsed()) / duration_));
}

bool Run::step() {
  if (since_.elapsed() >= duration_ || !allowed(owner_)) on_ = false;
  // Also the last time: that is where it comes to rest.
  if (each_)
    each_();
  else if (owner_)
    owner_->update();
  return on_;
}

// ---- Glide

void Glide::to(double target) {
  if (target == to_) return;
  const double now = this->now();
  to_ = target;
  from_ = now;
  run_.start();
}

void Glide::jump(double value) {
  run_.finish();
  from_ = to_ = value;
}

}  // namespace motion
