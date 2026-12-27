#include <QApplication>
#include <QDBusVariant>
#include <QEventLoop>
#include <QFontMetrics>
#include <QHelpEvent>
#include <QLabel>
#include <QSettings>
#include <QTimer>
#include <QToolButton>
#include <QToolTip>
#include <QTreeWidget>
#include <QVBoxLayout>
#include <cmath>
#include <memory>

#include "Channels.h"
#include "GraphChart.h"
#include "GraphicsPage.h"
#include "Motion.h"
#include "Palette.h"
#include "Sampler.h"
#include "SensorPrefs.h"
#include "SystemProfile.h"
#include "Theme.h"
#include "UiTestSupport.h"
#include "Widgets.h"

namespace {

// What a test changes for the whole app is put back.
struct Quiet {
  ~Quiet() {
    motion::setStill(false);
    motion::setChoice(motion::Choice::System);
    for (const auto& [ns, key, value] : calm()) motion::desktopSays(ns, key, value);
  }
  struct Says {
    QString ns, key;
    QVariant value;
  };
  static std::vector<Says> calm() {
    return {{"org.freedesktop.appearance", "reduced-motion", 0U},
            {"org.gnome.desktop.interface", "enable-animations", true},
            {"org.kde.kdeglobals.KDE", "AnimationDurationFactor", "1"}};
  }
  static std::vector<Says> reduced() {
    return {{"org.freedesktop.appearance", "reduced-motion", 1U},
            {"org.gnome.desktop.interface", "enable-animations", false},
            {"org.kde.kdeglobals.KDE", "AnimationDurationFactor", "0"}};
  }
};

bool shown(QWidget& w) {
  w.show();
  w.activateWindow();
  return test::waitFor([&w] { return w.isActiveWindow(); });
}

int reveals(const QWidget& in) {
  int n = 0;
  for (const QWidget* w : in.findChildren<QWidget*>(QStringLiteral("Reveal"))) n += w->isHidden() ? 0 : 1;
  return n;
}

}  // namespace

TEST(motion_is_for_who_is_looking) {
  test::clearSettings();
  const Quiet quiet;
  motion::setChoice(motion::Choice::System);
  QWidget w;
  CHECK(!motion::allowed(nullptr));
  CHECK(!motion::allowed(&w));  // not shown yet
  CHECK(shown(w));
  CHECK(motion::allowed(&w));

  // Not while something is measured, whoever else does.
  auto one = std::make_unique<motion::Hold>();
  {
    const motion::Hold two;
    one.reset();
    CHECK(!motion::allowed(&w));
  }
  CHECK(motion::allowed(&w));

  // Not in a picture, not when it is not wanted.
  motion::setStill(true);
  CHECK(!motion::allowed(&w));
  motion::setStill(false);
  motion::setChoice(motion::Choice::Off);
  CHECK(!motion::allowed(&w));
  CHECK(QSettings().value(QStringLiteral("ui/animations")).toString() == QLatin1String("off"));
  motion::setChoice(motion::Choice::System);
  CHECK(!QSettings().contains(QStringLiteral("ui/animations")));

  // As the desktop says, whichever way it says it.
  for (size_t i = 0; i < Quiet::reduced().size(); i++) {
    const auto less = Quiet::reduced()[i], usual = Quiet::calm()[i];
    motion::desktopSays(less.ns, less.key, less.value);
    CHECK(motion::desktopReduces());
    CHECK(!motion::allowed(&w));
    motion::setChoice(motion::Choice::On);  // the user has the last word
    CHECK(motion::allowed(&w));
    motion::setChoice(motion::Choice::System);
    motion::desktopSays(usual.ns, usual.key, usual.value);
    CHECK(motion::allowed(&w));
  }
  motion::desktopSays(QStringLiteral("org.freedesktop.appearance"), QStringLiteral("contrast"), 1U);
  CHECK(motion::allowed(&w));

  w.hide();
  CHECK(!motion::allowed(&w));
}

