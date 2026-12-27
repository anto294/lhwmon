#include "Palette.h"

#include <algorithm>
#include <cmath>

namespace lhw {

namespace {

constexpr Rgb hex(uint32_t v) {
  return {static_cast<uint8_t>((v >> 16U) & 0xffU), static_cast<uint8_t>((v >> 8U) & 0xffU),
          static_cast<uint8_t>(v & 0xffU)};
}

// Same order as ColorRole. The hues are even in lightness where they stand
// for quantities, and apart in it where who does not see red or green would
// take one for the other (teal and pink, blue and violet).
constexpr PaletteTokens kDark{{
    hex(0x0a0c15),  // window
    hex(0x0f111b),  // sidebar
    hex(0x121520),  // surface
    hex(0x191c2a),  // card
    hex(0x222737),  // card hover
    hex(0x2d3344),  // border
    hex(0x272b3a),  // grid
    hex(0xeef0f6),  // text
    hex(0xa8aec2),  // muted
    hex(0x858ba1),  // faint
    hex(0x2ee1c9),  // accent: teal
    hex(0x62ccfb),  // sky
    hex(0x66a8ff),  // blue
    hex(0x946ffb),  // violet
    hex(0xf14ca1),  // pink
    hex(0xff964d),  // heat: orange
    hex(0x4ade7d),  // ok
    hex(0xfdcf34),  // warn
    hex(0xf53b4e),  // danger
}};

// Light: the same hues, deep enough to read on white.
constexpr PaletteTokens kLight{{
    hex(0xf4f6fa),  // window
    hex(0xeceef5),  // sidebar
    hex(0xfafbfd),  // surface
    hex(0xffffff),  // card
    hex(0xeff1f7),  // card hover
    hex(0xd8dbe6),  // border
    hex(0xe5e8ef),  // grid
    hex(0x161a29),  // text
    hex(0x4e546a),  // muted
    hex(0x6c7288),  // faint
    hex(0x08857a),  // accent: teal
    hex(0x178dbc),  // sky
    hex(0x166be5),  // blue
    hex(0x6d28dd),  // violet
    hex(0xb30169),  // pink
    hex(0xd05800),  // heat: orange
    hex(0x027d3b),  // ok
    hex(0xaa6304),  // warn
    hex(0xc0041f),  // danger
}};

// With more contrast the hues give way: 7 to 1 on black, on white enough to
// tell them apart still (5.5 to 1 and more).
constexpr PaletteTokens kDarkHigh{{
    hex(0x020204),  // window
    hex(0x07080c),  // sidebar
    hex(0x0b0c12),  // surface
    hex(0x0f1118),  // card
    hex(0x252b3a),  // card hover
    hex(0x8d94ab),  // border
    hex(0x3f465a),  // grid
    hex(0xfdfdff),  // text
    hex(0xdcdfeb),  // muted
    hex(0xc0c5d6),  // faint
    hex(0x0dedd8),  // accent: teal
    hex(0x19d1ff),  // sky
    hex(0x40acff),  // blue
    hex(0x9c92ff),  // violet
    hex(0xfe6aab),  // pink
    hex(0xffa235),  // heat: orange
    hex(0x79ec66),  // ok
    hex(0xf9e12a),  // warn
    hex(0xff8a86),  // danger
}};

constexpr PaletteTokens kLightHigh{{
    hex(0xfbfbfe),  // window
    hex(0xf0f1f7),  // sidebar
    hex(0xfefeff),  // surface
    hex(0xffffff),  // card
    hex(0xdfe2ed),  // card hover
    hex(0x5b6177),  // border
    hex(0xc3c8d6),  // grid
    hex(0x000000),  // text
    hex(0x242938),  // muted
    hex(0x3b4155),  // faint
    hex(0x035a53),  // accent: teal
    hex(0x005e90),  // sky
    hex(0x140af6),  // blue
    hex(0x5e01e7),  // violet
    hex(0xae026e),  // pink
    hex(0x9e3900),  // heat: orange
    hex(0x065d00),  // ok
    hex(0x795c02),  // warn
    hex(0x8a001b),  // danger
}};

double channel(uint8_t v) {
  const double c = v / 255.0;
  return c <= 0.04045 ? c / 12.92 : std::pow((c + 0.055) / 1.055, 2.4);
}

uint8_t encoded(double linear) {
  const double c = std::clamp(linear, 0.0, 1.0);
  return static_cast<uint8_t>(std::lround(255 * (c <= 0.0031308 ? 12.92 * c : 1.055 * std::pow(c, 1 / 2.4) - 0.055)));
}

// Björn Ottosson's OKLab: equal steps look equal.
using Lab = std::array<double, 3>;

Lab toLab(Rgb c) {
  const double r = channel(c.r), g = channel(c.g), b = channel(c.b);
  const double l = std::cbrt(0.4122214708 * r + 0.5363325363 * g + 0.0514459929 * b);
  const double m = std::cbrt(0.2119034982 * r + 0.6806995451 * g + 0.1073969566 * b);
  const double s = std::cbrt(0.0883024619 * r + 0.2817188376 * g + 0.6299787005 * b);
  return {0.2104542553 * l + 0.7936177850 * m - 0.0040720468 * s,
          1.9779984951 * l - 2.4285922050 * m + 0.4505937099 * s,
          0.0259040371 * l + 0.7827717662 * m - 0.8086757660 * s};
}

Rgb fromLab(const Lab& c) {
  const double l = std::pow(c[0] + 0.3963377774 * c[1] + 0.2158037573 * c[2], 3);
  const double m = std::pow(c[0] - 0.1055613458 * c[1] - 0.0638541728 * c[2], 3);
  const double s = std::pow(c[0] - 0.0894841775 * c[1] - 1.2914855480 * c[2], 3);
  return {encoded(4.0767416621 * l - 3.3077115913 * m + 0.2309699292 * s),
          encoded(-1.2684380046 * l + 2.6097574011 * m - 0.3413193965 * s),
          encoded(-0.0041960863 * l - 0.7034186147 * m + 1.7076147010 * s)};
}

}  // namespace

const PaletteTokens& paletteFor(ColorScheme scheme, Contrast contrast) {
  if (contrast == Contrast::High) return scheme == ColorScheme::Light ? kLightHigh : kDarkHigh;
  return scheme == ColorScheme::Light ? kLight : kDark;
}

std::optional<ColorRole> roleOf(Rgb color) {
  for (const PaletteTokens* p : {&kDark, &kLight, &kDarkHigh, &kLightHigh})
    for (size_t i = 0; i < kColorRoles; i++)
      if (p->colors[i] == color) return static_cast<ColorRole>(i);
  return std::nullopt;
}

ColorRole partnerOf(ColorRole role) {
  switch (role) {
    case ColorRole::Ok:
      return ColorRole::Accent;
    case ColorRole::Accent:
    case ColorRole::Sky:
      return ColorRole::Blue;
    case ColorRole::Blue:
      return ColorRole::Violet;
    case ColorRole::Violet:
    case ColorRole::Danger:
      return ColorRole::Pink;
    case ColorRole::Pink:
    case ColorRole::Warn:
      return ColorRole::Heat;
    case ColorRole::Heat:
      return ColorRole::Danger;
    default:
      return role;
  }
}

Rgb blend(Rgb from, Rgb to, double t) {
  // The ends as they are, without what rounding there and back would change.
  if (!(t > 0)) return from;
  if (t >= 1) return to;
  const Lab a = toLab(from), b = toLab(to);
  return fromLab({a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t, a[2] + (b[2] - a[2]) * t});
}

namespace {

// A scale for each palette, made once.
struct Scales {
  std::vector<ScaleStop> dark, light, darkHigh, lightHigh;
  const std::vector<ScaleStop>& of(ColorScheme scheme, Contrast contrast) const {
    if (contrast == Contrast::High) return scheme == ColorScheme::Light ? lightHigh : darkHigh;
    return scheme == ColorScheme::Light ? light : dark;
  }
};

}  // namespace

const std::vector<ScaleStop>& loadScale(ColorScheme scheme, Contrast contrast) {
  static const auto make = [](const PaletteTokens& p) {
    return std::vector<ScaleStop>{{0.0, p[ColorRole::Accent]},
                                  {0.45, p[ColorRole::Blue]},
                                  {0.75, p[ColorRole::Violet]},
                                  {1.0, p[ColorRole::Pink]}};
  };
  static const Scales scales{make(kDark), make(kLight), make(kDarkHigh), make(kLightHigh)};
  return scales.of(scheme, contrast);
}

const std::vector<ScaleStop>& heatScale(ColorScheme scheme, Contrast contrast) {
  // On white the amber of a warning is a brown: a line can be of real gold.
  static const auto make = [](const PaletteTokens& p, Rgb green, Rgb gold, Rgb amber) {
    return std::vector<ScaleStop>{
        {0.55, p[ColorRole::Accent]}, {0.61, green}, {kWarm, gold}, {0.76, amber}, {0.86, p[ColorRole::Heat]},
        {0.96, p[ColorRole::Danger]}};
  };
  static const Scales scales{make(kDark, hex(0xaae565), kDark[ColorRole::Warn], hex(0xffb83c)),
                             make(kLight, hex(0x55941c), hex(0xb98705), hex(0xc27402)),
                             make(kDarkHigh, hex(0xb9f04c), kDarkHigh[ColorRole::Warn], hex(0xffc42e)),
                             make(kLightHigh, hex(0x3b6a00), kLightHigh[ColorRole::Warn], hex(0x8c4a00))};
  return scales.of(scheme, contrast);
}

Rgb onScale(const std::vector<ScaleStop>& scale, double t) {
  if (!(t > scale.front().at)) return scale.front().color;
  for (size_t i = 1; i < scale.size(); i++) {
    const ScaleStop &a = scale[i - 1], &b = scale[i];
    if (t < b.at) return blend(a.color, b.color, (t - a.at) / (b.at - a.at));
  }
  return scale.back().color;
}

Rgb readable(Rgb color, ColorScheme scheme, Contrast contrast) {
  const PaletteTokens& p = paletteFor(scheme, contrast);
  const double enough = contrast == Contrast::High ? 7 : 4.5;
  for (int i = 0; i < 20; i++) {
    const Rgb c = blend(color, p[ColorRole::Text], i / 20.0);
    if (contrastRatio(c, p[ColorRole::Card]) >= enough) return c;
  }
  return p[ColorRole::Text];
}

const std::vector<ColorRole>& seriesRoles() {
  static const std::vector<ColorRole> roles{ColorRole::Accent, ColorRole::Heat, ColorRole::Violet,
                                            ColorRole::Pink,   ColorRole::Sky,  ColorRole::Danger,
                                            ColorRole::Warn,   ColorRole::Blue, ColorRole::Ok};
  return roles;
}

double relativeLuminance(Rgb c) { return 0.2126 * channel(c.r) + 0.7152 * channel(c.g) + 0.0722 * channel(c.b); }

double contrastRatio(Rgb a, Rgb b) {
  const double la = relativeLuminance(a), lb = relativeLuminance(b);
  return la > lb ? (la + 0.05) / (lb + 0.05) : (lb + 0.05) / (la + 0.05);
}

const char* themeChoiceId(ThemeChoice choice) {
  switch (choice) {
    case ThemeChoice::Dark:
      return "dark";
    case ThemeChoice::Light:
      return "light";
    case ThemeChoice::System:
      break;
  }
  return "system";
}

std::optional<ThemeChoice> parseThemeChoice(const std::string& id) {
  if (id == "system") return ThemeChoice::System;
  if (id == "dark") return ThemeChoice::Dark;
  if (id == "light") return ThemeChoice::Light;
  return std::nullopt;
}

ColorScheme resolveScheme(ThemeChoice choice, std::optional<ColorScheme> desktop) {
  switch (choice) {
    case ThemeChoice::Dark:
      return ColorScheme::Dark;
    case ThemeChoice::Light:
      return ColorScheme::Light;
    case ThemeChoice::System:
      break;
  }
  return desktop.value_or(ColorScheme::Dark);
}

std::optional<ColorScheme> schemeFromPortal(uint32_t value) {
  if (value == 1) return ColorScheme::Dark;
  if (value == 2) return ColorScheme::Light;
  return std::nullopt;
}

const char* contrastChoiceId(ContrastChoice choice) {
  switch (choice) {
    case ContrastChoice::Normal:
      return "normal";
    case ContrastChoice::High:
      return "high";
    case ContrastChoice::System:
      break;
  }
  return "system";
}

std::optional<ContrastChoice> parseContrastChoice(const std::string& id) {
  if (id == "system") return ContrastChoice::System;
  if (id == "normal") return ContrastChoice::Normal;
  if (id == "high") return ContrastChoice::High;
  return std::nullopt;
}

Contrast resolveContrast(ContrastChoice choice, Contrast desktop) {
  switch (choice) {
    case ContrastChoice::Normal:
      return Contrast::Normal;
    case ContrastChoice::High:
      return Contrast::High;
    case ContrastChoice::System:
      break;
  }
  return desktop;
}

Contrast contrastFromPortal(uint32_t value) { return value == 1 ? Contrast::High : Contrast::Normal; }

}  // namespace lhw
