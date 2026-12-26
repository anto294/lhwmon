#include <cmath>

#include "FanControl.h"
#include "TestSupport.h"

using namespace lhw::fan;

TEST(fan_curve_evaluation) {
  const std::vector<CurvePoint> c = {{70, 80}, {40, 20}, {55, 40}};  // unsorted on purpose
  CHECK_NEAR(evaluateCurve(c, 20), 20, 1e-9);
  CHECK_NEAR(evaluateCurve(c, 40), 20, 1e-9);
  CHECK_NEAR(evaluateCurve(c, 47.5), 30, 1e-9);
  CHECK_NEAR(evaluateCurve(c, 62.5), 60, 1e-9);
  CHECK_NEAR(evaluateCurve(c, 99), 80, 1e-9);
  CHECK_NEAR(evaluateCurve({}, 50), 100, 1e-9);
  CHECK_NEAR(evaluateCurve({{50, 30}, {50, 60}}, 50), 30, 1e-9);  // vertical step: no division by zero
  CHECK_EQ(toRaw(0), 0);
  CHECK_EQ(toRaw(100), 255);
  CHECK_EQ(toRaw(50), 128);
  CHECK_EQ(toRaw(140), 255);
  CHECK_EQ(toRaw(-3), 0);
}

TEST(fan_step_hysteresis_rate_limits_and_failsafe) {
  ChannelConfig cfg;
  cfg.mode = Mode::Curve;
  cfg.points = {{40, 20}, {80, 100}};
  cfg.hysteresis = 3;
  cfg.minDuty = 20;
  cfg.spinUpSeconds = 0;
  cfg.maxStepUp = 20;
  cfg.maxStepDown = 5;
  ChannelState st;

  CHECK_NEAR(*step(cfg, st, 60, 1), 60, 1e-9);  // first step: straight to target
  CHECK_NEAR(*step(cfg, st, 70, 1), 80, 1e-9);  // +20 allowed in one second
  // Falls by less than the hysteresis: duty holds.
  CHECK_NEAR(*step(cfg, st, 68, 1), 80, 1e-9);
  // Falls past it: duty goes down, but only 5 %/s.
  CHECK_NEAR(*step(cfg, st, 60, 1), 75, 1e-9);
  CHECK_NEAR(*step(cfg, st, 60, 2), 65, 1e-9);
  // Sudden heat (target 98): limited to +20 %/s ...
  CHECK_NEAR(*step(cfg, st, 79, 1), 85, 1e-9);
  // ... except in an emergency.
  CHECK_NEAR(*step(cfg, st, 91, 1), 100, 1e-9);
  // Sensor lost: hand the fan back to the firmware.
  CHECK(!step(cfg, st, NAN, 1).has_value());

  ChannelConfig fixed;
  fixed.mode = Mode::Fixed;
  fixed.fixedDuty = 35;
  ChannelState fs;
  fs.applied = 90;
  CHECK_NEAR(*step(fixed, fs, NAN, 1), 35, 1e-9);  // fixed: no sensor, no ramp
  ChannelConfig fw;
  CHECK(!step(fw, fs, 50, 1).has_value());
}

