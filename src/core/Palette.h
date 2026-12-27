#pragma once

// The app's two colour schemes, each also with more contrast, as plain RGB
// values, so tests can check that text stays readable on every background and
// that no colour is shared between roles (the UI recolours a running window by
// matching colours to their role).

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace lhw {

struct Rgb {
  uint8_t r = 0, g = 0, b = 0;
  bool operator==(const Rgb& o) const { return r == o.r && g == o.g && b == o.b; }
  bool operator!=(const Rgb& o) const { return !(*this == o); }
};

enum class ColorScheme { Dark, Light };
// High: for whoever needs it to read. Text and edges stand out more, and the
// backgrounds are plain.
enum class Contrast { Normal, High };

// Roles, in the order of PaletteTokens::all().
enum class ColorRole {
  Window,
  Sidebar,
  Surface,
  Card,
  CardHover,
  Border,
  Grid,
  Text,
  Muted,
  Faint,
  Accent,
  Sky,
  Blue,
  Violet,
  Pink,
  Heat,
  Ok,  // from here on: how things stand, never which one of several
  Warn,
  Danger,
};
constexpr size_t kColorRoles = 19;

struct PaletteTokens {
  std::array<Rgb, kColorRoles> colors{};
  Rgb operator[](ColorRole role) const { return colors[static_cast<size_t>(role)]; }
};

const PaletteTokens& paletteFor(ColorScheme scheme, Contrast contrast);
// The role `color` has in any of them, if it has one.
std::optional<ColorRole> roleOf(Rgb color);

// Where a colour goes in a gradient: to the next hue around the wheel, along
// the line of the app's icon (teal, blue, violet), so that what is between the
// two is a clean colour as well. A colour without hue goes nowhere.
ColorRole partnerOf(ColorRole role);

// `t` of the way from one colour to another as the eye sees it (in OKLab):
// between their RGB values there would be mud.
Rgb blend(Rgb from, Rgb to, double t);

// The colours of a value from the bottom of its scale (0) to the top (1), for
// lines, dots and bars; see readable() for text.
struct ScaleStop {
  double at;
  Rgb color;
};
// A load: never the colours of an error, for a full load is none.
const std::vector<ScaleStop>& loadScale(ColorScheme scheme, Contrast contrast);
// A temperature, as a share of its limit: calm, warm, hot, too hot. Between
// teal and amber it goes through a clean green: straight on lies olive.
const std::vector<ScaleStop>& heatScale(ColorScheme scheme, Contrast contrast);
constexpr double kWarm = 0.66;  // from here on it is
Rgb onScale(const std::vector<ScaleStop>& scale, double t);

// `color` as text of the usual size: as near to it as can be read on a card
// (4.5 to 1, WCAG AA; 7 to 1, AAA, with high contrast).
Rgb readable(Rgb color, ColorScheme scheme, Contrast contrast);

// The colours of the lines of a chart, in this order: those next to each
// other are told apart also by who does not see red or green.
const std::vector<ColorRole>& seriesRoles();

// WCAG 2 relative luminance (0 black .. 1 white) and contrast ratio (1..21).
double relativeLuminance(Rgb color);
double contrastRatio(Rgb a, Rgb b);

// What the user picked: follow the desktop, or a fixed scheme.
enum class ThemeChoice { System, Dark, Light };
const char* themeChoiceId(ThemeChoice choice);  // "system", "dark", "light"
std::optional<ThemeChoice> parseThemeChoice(const std::string& id);
// The scheme to show; dark when following a desktop that has no preference.
ColorScheme resolveScheme(ThemeChoice choice, std::optional<ColorScheme> desktop);
// org.freedesktop.appearance color-scheme: 1 dark, 2 light, 0 (or anything
// else) no preference.
std::optional<ColorScheme> schemeFromPortal(uint32_t value);

enum class ContrastChoice { System, Normal, High };
const char* contrastChoiceId(ContrastChoice choice);  // "system", "normal", "high"
std::optional<ContrastChoice> parseContrastChoice(const std::string& id);
Contrast resolveContrast(ContrastChoice choice, Contrast desktop);
// org.freedesktop.appearance contrast: 1 high, anything else normal.
Contrast contrastFromPortal(uint32_t value);

}  // namespace lhw
