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
      CHECK(contrastRatio(p[ColorRole::Faint], p[bg]) >= 2.5);
      for (const ColorRole fg : {ColorRole::Accent, ColorRole::Blue, ColorRole::Violet, ColorRole::Pink, ColorRole::Ok,
                                 ColorRole::Warn, ColorRole::Danger})
        CHECK(contrastRatio(p[fg], p[bg]) >= 3.0);
    }
    // The dark scheme is dark and the light one light.
    CHECK((relativeLuminance(p[ColorRole::Window]) < 0.2) == (s == ColorScheme::Dark));
  }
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
