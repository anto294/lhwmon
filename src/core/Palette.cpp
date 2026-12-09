#include "Palette.h"

#include <cmath>

namespace lhw {

namespace {

constexpr Rgb hex(uint32_t v) {
  return {static_cast<uint8_t>((v >> 16U) & 0xffU), static_cast<uint8_t>((v >> 8U) & 0xffU),
          static_cast<uint8_t>(v & 0xffU)};
}

// Same order as ColorRole.
constexpr PaletteTokens kDark{{
    hex(0x0d1016),  // window
    hex(0x11141b),  // sidebar
    hex(0x161a23),  // surface
    hex(0x1a1f2a),  // card
    hex(0x202633),  // card hover
    hex(0x262c3a),  // border
    hex(0x222834),  // grid
    hex(0xe8ebf1),  // text
    hex(0x8b94a8),  // muted
    hex(0x5c6578),  // faint
    hex(0x2dd4bf),  // accent: teal
    hex(0x60a5fa),  // blue
    hex(0xa78bfa),  // violet
    hex(0xf472b6),  // pink
    hex(0x34d399),  // ok
    hex(0xfbbf24),  // warn
    hex(0xfb7185),  // danger
}};

// Light: the same hues, deep enough to read on white.
constexpr PaletteTokens kLight{{
    hex(0xf3f5f9),  // window
    hex(0xe9edf3),  // sidebar
    hex(0xfcfdfe),  // surface
    hex(0xffffff),  // card
    hex(0xeef1f6),  // card hover
    hex(0xd6dce6),  // border
    hex(0xe4e8ef),  // grid
    hex(0x161b26),  // text
    hex(0x515b6f),  // muted
    hex(0x7d879b),  // faint
    hex(0x0b8577),  // accent: teal
    hex(0x2563eb),  // blue
    hex(0x7c3aed),  // violet
    hex(0xc0267a),  // pink
    hex(0x047857),  // ok
    hex(0xa35f00),  // warn
    hex(0xc81e45),  // danger
}};

double channel(uint8_t v) {
  const double c = v / 255.0;
  return c <= 0.04045 ? c / 12.92 : std::pow((c + 0.055) / 1.055, 2.4);
}

}  // namespace

const PaletteTokens& paletteFor(ColorScheme scheme) { return scheme == ColorScheme::Light ? kLight : kDark; }

std::optional<ColorRole> roleOf(Rgb color) {
  for (const PaletteTokens* p : {&kDark, &kLight})
    for (size_t i = 0; i < kColorRoles; i++)
      if (p->colors[i] == color) return static_cast<ColorRole>(i);
  return std::nullopt;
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

}  // namespace lhw