TEST(fan_step_emergency_in_every_mode) {
  // A fixed duty, even a stopped fan, gives way to the heat.
  ChannelConfig fixed;
  fixed.mode = Mode::Fixed;
  fixed.fixedDuty = 0;
  ChannelState fs;
  CHECK_NEAR(*step(fixed, fs, 50, 1), 0, 1e-9);
  CHECK_NEAR(*step(fixed, fs, 92, 1), 100, 1e-9);
  // Held until it is 5 °C below the limit, then the fixed duty again.
  CHECK_NEAR(*step(fixed, fs, 87, 1), 100, 1e-9);
  CHECK_NEAR(*step(fixed, fs, 84, 1), 0, 1e-9);
  // Neither temperature readable is no sign of having cooled down.
  CHECK_NEAR(*step(fixed, fs, 92, 1), 100, 1e-9);
  CHECK_NEAR(*step(fixed, fs, NAN, 1, NAN), 100, 1e-9);
  CHECK_NEAR(*step(fixed, fs, 60, 1), 0, 1e-9);
  // The CPU, watched besides the source: a fan on a cool sensor still
  // runs flat out when the processor overheats.
  CHECK_NEAR(*step(fixed, fs, 40, 1, 95), 100, 1e-9);
  CHECK_NEAR(*step(fixed, fs, NAN, 1, 95), 100, 1e-9);
  CHECK_NEAR(*step(fixed, fs, 40, 1, 60), 0, 1e-9);

  ChannelConfig curve;
  curve.mode = Mode::Curve;
  curve.points = {{40, 20}, {100, 50}};  // a quiet curve: 45 % at 90 °C
  curve.spinUpSeconds = 0;
  ChannelState cs;
  CHECK_NEAR(*step(curve, cs, 40, 1), 20, 1e-9);
  CHECK_NEAR(*step(curve, cs, 45, 1, 91), 100, 1e-9);  // the CPU, not the source
  CHECK_NEAR(*step(curve, cs, 91, 1), 100, 1e-9);
  CHECK_NEAR(*step(curve, cs, 88, 1), 100, 1e-9);  // no pumping just under 90
  // Over: back to the curve, at its rate limit (-5 %/s).
  CHECK_NEAR(*step(curve, cs, 70, 1), 95, 1e-9);
  // The source lost: the firmware, emergency or not.
  CHECK(!step(curve, cs, NAN, 1, 95).has_value());
}

TEST(fan_step_min_duty_stop_and_spin_up) {
  ChannelConfig cfg;
  cfg.mode = Mode::Curve;
  cfg.points = {{40, 0}, {50, 0}, {60, 50}, {80, 100}};
  cfg.minDuty = 25;
  cfg.maxStepUp = 0;
  cfg.maxStepDown = 0;
  cfg.hysteresis = 0;
  cfg.spinUpDuty = 70;
  cfg.spinUpSeconds = 2;

  ChannelState st;
  // Taking over: the fan may be stopped (firmware zero-RPM mode), so it
  // gets the kick first.
  CHECK_NEAR(*step(cfg, st, 45, 1), 70, 1e-9);
  CHECK_NEAR(*step(cfg, st, 45, 1), 70, 1e-9);
  CHECK_NEAR(*step(cfg, st, 45, 1), 25, 1e-9);  // no stop allowed: floor
  cfg.allowStop = true;
  ChannelState s2;
  CHECK_NEAR(*step(cfg, s2, 45, 1), 0, 1e-9);   // stopped
  CHECK_NEAR(*step(cfg, s2, 55, 1), 70, 1e-9);  // 25 % wanted: kick at 70 first
  CHECK_NEAR(*step(cfg, s2, 55, 1), 70, 1e-9);
  CHECK_NEAR(*step(cfg, s2, 55, 1), 25, 1e-9);  // kick over
  CHECK_NEAR(*step(cfg, s2, 58, 1), 40, 1e-9);
}

TEST(fan_presets) {
  CHECK(presetConfig(Preset::Firmware).mode == Mode::Firmware);
  CHECK(presetConfig(Preset::FullSpeed).mode == Mode::Fixed);
  CHECK_NEAR(presetConfig(Preset::FullSpeed).fixedDuty, 100, 1e-9);
  const ChannelConfig silent = presetConfig(Preset::Silent, 30);
  CHECK(silent.mode == Mode::Curve);
  CHECK_NEAR(silent.minDuty, 35, 1e-9);  // calibrated stall at 30 % + margin
  // Hotter is never quieter, and the quieter profiles stay below the louder ones.
  for (double t = 20; t <= 95; t += 5) {
    const double s = evaluateCurve(presetCurve(Preset::Silent), t);
    const double b = evaluateCurve(presetCurve(Preset::Balanced), t);
    const double p = evaluateCurve(presetCurve(Preset::Performance), t);
    CHECK(s <= b + 1e-9);
    CHECK(b <= p + 1e-9);
    CHECK(evaluateCurve(presetCurve(Preset::Silent), t + 5) >= s);
  }
}

