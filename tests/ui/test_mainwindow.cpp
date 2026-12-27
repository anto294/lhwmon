// The window itself: getting around in it without a mouse.

#include <QAbstractSpinBox>
#include <QAccessible>
#include <QApplication>
#include <QComboBox>
#include <QFontMetrics>
#include <QKeyEvent>
#include <QLineEdit>
#include <QMessageBox>
#include <QMouseEvent>
#include <QScreen>
#include <QTimer>
#include <QToolButton>
#include <QTreeWidget>
#include <algorithm>

#include "MainWindow.h"
#include "Sampler.h"
#include "Theme.h"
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

// The first time: whole on the screen, with its title, whatever the screen.
TEST(window_is_no_larger_than_the_screen) {
  Machine m;
  const SystemProfile profile = SystemProfile::read(m.fs, lhw::IdDatabase(), lhw::IdDatabase());
  const MainWindow w(profile, std::make_unique<Sampler>(m.fs, m.chips));
  const QSize screen = w.screen()->availableGeometry().size();
  CHECK(screen.height() < 860 + 90);  // or there is nothing to see here
  CHECK(w.height() >= w.minimumHeight());
  CHECK(w.height() <= std::max(w.minimumHeight(), screen.height() - 80));
  CHECK(w.width() <= std::max(w.minimumWidth(), screen.width()));
}

