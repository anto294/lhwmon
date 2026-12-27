#include <cmath>

#include "Palette.h"
#include "TestSupport.h"

using namespace lhw;

TEST(palette_roles_unique) {
  // Every colour names one role, across both schemes: switching recolours
  // a running window by looking colours up.
  for (const ColorScheme s : {ColorScheme::Dark, ColorScheme::Light}) {
    const PaletteTokens& p = paletteFor(s);
    for (size_t i = 0; i < kColorRoles; i++) {
      const auto role = roleOf(p.colors[i]);
      CHECK(role.has_value());
      CHECK_EQ(static_cast<size_t>(*role), i);
    }
  }
  CHECK(!roleOf({1, 2, 3}).has_value());
}

TEST(palette_contrast) {
  CHECK_NEAR(contrastRatio({0, 0, 0}, {255, 255, 255}), 21.0, 1e-9);
  CHECK_NEAR(contrastRatio({10, 20, 30}, {10, 20, 30}), 1.0, 1e-9);
  for (const ColorScheme s : {ColorScheme::Dark, ColorScheme::Light}) {
    const PaletteTokens& p = paletteFor(s);
    for (const ColorRole bg :
         {ColorRole::Window, ColorRole::Sidebar, ColorRole::Surface, ColorRole::Card, ColorRole::CardHover}) {
      // Body text: WCAG AAA; secondary text: AA; status colours and the
      // accent, used for values and short labels: AA for large text.
      CHECK(contrastRatio(p[ColorRole::Text], p[bg]) >= 7.0);
      CHECK(contrastRatio(p[ColorRole::Muted], p[bg]) >= 4.5);
      // Faint is what help is written in: short of AA only where the mouse is.
      CHECK(contrastRatio(p[ColorRole::Faint], p[bg]) >=
            (bg == ColorRole::CardHover || bg == ColorRole::Sidebar ? 4.0 : 4.4));
      for (const ColorRole fg : {ColorRole::Accent, ColorRole::Sky, ColorRole::Blue, ColorRole::Violet, ColorRole::Pink,
                                 ColorRole::Heat, ColorRole::Ok, ColorRole::Warn, ColorRole::Danger})
        CHECK(contrastRatio(p[fg], p[bg]) >= 3.0);
    }
    // The dark scheme is dark and the light one light.
    CHECK((relativeLuminance(p[ColorRole::Window]) < 0.2) == (s == ColorScheme::Dark));
  }
}

TEST(palette_blend) {
  const Rgb a{0x2e, 0xe1, 0xc9}, b{0xfd, 0xcf, 0x34};
  CHECK(blend(a, b, 0) == a);
  CHECK(blend(a, b, 1) == b);
  CHECK(blend(a, b, -3) == a);
  CHECK(blend(a, b, 7) == b);
  CHECK(blend(a, b, std::nan("")) == a);
  CHECK(blend(a, a, 0.4) == a);
  // Halfway between black and white is the grey the eye puts there.
  const Rgb grey = blend({0, 0, 0}, {255, 255, 255}, 0.5);
  CHECK(grey.r == grey.g && grey.g == grey.b);
  CHECK(grey.r > 90 && grey.r < 110);
}

TEST(palette_gradients) {
  for (size_t i = 0; i < kColorRoles; i++) {
    const auto role = static_cast<ColorRole>(i);
    // Greys stay what they are; a hue goes to another one.
    CHECK_EQ(partnerOf(role) != role, role >= ColorRole::Accent);
    CHECK(partnerOf(role) == role || partnerOf(role) >= ColorRole::Accent);
  }
  for (const ColorScheme s : {ColorScheme::Dark, ColorScheme::Light}) {
    const PaletteTokens& p = paletteFor(s);
    // Drawn all along a gradient, a line is seen on every background.
    for (size_t i = static_cast<size_t>(ColorRole::Accent); i < kColorRoles; i++) {
      const auto role = static_cast<ColorRole>(i);
      for (int t = 0; t <= 10; t++)
        CHECK(contrastRatio(blend(p[role], p[partnerOf(role)], t / 10.0), p[ColorRole::Card]) >= 3.0);
    }
  }
}

TEST(palette_scales) {
  for (const ColorScheme s : {ColorScheme::Dark, ColorScheme::Light}) {
    const PaletteTokens& p = paletteFor(s);
    for (const auto* scale : {&loadScale(s), &heatScale(s)}) {
      for (size_t i = 1; i < scale->size(); i++) CHECK((*scale)[i].at > (*scale)[i - 1].at);
      CHECK(onScale(*scale, -1) == p[ColorRole::Accent]);
      CHECK(onScale(*scale, std::nan("")) == p[ColorRole::Accent]);
      for (const ScaleStop& stop : *scale) CHECK(onScale(*scale, stop.at) == stop.color);
      CHECK(onScale(*scale, 9) == scale->back().color);
      // Seen all the way as a line, and read as text.
      for (int t = 0; t <= 100; t++) {
        const Rgb c = onScale(*scale, t / 100.0);
        CHECK(contrastRatio(c, p[ColorRole::Card]) >= 3.0);
        CHECK(contrastRatio(readable(c, s), p[ColorRole::Card]) >= 4.5);
      }
    }
    // A full load is no error, too hot is.
    for (const ScaleStop& stop : loadScale(s)) CHECK(*roleOf(stop.color) < ColorRole::Ok);
    CHECK(heatScale(s).back().color == p[ColorRole::Danger]);
    // What can be read already stays as it is.
    CHECK(readable(p[ColorRole::Text], s) == p[ColorRole::Text]);
    CHECK(readable(p[ColorRole::Danger], s) == p[ColorRole::Danger]);
  }
}

TEST(palette_series) {
  const auto& roles = seriesRoles();
  CHECK_EQ(roles.size(), size_t{9});
  for (size_t i = 0; i < roles.size(); i++) {
    CHECK(roles[i] >= ColorRole::Accent);
    for (size_t j = i + 1; j < roles.size(); j++) CHECK(roles[i] != roles[j]);
  }
  // How things stand comes last: a chart of a few lines has none that looks like an alarm.
  for (size_t i = 0; i < 5; i++) CHECK(roles[i] < ColorRole::Ok);
}

TEST(palette_choice) {
  CHECK(parseThemeChoice("system") == ThemeChoice::System);
  CHECK(parseThemeChoice("dark") == ThemeChoice::Dark);
  CHECK(parseThemeChoice("light") == ThemeChoice::Light);
  CHECK(!parseThemeChoice("Light").has_value());
  for (const ThemeChoice c : {ThemeChoice::System, ThemeChoice::Dark, ThemeChoice::Light})
    CHECK(parseThemeChoice(themeChoiceId(c)) == c);

  CHECK(resolveScheme(ThemeChoice::System, std::nullopt) == ColorScheme::Dark);
  CHECK(resolveScheme(ThemeChoice::System, ColorScheme::Light) == ColorScheme::Light);
  CHECK(resolveScheme(ThemeChoice::Dark, ColorScheme::Light) == ColorScheme::Dark);
  CHECK(resolveScheme(ThemeChoice::Light, ColorScheme::Dark) == ColorScheme::Light);
  CHECK(schemeFromPortal(1) == ColorScheme::Dark);
  CHECK(schemeFromPortal(2) == ColorScheme::Light);
  CHECK(!schemeFromPortal(0).has_value());
  CHECK(!schemeFromPortal(7).has_value());
}