TEST(motion_gets_where_it_goes) {
  test::clearSettings();
  const Quiet quiet;
  QWidget w;
  motion::Glide glide(&w, 120);
  glide.to(5);
  CHECK_NEAR(glide.now(), 5, 0);  // nobody sees it: at once
  CHECK(shown(w));
  glide.to(10);
  CHECK(glide.now() < 10);
  CHECK_NEAR(glide.target(), 10, 0);
  // Told to go back halfway, it does from where it is.
  CHECK(test::waitFor([&] { return glide.now() > 6; }));
  const double at = glide.now();
  glide.to(0);
  CHECK(glide.now() <= 10 && glide.now() > at - 2);
  CHECK(test::waitFor([&] { return glide.now() == 0; }));
  // What it was in is left while it moves: there at once.
  glide.to(7);
  w.hide();
  CHECK(test::waitFor([&] { return glide.now() == 7; }));

  // One that starts another at its end, and one that goes away halfway.
  QWidget other;
  CHECK(shown(other));
  int steps = 0, rounds = 0;
  std::unique_ptr<motion::Run> again;
  again = std::make_unique<motion::Run>(&other, 60, motion::kClick, [&] {
    steps++;
    if (again && !again->on() && rounds++ < 1) again->start();
  });
  auto gone = std::make_unique<motion::Run>(&other, 1000, motion::kClick);
  again->start();
  gone->start();
  gone.reset();
  CHECK(test::waitFor([&] { return rounds == 2; }));
  CHECK(!again->on());
  CHECK_NEAR(again->at(), 1, 0);
  CHECK(steps > 4);
}

TEST(chart_scale_is_round_and_calm) {
  test::clearSettings();
  const Quiet quiet;
  QWidget w;
  auto* v = new QVBoxLayout(&w);
  auto* chart = new LiveChart;
  v->addWidget(chart);
  w.resize(400, 160);
  lhw::Series series(50);
  chart->addTemperature(&series);
  chart->setAutoRange(4);
  CHECK(shown(w));
  const auto reading = [&](double value) {
    series.push(value);
    chart->grab();
    return chart->scale();
  };
  CHECK(reading(61) == (lhw::Scale{61, 65}));
  CHECK(reading(64) == (lhw::Scale{61, 65}));
  const lhw::Scale wide = reading(75);
  CHECK(wide.lo <= 61 && wide.hi >= 75);
  // Up and down within it, it stays.
  for (const double value : {62.0, 74.0, 66.5, 61.5}) CHECK(reading(value) == wide);
  // A gap, and nothing at all.
  CHECK(reading(std::nan("")) == wide);
  // Long after the peak it is close to the readings again.
  for (int i = 0; i < 60; i++) reading(62 + i % 2);
  CHECK(chart->scale().hi - chart->scale().lo <= 1.7 * 4);
  series.reset();
  CHECK(reading(std::nan("")) == (lhw::Scale{0, 4}));

  // Every kind of line, every size, at rest and on its way.
  lhw::Series load(3);
  LiveChart small;
  small.addLoad(&load);
  small.addSeries(&series, theme::colors().violet);
  small.setBleed(13);
  for (const QSize size : {QSize(1, 1), QSize(20, 60), QSize(300, 60)}) {
    small.resize(size);
    for (const double value : {0.0, 100.0, std::nan(""), 50.0}) {
      load.push(value);
      small.grab();
    }
  }
}

TEST(meter_goes_with_its_value) {
  test::clearSettings();
  const Quiet quiet;
  Meter meter;
  meter.resize(200, 8);
  meter.setValue(0.4, theme::colors().violet);
  CHECK_NEAR(meter.value(), 0.4, 0);
  meter.setLoad(3);  // more running than there are processors
  CHECK_NEAR(meter.value(), 1, 0);
  meter.setValue(std::nan(""), theme::colors().violet);
  CHECK_NEAR(meter.value(), 0, 0);
  // Full, a load has the whole of its scale; what is left empty has none.
  motion::setStill(true);
  meter.setLoad(1);
  const QImage full = meter.grab().toImage();
  CHECK(full.pixelColor(20, 4) != full.pixelColor(180, 4));
  meter.setLoad(0.5);
  const QImage half = meter.grab().toImage();
  CHECK(half.pixelColor(20, 4) == full.pixelColor(20, 4));  // a colour is a place on it
  CHECK(half.pixelColor(180, 4) != full.pixelColor(180, 4));
}