namespace {

// A fan on the calibrated header: stalls below 18 %, needs 30 % to start,
// 1800 RPM at full speed. A second fan on another header ignores the duty.
struct SimFan {
  bool spinning = true;
  double rpm(double duty) {
    if (spinning && duty < 18) spinning = false;
    if (!spinning && duty >= 30) spinning = true;
    return spinning ? 300 + 15 * duty : 0;
  }
};

CalibrationResult runCalibration(SimFan& fan, double temp = 50, int maxTicks = 400) {
  Calibrator cal(2, 4);
  double duty = 100;
  for (int i = 0; i < maxTicks; i++) {
    const std::vector<double> rpms = {900, fan.rpm(duty)};  // fan 0: unrelated
    auto s = cal.tick(rpms, temp, 1);
    CHECK(cal.progress() >= 0 && cal.progress() <= 1);
    if (s.done) break;
    duty = s.duty;
  }
  return cal.result();
}

}  // namespace

TEST(fan_calibration_finds_pair_stop_and_start) {
  SimFan fan;
  auto r = runCalibration(fan);
  CHECK(r.ok);
  CHECK_EQ(r.pairedFan, 1);
  CHECK_NEAR(r.maxRpm, 1800, 1e-9);
  CHECK_NEAR(r.stopDuty, 20, 1e-9);   // lowest sweep step that still turned
  CHECK_NEAR(r.startDuty, 30, 1e-9);  // first probe that restarted it
  CHECK_EQ(r.table.size(), calibrationSteps().size());
  CHECK_NEAR(r.table.front().second, 1800, 1e-9);
  CHECK_NEAR(r.table.back().second, 0, 1e-9);
}

TEST(fan_calibration_failures) {
  // No tachometer reacts (pump on a fixed header, nothing connected).
  Calibrator none(2, 1);
  for (int i = 0; i < 100; i++)
    if (none.tick({900, NAN}, 50, 1).done) break;
  CHECK(!none.result().ok);
  CHECK_EQ(none.result().error, std::string("no fan responded"));

  // Too hot: stops at once and asks for full speed.
  Calibrator hot(1, 1);
  auto s = hot.tick({1000}, 86, 1);
  CHECK(s.done);
  CHECK_NEAR(s.duty, 100, 1e-9);
  CHECK_EQ(hot.result().error, std::string("too hot"));

  Calibrator c(1, 1);
  c.tick({1000}, 40, 1);
  c.cancel();
  CHECK(c.tick({1000}, 40, 1).done);
  CHECK_EQ(c.result().error, std::string("cancelled"));

  // Nothing says how hot it gets: a moment is fine, more is not.
  Calibrator blind(1, 100);
  for (int i = 0; i < 9; i++) CHECK(!blind.tick({1000}, NAN, 1).done);
  CHECK(!blind.tick({1000}, 50, 1).done);  // back in time
  int seconds = 0;
  while (!blind.tick({1000}, NAN, 1).done && seconds < 100) seconds++;
  CHECK_EQ(seconds, 10);
  CHECK_EQ(blind.result().error, std::string("no temperature"));

  // A fan that never stops: no start duty needed.
  Calibrator steady(1, 1);
  for (int i = 0; i < 100; i++)
    if (steady.tick({1500}, 40, 1).done) break;
  CHECK(!steady.result().ok);  // constant RPM = not paired
}

namespace {

const char* const kRadeon =
    "OD_FAN_CURVE:\n0: 0C 0%\n1: 0C 0%\n2: 0C 0%\n3: 0C 0%\n4: 0C 0%\nOD_RANGE:\n"
    "FAN_CURVE(hotspot temp): 25C 100C\nFAN_CURVE(fan speed): 15% 100%\n";

// What the card gives at `temp` with these points.
double at(const std::vector<CurvePoint>& points, double temp) { return evaluateCurve(points, temp); }

// What every curve must be for the card to take it, and for it to stay cool.
void checkCurve(const std::vector<CurvePoint>& p, size_t n = 5, double low = 25, double top = 100) {
  CHECK_EQ(p.size(), n);
  for (size_t i = 0; i < p.size(); i++) {
    CHECK(p[i].temp >= low && p[i].temp <= top && p[i].duty >= 15 && p[i].duty <= 100);
    CHECK(p[i].temp == std::round(p[i].temp) && p[i].duty == std::round(p[i].duty));
    if (i > 0) CHECK(p[i].temp > p[i - 1].temp && p[i].duty >= p[i - 1].duty);
  }
  CHECK(p.back().temp == top && p.back().duty == 100);
}

}  // namespace

