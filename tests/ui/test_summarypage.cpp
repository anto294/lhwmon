#include <QLabel>
#include <cmath>

#include "Sampler.h"
#include "SummaryPage.h"
#include "SystemProfile.h"
#include "UiTestSupport.h"
#include "Widgets.h"

namespace {

lhw::GpuInfo card(const char* name, uint64_t gib) {
  lhw::GpuInfo g;
  g.name = name;
  g.vramBytes = gib << 30;
  return g;
}

lhw::GpuSample reading(double load, double temp) {
  lhw::GpuSample x;
  x.load = load;
  x.temp = temp;
  return x;
}

struct Page {
  std::vector<lhw::Chip> chips;
  SystemProfile profile;
  std::unique_ptr<SummaryPage> page;

  explicit Page(std::vector<lhw::GpuInfo> gpus) {
    test::clearSettings();
    profile.gpus = std::move(gpus);
    page = std::make_unique<SummaryPage>(profile, chips);
    page->resize(900, 700);
  }
  void read(std::vector<lhw::GpuSample> gpus) const {
    Snapshot s;
    s.cpuTotal = 12;
    s.gpus = std::move(gpus);
    page->onSnapshot(s);
  }
  // The tile with that caption, if it is there for the user to see.
  StatCard* tile(const char* caption) const {
    for (auto* t : page->findChildren<StatCard*>())
      for (const auto* l : t->findChildren<QLabel*>())
        if (l->text() == QLatin1String(caption)) return t->isHidden() ? nullptr : t;
    return nullptr;
  }
  static bool says(const StatCard* tile, const char* text) {
    for (const auto* l : tile->findChildren<QLabel*>())
      if (l->text().contains(QString::fromUtf8(text))) return true;
    return false;
  }
};

}  // namespace

TEST(summary_without_a_graphics_card) {
  for (const bool there : {false, true}) {
    // None at all, or one that tells nothing.
    const Page p(there ? std::vector<lhw::GpuInfo>{card("Matrox G200", 0)} : std::vector<lhw::GpuInfo>{});
    p.read(there ? std::vector<lhw::GpuSample>{{}} : std::vector<lhw::GpuSample>{});
    CHECK(p.tile("CPU load") != nullptr);
    CHECK(p.tile("GPU load") == nullptr);
    CHECK(p.tile("GPU temperature") == nullptr);
  }
}

TEST(summary_of_the_card_that_works) {
  // A laptop: the processor's own graphics, and a card that sleeps when nobody needs it.
  const Page p({card("UHD Graphics 770", 0), card("NVIDIA GeForce RTX 4070 Ti SUPER / RTX 4070", 12)});
  lhw::GpuSample own = reading(9, std::nan("")), asleep, busy = reading(97, 71);
  own.ownPrograms = true;
  asleep.asleep = true;
  busy.vramUsed = uint64_t{3} << 30;

  p.read({own, asleep});
  CHECK(Page::says(p.tile("GPU load"), "UHD Graphics 770"));
  CHECK(Page::says(p.tile("GPU load"), "of your programs alone"));
  CHECK(p.tile("GPU temperature") == nullptr);  // it does not tell one

  p.read({own, busy});
  CHECK(Page::says(p.tile("GPU load"), "GeForce RTX 4070 Ti SUPER · 3.0 GiB of 12 GiB"));
  CHECK(Page::says(p.tile("GPU load"), "97"));
  CHECK(p.tile("GPU temperature") != nullptr);
  CHECK(Page::says(p.tile("GPU temperature"), "71"));

  p.read({own, asleep});
  CHECK(Page::says(p.tile("GPU load"), "UHD Graphics 770"));
  CHECK(p.tile("GPU temperature") == nullptr);
}

TEST(summary_of_a_card_that_falls_asleep) {
  const Page p({card("Radeon RX 7800 XT", 16)});
  p.read({reading(40, 55)});
  lhw::GpuSample asleep;
  asleep.asleep = true;
  p.read({asleep});
  // Still about it, with no reading that is over.
  CHECK(Page::says(p.tile("GPU load"), "asleep"));
  CHECK(!Page::says(p.tile("GPU load"), "40"));
  CHECK(!Page::says(p.tile("GPU temperature"), "55 °C") || Page::says(p.tile("GPU temperature"), "Min"));
  // Fewer cards than at the start, for a moment.
  p.read({});
}

TEST(summary_short_names_of_cards) {
  const auto is = [](const char* name, const char* shorter) {
    return SummaryPage::shortGpuName(QString::fromUtf8(name)) == QString::fromUtf8(shorter);
  };
  CHECK(is("NVIDIA GeForce RTX 3060 Lite Hash Rate", "GeForce RTX 3060"));
  CHECK(is("NVIDIA GeForce RTX 4070 Ti SUPER", "GeForce RTX 4070 Ti SUPER"));
  CHECK(is("Radeon RX 7700 XT / 7800 XT", "Radeon RX 7700 XT"));
  CHECK(is("AMD Radeon 780M", "Radeon 780M"));
  CHECK(is("Intel Graphics", "Intel Graphics"));  // nothing would be left
  CHECK(is("", ""));
}