TEST(pages_come_in_and_leave_nothing_behind) {
  test::clearSettings();
  theme::apply(*qApp, lhw::ThemeChoice::Dark);
  const Quiet quiet;
  Backdrop ground;
  auto* v = new QVBoxLayout(&ground);
  auto* page = new TabbedPage;
  v->addWidget(page);
  for (const char* id : {"one", "two", "three"}) {
    auto* card = new SectionCard(QStringLiteral("cpu"), QString::fromLatin1(id));
    page->addTab(QString::fromLatin1(id), QString::fromLatin1(id), card);
  }
  ground.resize(500, 300);
  CHECK(shown(ground));
  page->setCurrent(1);
  CHECK_EQ(reveals(ground), 1);
  page->setCurrent(2);  // before the other is done
  CHECK_EQ(reveals(ground), 1);
  CHECK(test::waitFor([&] { return ground.findChildren<QWidget*>(QStringLiteral("Reveal")).isEmpty(); }));
  CHECK_EQ(page->current(), 2);

  // The highlight is under the chosen one, and under no other.
  const auto tabs = page->findChildren<QToolButton*>(QStringLiteral("PageTab"));
  CHECK_EQ(tabs.size(), qsizetype{3});
  const auto lit = [&](int i) {
    QWidget* bar = tabs[i]->parentWidget();
    const QImage image = bar->grab().toImage();
    const QRect r = tabs[i]->geometry();
    return image.pixelColor(r.left() + 8, r.center().y()) != image.pixelColor(bar->width() - 3, r.center().y());
  };
  CHECK(test::waitFor([&] { return !lit(0) && !lit(1) && lit(2); }));
  page->setCurrent(0);
  CHECK(test::waitFor([&] { return lit(0) && !lit(1) && !lit(2); }));

  // Without animations the page is simply there.
  motion::setChoice(motion::Choice::Off);
  page->setCurrent(1);
  CHECK(ground.findChildren<QWidget*>(QStringLiteral("Reveal")).isEmpty() || reveals(ground) == 0);
  CHECK(!lit(0) && lit(1));

  // A page that goes away with its curtain still up.
  motion::setChoice(motion::Choice::On);
  page->setCurrent(2);
  delete page;
  QEventLoop loop;
  QTimer::singleShot(60, &loop, &QEventLoop::quit);
  loop.exec();
}

TEST(fan_icon_turns_only_where_it_is_seen) {
  test::clearSettings();
  const Quiet quiet;
  QWidget w;
  auto* v = new QVBoxLayout(&w);
  auto* icon = new SpinningIcon(QStringLiteral("fan"), theme::colors().sky);
  v->addWidget(icon);
  icon->setRpm(900);
  CHECK(!icon->spinning());
  CHECK(shown(w));
  icon->setRpm(900);
  CHECK(icon->spinning());
  icon->setRpm(0);
  CHECK(!icon->spinning());
  icon->setRpm(std::nan(""));
  CHECK(!icon->spinning());
  icon->setRpm(1200);
  CHECK(icon->spinning());
  w.hide();
  CHECK(test::waitFor([&] { return !icon->spinning(); }));
}

