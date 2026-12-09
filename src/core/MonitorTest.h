#pragma once

#include <cstdint>
#include <string>
#include <vector>

// Monitor test patterns: the arithmetic behind them, kept apart from the
// drawing so it can be tested. Everything is in device pixels and 8-bit
// levels (0..255), as the screen gets them.
namespace lhw {

enum class PatternGroup { Calibration, Geometry, Colour, Motion };

struct PatternSpec {
  const char* id;  // "black-level", "grid", "red", ...
  PatternGroup group;
};
// In the order they are shown.
const std::vector<PatternSpec>& monitorPatterns();
int patternIndex(const std::string& id);  // -1 if unknown

// The grey a 1-pixel black/white line pattern averages to on a display of
// this gamma: 255 · 0.5^(1/γ). Where the lines and a solid patch of this
// level look the same from a distance, that is the display's gamma.
int gammaGray(double gamma);

// Near-black steps shown on black (1..n) and near-white steps on white
// (255-n..254): a well set display tells them all apart.
std::vector<int> blackSteps(int n = 16);
std::vector<int> whiteSteps(int n = 16);

// Level at column x of a left-to-right ramp `width` wide: smooth (steps 0)
// or in `steps` even bands, from 0 to 255 both ways included.
int rampLevel(int x, int width, int steps = 0);

// Grid spacing that fits the screen exactly where it can: a divisor of both
// sides giving about 24 columns; otherwise width / 24.
int gridStep(int width, int height);

// Moving-picture test: frames shown per second from frame timestamps
// (seconds), over the last `window` seconds; 0 with fewer than two frames.
double frameRate(const std::vector<double>& times, double window = 1.0);

struct Rgb {
  uint8_t r, g, b;
};
// Colour bars: white, yellow, cyan, green, magenta, red, blue, black at 75 %.
std::vector<Rgb> colourBars();

}  // namespace lhw
