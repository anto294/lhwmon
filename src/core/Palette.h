#pragma once

// The app's two colour schemes as plain RGB values, so tests can check
// that text stays readable on every background and that no colour is
// shared between roles (the UI recolours a running window by matching
// colours to their role).

#include <array>
#include <cstdint>
#include <optional>
#include <string>

namespace lhw {

struct Rgb {
  uint8_t r = 0, g = 0, b = 0;
  bool operator==(const Rgb& o) const { return r == o.r && g == o.g && b == o.b; }
  bool operator!=(const Rgb& o) const { return !(*this == o); }
};

enum class ColorScheme { Dark, Light };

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
  Blue,
  Violet,
  Pink,
  Ok,
  Warn,
  Danger,
};
constexpr size_t kColorRoles = 17;

struct PaletteTokens {
  std::array<Rgb, kColorRoles> colors{};
  Rgb operator[](ColorRole role) const { return colors[static_cast<size_t>(role)]; }
};

const PaletteTokens& paletteFor(ColorScheme scheme);
// The role `color` has in either scheme, if any.
std::optional<ColorRole> roleOf(Rgb color);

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

}  // namespace lhw