TEST(graph_lines_keep_their_colour) {
  test::clearSettings();
  const test::Machine machine;
  const SystemProfile profile;
  SensorPrefs prefs(QStringLiteral("test"));
  const ChannelCatalog catalog(profile, machine.chips, &prefs);
  const GraphData data;
  const TimeView view;
  GraphChart chart(&data, &catalog.channels(), &view);
  chart.setChannels({0, 1, 2});
  const QColor first = chart.colorOf(0), second = chart.colorOf(1), third = chart.colorOf(2);
  CHECK(first != second && second != third && first != third);
  chart.setChannels({1, 2});
  CHECK(chart.colorOf(1) == second);
  CHECK(chart.colorOf(2) == third);
  // The next one gets the colour that is free, not one in use.
  chart.setChannels({1, 2, 3});
  CHECK(chart.colorOf(3) == first);
}

TEST(quantities_have_one_colour) {
  test::clearSettings();
  const test::Machine machine;
  const SystemProfile profile;
  SensorPrefs prefs(QStringLiteral("test"));
  const ChannelCatalog catalog(profile, machine.chips, &prefs);
  const auto& c = theme::colors();
  int known = 0;
  for (const Channel& ch : catalog.channels()) {
    const QColor color = channelColor(ch);
    CHECK(lhw::roleOf({static_cast<uint8_t>(color.red()), static_cast<uint8_t>(color.green()),
                       static_cast<uint8_t>(color.blue())}) < lhw::ColorRole::Ok);  // none that looks like an alarm
    if (ch.unit == QLatin1String("temp")) CHECK(++known && color == c.heat);
    if (ch.unit == QLatin1String("RPM")) CHECK(++known && color == c.sky);
    if (ch.id == QLatin1String("cpu:load")) CHECK(++known && color == c.accent);
    if (ch.id == QLatin1String("mem:used")) CHECK(++known && color == c.violet);
  }
  CHECK(known > 3);
}

// The rows of a list change colour with the theme. That is not the user ticking
// one, after which a page saves its settings.
TEST(theme_change_is_no_choice_in_a_list) {
  test::clearSettings();
  theme::apply(*qApp, lhw::ThemeChoice::Dark);
  QTreeWidget list;
  auto* item = new QTreeWidgetItem(&list, {QStringLiteral("Load")});
  item->setForeground(0, theme::colors().muted);
  item->setCheckState(0, Qt::Checked);
  int changes = 0;
  QObject::connect(&list, &QTreeWidget::itemChanged, &list, [&changes] { changes++; });
  theme::setChoice(lhw::ThemeChoice::Light);
  CHECK(item->foreground(0).color() == theme::colors().muted);
  CHECK_EQ(changes, 0);
  item->setCheckState(0, Qt::Unchecked);
  CHECK_EQ(changes, 1);
  theme::setChoice(lhw::ThemeChoice::System);
}

// More contrast when the desktop asks for it, or whoever uses lhwmon.
TEST(contrast_is_the_desktops_or_the_users) {
  test::clearSettings();
  const auto desktop = [](uint value) {
    theme::notifier()->portalSettingChanged(QStringLiteral("org.freedesktop.appearance"), QStringLiteral("contrast"),
                                            QDBusVariant(value));
  };
  theme::apply(*qApp, lhw::ThemeChoice::Dark);
  desktop(0);
  CHECK(!theme::highContrast());
  QLabel label(QStringLiteral("<span style='color:%1'>text</span>").arg(theme::colors().accent.name()));
  label.setStyleSheet(QStringLiteral("color: %1;").arg(theme::colors().muted.name()));
  const QString sheet = label.styleSheet(), text = label.text();
  const QColor quiet = theme::colors().border;
  CHECK(theme::partner(theme::colors().accent) != theme::colors().accent);

  const int before = theme::revision();
  desktop(1);
  CHECK(theme::highContrast());
  CHECK(theme::revision() != before);
  CHECK(theme::scheme() == lhw::ColorScheme::Dark);
  CHECK(theme::colors().border != quiet);
  CHECK(label.styleSheet().contains(theme::colors().muted.name()) && label.styleSheet() != sheet);
  CHECK(label.text().contains(theme::colors().accent.name()) && label.text() != text);
  CHECK(theme::partner(theme::colors().accent) == theme::colors().accent);  // no gradients
  theme::setChoice(lhw::ThemeChoice::Light);
  CHECK(theme::highContrast() && theme::scheme() == lhw::ColorScheme::Light);
  theme::setChoice(lhw::ThemeChoice::Dark);

  theme::setContrastChoice(lhw::ContrastChoice::Normal);
  CHECK(!theme::highContrast());
  CHECK_EQ(label.styleSheet().toStdString(), sheet.toStdString());
  CHECK_EQ(label.text().toStdString(), text.toStdString());
  desktop(0);
  theme::setContrastChoice(lhw::ContrastChoice::High);
  CHECK(theme::highContrast());
  CHECK_EQ(QSettings().value(QStringLiteral("ui/contrast")).toString().toStdString(), std::string("high"));
  // Kept for the next start.
  theme::apply(*qApp);
  CHECK(theme::highContrast() && theme::contrastChoice() == lhw::ContrastChoice::High);
  theme::setContrastChoice(lhw::ContrastChoice::System);
  CHECK(!theme::highContrast());
  theme::setChoice(lhw::ThemeChoice::System);
}

