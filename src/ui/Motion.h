#pragma once

#include <QElapsedTimer>
#include <QPointer>
#include <QString>
#include <QVariant>
#include <functional>

class QWidget;

// What moves in the interface, and when it must not. A monitor should not add
// to what it measures: things move only in the window in use, for a moment
// after a reading or a click, and never while a benchmark or a stability test
// runs. The choice is the user's, by default the desktop's.
namespace motion {

enum class Choice { System, On, Off };
Choice choice();
void setChoice(Choice choice);  // and saves it

// What the desktop's settings say (the keys of the XDG portal that are about
// movement; others are ignored).
void desktopSays(const QString& ns, const QString& key, const QVariant& value);
bool desktopReduces();

// For pictures: whatever would move is at its end at once.
void setStill(bool still);

// Whether things may move in `w` now.
bool allowed(const QWidget* w);

// Nothing moves while one of these is there.
class Hold {
 public:
  Hold();
  ~Hold();
  Q_DISABLE_COPY_MOVE(Hold)
};

// How often a moving thing is drawn, in milliseconds: what follows the
// readings, every second and all day, at half the pace of what answers a click.
constexpr int kReading = 33, kClick = 16;

// From 0 to 1 in a moment, repainting its widget on the way. Where nothing
// may move it is at 1 at once.
class Run {
 public:
  // `each`: instead of repainting the whole of `owner`. It may start this
  // again, but not delete it (deleteLater() will do).
  Run(QWidget* owner, int duration, int pace, std::function<void()> each = {});
  ~Run();
  void start();
  void finish();
  double at() const;  // 0..1, quick at first and slower at the end
  bool on() const { return on_; }
  int pace() const { return pace_; }
  // One step, for the clock they share; false: it is over.
  bool step();
  Q_DISABLE_COPY_MOVE(Run)

 private:
  QPointer<QWidget> owner_;
  int duration_, pace_;
  std::function<void()> each_;
  QElapsedTimer since_;
  bool on_ = false;
};

// A value that goes where it is told in a moment instead of jumping there.
class Glide {
 public:
  explicit Glide(QWidget* owner, int duration = 380, int pace = kReading) : run_(owner, duration, pace) {}
  void to(double target);
  void jump(double value);
  double now() const { return from_ + (to_ - from_) * run_.at(); }
  double target() const { return to_; }

 private:
  Run run_;
  double from_ = 0, to_ = 0;
};

}  // namespace motion