// A page asked for on the command line is chosen before the window is there:
// the sidebar must not take its rows' height from a style it has not got yet.
TEST(window_sidebar_is_the_same_whatever_the_first_page) {
  theme::apply(*qApp, lhw::ThemeChoice::Dark);
  Machine m;
  const SystemProfile profile = SystemProfile::read(m.fs, lhw::IdDatabase(), lhw::IdDatabase());
  QList<int> heights;
  for (const bool before : {false, true}) {
    MainWindow w(profile, std::make_unique<Sampler>(m.fs, m.chips));
    if (before) CHECK(w.showPage(QStringLiteral("memory")));
    w.show();
    CHECK(test::waitFor([&] { return w.isActiveWindow(); }));
    auto* nav = w.findChild<QTreeWidget*>(QStringLiteral("NavTree"));
    heights << nav->visualItemRect(nav->topLevelItem(0)->child(1)).height();
  }
  CHECK_EQ(heights[0], heights[1]);
  CHECK(heights[0] > QFontMetrics(QApplication::font()).height() + 8);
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

// A dialog that opens is told that the keyboard brought it there, whatever did.
// Nothing is outlined around it in the window behind, and inside it only for
// whoever uses the keyboard.
TEST(window_outlines_nothing_around_a_dialog) {
  Machine m;
  const SystemProfile profile = SystemProfile::read(m.fs, lhw::IdDatabase(), lhw::IdDatabase());
  MainWindow w(profile, std::make_unique<Sampler>(m.fs, m.chips));
  w.show();
  w.activateWindow();
  CHECK(test::waitFor([&] { return w.isActiveWindow(); }));
  const auto outlined = [&w] { return w.findChild<KeyboardFocus*>()->widget(); };
  const auto drawn = [](const QWidget& in) {
    int n = 0;
    for (const auto* o : in.findChildren<QWidget*>(QStringLiteral("FocusOutline")))
      n += o->window() == &in && !o->isHidden() ? 1 : 0;
    return n;
  };
  auto* pill = w.findChild<QToolButton*>(QStringLiteral("AccessPill"));
  for (const bool withDefault : {false, true}) {
    // With a click.
    QMouseEvent click(QEvent::MouseButtonPress, QPointF(1, 1), pill->mapToGlobal(QPointF(1, 1)), Qt::LeftButton,
                      Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(pill, &click);
    pill->setFocus(Qt::MouseFocusReason);
    {
      QMessageBox box(QMessageBox::Question, QStringLiteral("?"), QStringLiteral("Remove it?"),
                      QMessageBox::Yes | QMessageBox::No, &w);
      if (withDefault) box.setDefaultButton(QMessageBox::No);
      box.open();
      CHECK(test::waitFor([&] { return box.isActiveWindow() && QApplication::focusWidget() != nullptr; }));
      CHECK(!outlined());
      CHECK_EQ(drawn(w) + drawn(box), 0);
      if (withDefault) {  // Esc closes it: that is no moving about with the keyboard
        press(QApplication::focusWidget(), Qt::Key_Escape);
        w.activateWindow();
        CHECK(test::waitFor([&] { return w.isActiveWindow(); }));
        test::waitFor([] { return false; }, 60);
        CHECK(!outlined());
        CHECK_EQ(drawn(w), 0);
        box.open();
        CHECK(test::waitFor([&] { return box.isActiveWindow() && QApplication::focusWidget() != nullptr; }));
        CHECK(!outlined());
      }
      // From here on with the keyboard.
      press(QApplication::focusWidget(), Qt::Key_Tab);
      CHECK(outlined() && box.isAncestorOf(outlined()));
      CHECK_EQ(drawn(w), 0);
      CHECK_EQ(drawn(box), 1);
    }
    // With a key, which also closes it: what has the keyboard is seen all the way.
    // (Without a desktop nobody brings the window behind forward.)
    w.activateWindow();
    CHECK(test::waitFor([&] { return w.isActiveWindow(); }));
    pill->setFocus(Qt::TabFocusReason);
    CHECK(outlined() == pill);
    {
      QMessageBox box(QMessageBox::Question, QStringLiteral("?"), QStringLiteral("Remove it?"),
                      QMessageBox::Yes | QMessageBox::No, &w);
      if (withDefault) box.setDefaultButton(QMessageBox::No);
      box.open();
      CHECK(test::waitFor([&] { return box.isActiveWindow() && outlined() && box.isAncestorOf(outlined()); }));
      CHECK(outlined() == QApplication::focusWidget());
      CHECK_EQ(drawn(w), 0);
      press(QApplication::focusWidget(), Qt::Key_Escape);
      w.activateWindow();
      CHECK(test::waitFor([&] { return w.isActiveWindow(); }));
      CHECK(test::waitFor([&] { return outlined() == pill; }));
      CHECK_EQ(drawn(w), 1);
    }
  }

  // One of lhwmon's own, opened with a click on its button.
  auto* about = w.findChild<QToolButton*>(QStringLiteral("AboutButton"));
  bool seen = false;
  QTimer::singleShot(200, &w, [&] {
    QWidget* dialog = QApplication::activeModalWidget();
    CHECK(dialog != nullptr);
    if (!dialog) return;
    seen = true;
    CHECK(!outlined());
    CHECK_EQ(drawn(w) + drawn(*dialog), 0);
    dialog->close();
  });
  for (const auto type : {QEvent::MouseButtonPress, QEvent::MouseButtonRelease}) {
    const QPointF at(5, 5);
    QMouseEvent click(type, at, about->mapToGlobal(at), Qt::LeftButton,
                      type == QEvent::MouseButtonPress ? Qt::LeftButton : Qt::NoButton, Qt::NoModifier);
    QApplication::sendEvent(about, &click);
  }
  CHECK(seen);
}

// Whoever has the screen read out hears what each field is for.
TEST(window_fields_have_a_name) {
  Machine m;
  const SystemProfile profile = SystemProfile::read(m.fs, lhw::IdDatabase(), lhw::IdDatabase());
  MainWindow w(profile, std::make_unique<Sampler>(m.fs, m.chips));
  const auto isField = [](QWidget* f) {
    return qobject_cast<QComboBox*>(f) || qobject_cast<QAbstractSpinBox*>(f) || qobject_cast<QLineEdit*>(f);
  };
  int fields = 0;
  std::string nameless;
  for (QWidget* f : w.findChildren<QWidget*>()) {
    if (!isField(f) || isField(f->parentWidget())) continue;  // the line inside a number's field
    fields++;
    const auto* line = qobject_cast<QLineEdit*>(f);
    if (line && !line->placeholderText().isEmpty()) continue;
    if (!QAccessible::queryAccessibleInterface(f)->text(QAccessible::Name).isEmpty()) continue;
    for (QWidget* p = f; p != nullptr; p = p->parentWidget())
      nameless += std::string(p->metaObject()->className()) + " < ";
    if (const auto* box = qobject_cast<QComboBox*>(f)) nameless += box->currentText().toStdString();
    if (const auto* spin = qobject_cast<QAbstractSpinBox*>(f)) nameless += spin->text().toStdString();
    nameless += " | " + f->toolTip().toStdString() + "\n";
  }
  CHECK(fields > 30);
  CHECK_EQ(nameless, std::string());
}