// What stands beside the text is as wide as it likes, at the end of the line,
// and below where the text would not have room.
TEST(side_by_side_leaves_the_rest_to_the_text) {
  SideBySide row(300);
  auto* text = new QLabel(QStringLiteral("text"));
  auto* first = new QWidget;
  first->setFixedSize(200, 30);
  auto* later = new QWidget;
  later->setFixedSize(100, 30);
  row.addWidget(text, 1);
  row.addWidget(first, 0);
  row.addWidget(later, 0);
  later->hide();
  row.resize(700, 100);
  row.show();
  const auto settled = [] { return test::waitFor([] { return false; }, 40); };
  settled();
  CHECK_EQ(first->geometry().right(), row.width() - 1);
  CHECK(text->width() > 450);
  row.resize(400, 200);
  settled();
  CHECK_EQ(first->x(), 0);
  CHECK(first->y() > text->y());
  // One more beside it: there is room for them all, until there is not.
  row.resize(560, 200);
  settled();
  CHECK_EQ(first->geometry().right(), row.width() - 1);
  later->show();
  settled();
  CHECK(first->y() > text->y());
}

// A row without a value is no row, and comes back with one.
TEST(live_rows_without_a_value) {
  LiveInfoCard card(QStringLiteral("chip"), QStringLiteral("Card"));
  const auto shown = [&card] {
    int n = 0;
    for (const auto* l : card.findChildren<QLabel*>())
      if (l->text() == QLatin1String("MAC")) n += l->isHidden() ? 0 : 1;
    return n;
  };
  card.clearMarks();
  card.setRow(QStringLiteral("mac"), QStringLiteral("MAC"), QString());
  CHECK(card.isEmpty());
  CHECK_EQ(shown(), 0);
  card.setRow(QStringLiteral("mac"), QStringLiteral("MAC"), QStringLiteral("02:00"));
  CHECK(!card.isEmpty());
  CHECK_EQ(shown(), 1);
  card.setRow(QStringLiteral("mac"), QStringLiteral("MAC"), QString());
  card.hideUnmarked();
  CHECK_EQ(shown(), 0);
  card.setRow(QStringLiteral("mac"), QStringLiteral("MAC"), QStringLiteral("02:00"));
  card.hideUnmarked();
  CHECK_EQ(shown(), 1);
}

