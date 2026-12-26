// The window itself: getting around in it without a mouse.

#include <QApplication>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QToolButton>
#include <QTreeWidget>

#include "MainWindow.h"
#include "Sampler.h"
#include "UiTestSupport.h"
#include "Widgets.h"

using test::Machine;

namespace {

void press(QWidget* w, int key) {
  QKeyEvent down(QEvent::KeyPress, key, Qt::NoModifier), up(QEvent::KeyRelease, key, Qt::NoModifier);
  QApplication::sendEvent(w, &down);
  QApplication::sendEvent(w, &up);
}

}  // namespace

TEST(window_pages_without_a_mouse) {
  Machine m;
  const SystemProfile profile = SystemProfile::read(m.fs, lhw::IdDatabase(), lhw::IdDatabase());
  MainWindow w(profile, std::make_unique<Sampler>(m.fs, m.chips));
  auto* nav = w.findChild<QTreeWidget*>(QStringLiteral("NavTree"));
  const auto page = [nav] { return nav->currentItem()->data(0, Qt::UserRole).toString(); };
  CHECK_EQ(page().toStdString(), std::string("summary"));
  press(nav, Qt::Key_Up);
  CHECK_EQ(page().toStdString(), std::string("summary"));
  press(nav, Qt::Key_Down);
  CHECK_EQ(page().toStdString(), std::string("sensors"));
  // From one section to the next and back, past their names.
  CHECK(w.showPage(QStringLiteral("alerts")));
  press(nav, Qt::Key_Down);
  CHECK_EQ(page().toStdString(), std::string("processor"));
  press(nav, Qt::Key_Left);
  CHECK_EQ(page().toStdString(), std::string("processor"));
  press(nav, Qt::Key_Up);
  CHECK_EQ(page().toStdString(), std::string("alerts"));
  // A closed section is passed over.
  nav->topLevelItem(1)->setExpanded(false);
  press(nav, Qt::Key_Down);
  CHECK_EQ(page().toStdString(), std::string("os"));
}

// Whoever moves with the keyboard sees where it is; a click shows nothing.
TEST(window_shows_what_has_the_keyboard) {
  Machine m;
  const SystemProfile profile = SystemProfile::read(m.fs, lhw::IdDatabase(), lhw::IdDatabase());
  MainWindow w(profile, std::make_unique<Sampler>(m.fs, m.chips));
  w.show();
  w.activateWindow();
  CHECK(test::waitFor([&] { return w.isActiveWindow(); }));
  const auto outlined = [&w] { return w.findChild<KeyboardFocus*>()->widget(); };
  auto* about = w.findChild<QToolButton*>(QStringLiteral("AboutButton"));
  about->setFocus(Qt::MouseFocusReason);
  CHECK(!outlined());
  auto* pill = w.findChild<QToolButton*>(QStringLiteral("AccessPill"));
  pill->setFocus(Qt::TabFocusReason);
  CHECK(outlined() == pill);
  about->setFocus(Qt::TabFocusReason);
  CHECK(outlined() == about);
  about->hide();  // the keyboard goes on to the next
  CHECK(outlined() != about);
  about->show();
  about->setFocus(Qt::TabFocusReason);
  CHECK(outlined() == about);
  QMouseEvent click(QEvent::MouseButtonPress, QPointF(1, 1), w.mapToGlobal(QPointF(1, 1)), Qt::LeftButton,
                    Qt::LeftButton, Qt::NoModifier);
  QApplication::sendEvent(&w, &click);
  CHECK(!outlined());
}