TEST(card_curve_read) {
  auto c = parseCardCurve(kRadeon);
  CHECK(c.has_value());
  CHECK_EQ(c->points.size(), size_t(5));
  CHECK(!c->set());
  CHECK(c->tempMin == 25 && c->tempMax == 100 && c->dutyMin == 15 && c->dutyMax == 100);
  std::string text = kRadeon;
  text.replace(text.find("1: 0C 0%"), 8, "1: 50C 30%");
  c = parseCardCurve(text);
  CHECK(c->set());
  CHECK(c->points[1].temp == 50 && c->points[1].duty == 30);
  for (const char* bad : {"", "c", "OD_FAN_CURVE:\n0: 0C 0%\n1: 0C 0%\n", "0: 0C 0%\n2: 0C 0%\n",
                          "FAN_CURVE(hotspot temp): 25C 100C\nFAN_CURVE(fan speed): 15% 100%\n"})
    CHECK(!parseCardCurve(bad).has_value());
}

TEST(card_curve_fitted) {
  const CardCurve card = *parseCardCurve(kRadeon);
  // As many points as it has or fewer: just those, and full speed at the top.
  std::vector<CurvePoint> wanted{{40, 20}, {60, 40}, {80, 70}};
  auto fit = fitCardCurve(card, wanted);
  checkCurve(fit);
  for (double t = 25; t <= 80; t++) CHECK_NEAR(at(fit, t), at(wanted, t), 1.01);
  // More of them: the bends that matter stay.
  wanted = {{30, 20}, {40, 20}, {50, 21}, {60, 50}, {70, 51}, {75, 80}, {85, 82}, {95, 95}};
  fit = fitCardCurve(card, wanted);
  checkCurve(fit);
  CHECK(at(fit, 50) < 30 && at(fit, 60) >= 48 && at(fit, 75) >= 78);
  // Out of its ranges, falling, or with nothing in it: still one it takes.
  checkCurve(fitCardCurve(card, {{0, 0}, {10, 5}, {150, 10}}));
  fit = fitCardCurve(card, {{30, 80}, {60, 40}, {90, 60}});
  checkCurve(fit);
  CHECK(at(fit, 60) >= 80);  // rather loud than hot
  fit = fitCardCurve(card, {});
  checkCurve(fit);
  CHECK(at(fit, 30) == 100);
  checkCurve(fitCardCurve(card, {{25, 30}}));
  checkCurve(fitCardCurve(card, {{26, 30}, {27, 31}, {28, 32}}));
  checkCurve(fitCardCurve(card, {{96, 30}, {97, 31}, {98, 32}, {99, 33}}));
  checkCurve(fitCardCurve(card, {{40.4, 30}, {40.6, 35}, {40.9, 50}}));
  // A range hardly wide enough, and one that is not.
  CardCurve narrow = card;
  narrow.tempMin = 96;
  checkCurve(fitCardCurve(narrow, wanted), 5, 96);
  narrow.tempMin = 97;
  CHECK(fitCardCurve(narrow, wanted).empty());
  CHECK(fitCardCurve({}, wanted).empty());

  // A fixed duty: to where the others go to full speed too.
  ChannelConfig config;
  config.mode = Mode::Fixed;
  config.fixedDuty = 40;
  fit = fitCardCurve(card, cardPoints(config));
  checkCurve(fit);
  CHECK(at(fit, 25) == 40 && at(fit, 90) == 40 && at(fit, 95) > 60);
  config.fixedDuty = 0;  // no lower than it can
  CHECK(at(fitCardCurve(card, cardPoints(config)), 30) == 15);
  config.mode = Mode::Curve;
  config.points = {{50, 10}, {60, 20}};
  CHECK_EQ(cardPoints(config).size(), size_t(2));

  const auto lines = cardCurveLines({{40, 20}, {100, 100}});
  CHECK_EQ(lines.size(), size_t(3));
  CHECK_EQ(lines[0], std::string("0 40 20"));
  CHECK_EQ(lines[1], std::string("1 100 100"));
  CHECK_EQ(lines[2], std::string("c"));
  CHECK(cardCurveLines({}) == std::vector<std::string>{"r"});
}