// Qt writes a plain tooltip in one line, however long.
TEST(long_tooltips_have_more_lines) {
  const WrappedTips wrapped(nullptr);
  const QString text = QStringLiteral("As much of <this> as fits. ").repeated(14).trimmed();
  const auto tip = [](QWidget* over, QPoint at = {5, 5}) -> QWidget* {
    QToolTip::hideText();
    test::waitFor([] { return !QToolTip::isVisible(); }, 1000);
    QHelpEvent help(QEvent::ToolTip, at, over->mapToGlobal(at));
    QApplication::sendEvent(over, &help);
    for (auto* w : QApplication::topLevelWidgets())
      if (w->inherits("QTipLabel") && w->isVisible()) return w;
    return nullptr;
  };
  QWidget window;
  auto* v = new QVBoxLayout(&window);
  auto* label = new QLabel(QStringLiteral("a"));
  auto* list = new QTreeWidget;
  v->addWidget(label);
  v->addWidget(list);
  for (const QString& t : {text, QStringLiteral("Short"), QString()})
    (new QTreeWidgetItem(list, {QStringLiteral("row")}))->setToolTip(0, t);
  CHECK(shown(window));
  const int line = QFontMetrics(QToolTip::font()).height();
  const auto wraps = [&](const QWidget* w) { return w && w->width() < 900 && w->height() > 3 * line; };

  label->setToolTip(text);
  CHECK(wraps(tip(label)));
  CHECK_EQ(QToolTip::text().replace(QLatin1Char('\n'), QLatin1Char(' ')).toStdString(), text.toStdString());
  const QStringList lines = QToolTip::text().split(QLatin1Char('\n'));
  for (const QString& l : lines) CHECK(l.size() <= 80 && (l.size() > 60 || &l == &lines.last()));
  // Lines of its own stay, and what has no space to be broken at.
  const QString own = QStringLiteral("One: 1\nTwo: 2\n") + QString(100, QLatin1Char('x')) + QStringLiteral("\nand on");
  label->setToolTip(own);
  CHECK(tip(label) != nullptr);
  CHECK_EQ(QToolTip::text().toStdString(), own.toStdString());
  label->setToolTip(QStringLiteral("Short"));
  CHECK(tip(label) != nullptr);
  CHECK_EQ(QToolTip::text().toStdString(), std::string("Short"));
  label->setToolTip({});
  CHECK(tip(label) == nullptr);

  const auto row = [&](int i) { return list->visualItemRect(list->topLevelItem(i)).center(); };
  CHECK(wraps(tip(list->viewport(), row(0))));
  CHECK(tip(list->viewport(), row(1)) != nullptr);
  CHECK_EQ(QToolTip::text().toStdString(), std::string("Short"));
  CHECK(tip(list->viewport(), row(2)) == nullptr);
  QToolTip::hideText();
}

// Graphics built into a processor have no memory controller of their own.
TEST(legend_of_the_lines_there_are) {
  SystemProfile profile;
  profile.gpus.resize(1);
  profile.gpuDetails.resize(1);
  GraphicsPage page(profile);
  const auto named = [&page] {
    for (const auto* l : page.findChildren<QLabel*>())
      if (l->text().contains(QStringLiteral("●")) && l->text().contains(QStringLiteral("memory controller")))
        return true;
    return false;
  };
  Snapshot s;
  s.gpus.resize(1);
  s.gpus[0].load = 5;
  page.onSnapshot(s);
  CHECK(!named());
  s.gpus[0].memLoad = 3;
  page.onSnapshot(s);
  CHECK(named());
}

TEST(legends_follow_the_theme) {
  test::clearSettings();
  theme::apply(*qApp, lhw::ThemeChoice::Dark);
  SectionCard card(QStringLiteral("disk"), QStringLiteral("Disk"));
  card.setNote(legendText({{QStringLiteral("a < b"), theme::colors().accent}, {QStringLiteral("c"), Qt::red}}));
  const auto note = [&card] {
    for (const auto* l : card.findChildren<QLabel*>())
      if (l->text().contains(QStringLiteral("●"))) return l->text();
    return QString();
  };
  const QString dark = theme::colors().accent.name();
  CHECK(note().contains(dark));
  CHECK(note().contains(QStringLiteral("a &lt; b")));
  theme::setChoice(lhw::ThemeChoice::Light);
  CHECK(note().contains(theme::colors().accent.name()));
  CHECK(!note().contains(dark));
  CHECK(note().contains(QStringLiteral("#ff0000")));  // no colour of ours
  theme::setChoice(lhw::ThemeChoice::System);
}
