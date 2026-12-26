#include "FanControl.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <limits>
#include <sstream>

namespace lhw::fan {

double evaluateCurve(std::vector<CurvePoint> points, double temp) {
  if (points.empty()) return 100;
  std::sort(points.begin(), points.end(), [](const CurvePoint& a, const CurvePoint& b) { return a.temp < b.temp; });
  if (temp <= points.front().temp) return points.front().duty;
  if (temp >= points.back().temp) return points.back().duty;
  for (size_t i = 1; i < points.size(); i++) {
    const CurvePoint& a = points[i - 1];
    const CurvePoint& b = points[i];
    if (temp <= b.temp) {
      if (b.temp - a.temp < 1e-9) return b.duty;
      return a.duty + (b.duty - a.duty) * (temp - a.temp) / (b.temp - a.temp);
    }
  }
  return points.back().duty;
}

int toRaw(double percent) {
  const double p = std::clamp(percent, 0.0, 100.0);
  return static_cast<int>(std::lround(p * 255.0 / 100.0));
}

std::optional<double> step(const ChannelConfig& config, ChannelState& state, double temp, double dt, double guardTemp) {
  if (config.mode != Mode::Fixed && config.mode != Mode::Curve) return std::nullopt;
  if (config.mode == Mode::Curve && !std::isfinite(temp)) return std::nullopt;

  // The hottest of the two decides the emergency; it ends only once both
  // are kEmergencyRelease below the limit, so the fans do not pump, and
  // not because neither can be read any more.
  double hottest = -std::numeric_limits<double>::infinity();
  for (const double t : {temp, guardTemp})
    if (std::isfinite(t)) hottest = std::max(hottest, t);
  if (hottest >= kEmergencyTemp)
    state.emergency = true;
  else if (std::isfinite(hottest) && hottest < kEmergencyTemp - kEmergencyRelease)
    state.emergency = false;

  double target;
  bool rateLimited = true;
  if (state.emergency) {
    target = 100;
    rateLimited = false;
    if (std::isfinite(temp)) {
      state.decisionTemp = temp;
      state.haveDecision = true;
    }
  } else if (config.mode == Mode::Fixed) {
    target = std::clamp(config.fixedDuty, 0.0, 100.0);
    rateLimited = false;  // the user moved a slider: follow it right away
  } else {
    // Hysteresis: rising temperatures act at once; falling ones only once
    // they are `hysteresis` below the temperature behind the last decision.
    if (!state.haveDecision || temp > state.decisionTemp || temp <= state.decisionTemp - config.hysteresis) {
      state.decisionTemp = temp;
      state.haveDecision = true;
    }
    target = std::clamp(evaluateCurve(config.points, state.decisionTemp), 0.0, 100.0);
    if (target < config.minDuty) target = config.allowStop && target <= 0.5 ? 0 : config.minDuty;
  }

  double duty = target;
  if (state.applied >= 0 && rateLimited) {
    const double up = config.maxStepUp > 0 ? config.maxStepUp * dt : 100;
    const double down = config.maxStepDown > 0 ? config.maxStepDown * dt : 100;
    duty = std::clamp(target, state.applied - down, state.applied + up);
    // Never creep through the stall zone: below the floor means stop.
    if (duty > 0 && duty < config.minDuty) duty = target <= 0 ? 0 : config.minDuty;
  }

  // Spin-up: a stopped fan gets a short kick, then settles to its duty.
  const bool wasStopped = state.applied <= 0.5;
  if (duty > 0 && wasStopped && config.spinUpSeconds > 0 && config.spinUpDuty > duty)
    state.spinUpLeft = config.spinUpSeconds;
  if (state.spinUpLeft > 0 && duty > 0) {
    state.spinUpLeft -= dt;
    state.applied = duty;
    return std::max(duty, config.spinUpDuty);
  }
  state.spinUpLeft = 0;
  state.applied = duty;
  return duty;
}

std::vector<CurvePoint> presetCurve(Preset preset) {
  switch (preset) {
    case Preset::Silent:
      return {{40, 20}, {60, 35}, {75, 60}, {85, 100}};
    case Preset::Balanced:
      return {{35, 30}, {55, 45}, {70, 70}, {80, 100}};
    case Preset::Performance:
      return {{30, 45}, {50, 60}, {65, 85}, {75, 100}};
    case Preset::FullSpeed:
      return {{0, 100}};
    case Preset::Firmware:
      break;
  }
  return {};
}

ChannelConfig presetConfig(Preset preset, double stopDuty) {
  ChannelConfig c;
  switch (preset) {
    case Preset::Firmware:
      c.mode = Mode::Firmware;
      return c;
    case Preset::FullSpeed:
      c.mode = Mode::Fixed;
      c.fixedDuty = 100;
      return c;
    default:
      break;
  }
  c.mode = Mode::Curve;
  c.points = presetCurve(preset);
  // Keep a margin above the measured stall point.
  if (stopDuty > 0) c.minDuty = std::max(c.minDuty, std::min(stopDuty + 5, 50.0));
  return c;
}

// ---- Calibrator --------------------------------------------------------

const std::vector<double>& calibrationSteps() {
  static const std::vector<double> steps = {100, 80, 60, 50, 40, 30, 25, 20, 15, 10, 5, 0};
  return steps;
}

bool CardCurve::set() const {
  return std::any_of(points.begin(), points.end(), [](const CurvePoint& p) { return p.temp != 0 || p.duty != 0; });
}

std::optional<CardCurve> parseCardCurve(const std::string& text) {
  CardCurve card;
  std::istringstream in(text);
  for (std::string line; std::getline(in, line);) {
    int i = 0, a = 0, b = 0;
    if (std::sscanf(line.c_str(), "%d: %dC %d%%", &i, &a, &b) == 3) {
      if (i != static_cast<int>(card.points.size()) || i >= 16) return std::nullopt;
      card.points.push_back({static_cast<double>(a), static_cast<double>(b)});
    } else if (std::sscanf(line.c_str(), "FAN_CURVE(hotspot temp): %dC %dC", &a, &b) == 2) {
      card.tempMin = a;
      card.tempMax = b;
    } else if (std::sscanf(line.c_str(), "FAN_CURVE(fan speed): %d%% %d%%", &a, &b) == 2) {
      card.dutyMin = a;
      card.dutyMax = b;
    }
  }
  if (card.points.size() < 2 || !(card.tempMin < card.tempMax) || !(card.dutyMin < card.dutyMax)) return std::nullopt;
  return card;
}

std::vector<CurvePoint> fitCardCurve(const CardCurve& card, std::vector<CurvePoint> wanted) {
  const size_t before = card.points.size() - 1;  // the last one is the top
  const double low = std::ceil(card.tempMin), top = std::floor(card.tempMax);
  if (card.points.size() < 2 || top - low < static_cast<double>(before)) return {};
  std::sort(wanted.begin(), wanted.end(), [](const CurvePoint& a, const CurvePoint& b) { return a.temp < b.temp; });
  std::vector<double> at;
  for (const CurvePoint& p : wanted) {
    const double t = std::round(p.temp);
    if (t >= low && t < top && (at.empty() || t > at.back())) at.push_back(t);
  }
  const auto duty = [&](double t) { return t >= top ? card.dutyMax : evaluateCurve(wanted, t); };
  // Too many: out with the one whose neighbours come closest to it.
  while (at.size() > before) {
    size_t least = 0;
    double error = std::numeric_limits<double>::infinity();
    for (size_t i = 0; i < at.size(); i++) {
      const double next = i + 1 < at.size() ? at[i + 1] : top, prev = i > 0 ? at[i - 1] : next;
      const double without =
          i > 0 ? duty(prev) + (duty(next) - duty(prev)) * (at[i] - prev) / (next - prev) : duty(next);
      if (std::abs(duty(at[i]) - without) >= error) continue;
      error = std::abs(duty(at[i]) - without);
      least = i;
    }
    at.erase(at.begin() + static_cast<std::ptrdiff_t>(least));
  }
  // Too few: more of them in the widest gaps, which changes nothing.
  while (at.size() < before) {
    std::vector<double> ends{low - 1};
    ends.insert(ends.end(), at.begin(), at.end());
    ends.push_back(top);
    size_t widest = 1;
    for (size_t i = 2; i < ends.size(); i++)
      if (ends[i] - ends[i - 1] > ends[widest] - ends[widest - 1]) widest = i;
    at.insert(at.begin() + static_cast<std::ptrdiff_t>(widest - 1),
              std::max(low, std::floor((ends[widest] + ends[widest - 1]) / 2)));
  }
  std::vector<CurvePoint> out;
  double most = card.dutyMin;
  for (const double t : at) {
    most = std::max(most, std::clamp(std::ceil(duty(t)), card.dutyMin, card.dutyMax));
    out.push_back({t, most});
  }
  out.push_back({top, card.dutyMax});
  return out;
}

std::vector<std::string> cardCurveLines(const std::vector<CurvePoint>& points) {
  if (points.empty()) return {"r"};
  std::vector<std::string> lines;
  lines.reserve(points.size() + 1);
  for (size_t i = 0; i < points.size(); i++)
    lines.push_back(std::to_string(i) + " " + std::to_string(std::lround(points[i].temp)) + " " +
                    std::to_string(std::lround(points[i].duty)));
  lines.push_back("c");
  return lines;
}

std::vector<CurvePoint> cardPoints(const ChannelConfig& config) {
  if (config.mode == Mode::Curve) return config.points;
  return {{0, config.fixedDuty}, {kEmergencyTemp, config.fixedDuty}};
}

Calibrator::Calibrator(int fanCount, double holdSeconds, double abortTemp)
    : fanCount_(fanCount), hold_(holdSeconds), abortTemp_(abortTemp) {}

double Calibrator::progress() const {
  if (phase_ == Phase::Done) return 1;
  const double steps = static_cast<double>(calibrationSteps().size());
  if (phase_ == Phase::Sweep) return 0.8 * (static_cast<double>(stepIndex_) + std::min(1.0, elapsed_ / hold_)) / steps;
  return 0.8 + 0.2 * std::min(1.0, startProbe_ / 60.0);
}

void Calibrator::cancel() {
  if (phase_ != Phase::Done) finish(false, "cancelled");
}

void Calibrator::finish(bool ok, const std::string& error) {
  phase_ = Phase::Done;
  result_.ok = ok;
  result_.error = error;
}

void Calibrator::finishSweep() {
  const auto& steps = calibrationSteps();
  // The paired fan is the one that slowed down the most, relative to its
  // full-speed reading; a fan on another header barely changes.
  int best = -1;
  double bestDrop = 0;
  for (int f = 0; f < fanCount_; f++) {
    const double top = sweep_.front()[static_cast<size_t>(f)];
    const double low = sweep_.back()[static_cast<size_t>(f)];
    if (!std::isfinite(top) || top < 150) continue;
    const double drop = (top - (std::isfinite(low) ? low : 0)) / top;
    if (drop > bestDrop) {
      bestDrop = drop;
      best = f;
    }
  }
  if (best < 0 || bestDrop < 0.25) {
    finish(false, "no fan responded");
    return;
  }
  result_.pairedFan = best;
  result_.maxRpm = sweep_.front()[static_cast<size_t>(best)];
  result_.table.clear();
  double lowestRunning = -1;
  for (size_t i = 0; i < steps.size(); i++) {
    const double rpm = sweep_[i][static_cast<size_t>(best)];
    result_.table.emplace_back(steps[i], std::isfinite(rpm) ? rpm : 0);
    if (std::isfinite(rpm) && rpm > 0) lowestRunning = steps[i];
  }
  const bool stops = !(sweep_.back()[static_cast<size_t>(best)] > 0);
  if (!stops) {
    result_.stopDuty = 0;
    result_.startDuty = 0;
    finish(true, "");
    return;
  }
  result_.stopDuty = std::max(0.0, lowestRunning);
  phase_ = Phase::Start;
  startProbe_ = 0;
  elapsed_ = 0;
}

Calibrator::Step Calibrator::tick(const std::vector<double>& rpms, double temp, double dt) {
  if (phase_ == Phase::Done) return {100, true};
  if (std::isfinite(temp) && temp >= abortTemp_) {
    finish(false, "too hot");
    return {100, true};
  }
  // It stops the fan for a while: not without seeing how hot it gets.
  blind_ = std::isfinite(temp) ? 0 : blind_ + dt;
  if (blind_ > kCalibrationBlindSeconds) {
    finish(false, "no temperature");
    return {100, true};
  }
  const auto& steps = calibrationSteps();
  elapsed_ += dt;
  if (phase_ == Phase::Sweep) {
    // The first step holds longer: fans ramp up from wherever they were.
    const double hold = stepIndex_ == 0 ? hold_ * 1.5 : hold_;
    if (elapsed_ >= hold) {
      std::vector<double> sample(static_cast<size_t>(fanCount_), NAN);
      for (size_t f = 0; f < sample.size() && f < rpms.size(); f++) sample[f] = rpms[f];
      sweep_.push_back(sample);
      elapsed_ = 0;
      if (++stepIndex_ >= steps.size()) {
        finishSweep();
        if (phase_ == Phase::Done) return {100, true};
        return {5, false};
      }
    }
    return {steps[stepIndex_], false};
  }
  // Start phase: from standstill, +5 % every hold until the fan turns.
  const double rpm =
      static_cast<size_t>(result_.pairedFan) < rpms.size() ? rpms[static_cast<size_t>(result_.pairedFan)] : NAN;
  const double probe = 5 + startProbe_;
  if (elapsed_ >= hold_) {
    if (std::isfinite(rpm) && rpm > 0) {
      result_.startDuty = probe;
      finish(true, "");
      return {100, true};
    }
    elapsed_ = 0;
    startProbe_ += 5;
    if (5 + startProbe_ > 70) {
      result_.startDuty = 70;  // never seen it start: assume a strong kick
      finish(true, "");
      return {100, true};
    }
  }
  return {5 + startProbe_, false};
}

}  // namespace lhw::fan
