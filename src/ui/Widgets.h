#pragma once

#include <QCheckBox>
#include <QColor>
#include <QElapsedTimer>
#include <QFrame>
#include <QGradient>
#include <QHash>
#include <QLabel>
#include <QLayout>
#include <QList>
#include <QPair>
#include <QPixmap>
#include <QPointer>
#include <QSet>
#include <QString>
#include <QWidget>

#include "History.h"
#include "Motion.h"
#include "Palette.h"
#include "Series.h"

class QAbstractButton;
class QDialog;
class QGridLayout;
class QHBoxLayout;
class QTreeWidget;
class QVBoxLayout;

// How a line and what is below it are painted.
struct SeriesInk {
  QBrush line;
  QBrush area;  // no brush: nothing below the line
  qreal width = 1.6;
  qreal floor = 0;  // how far below the rectangle the area goes on
};
// `color` for the line, fading out below it.
SeriesInk seriesInk(const QRectF& rect, const QColor& color, bool area = true, qreal width = 1.6);

// Draws `series` as a smooth line into `rect`, mapping [lo, hi] to the rect's
// height. NaN samples leave gaps. Points are spaced for `capacity` samples so
// the line scrolls in from the right.
void paintSeries(QPainter& p, const QRectF& rect, const lhw::Series& series, const SeriesInk& ink, double lo,
                 double hi);

// Where a line is now: a point of its colour with a light around, and a ring of
// what it lies on.
void paintPen(QPainter& p, const QPointF& at, const QColor& color, const QColor& ring, qreal size = 1);
constexpr qreal kPenLight = 9;  // how far the light reaches, for a size of 1

// "● read   ● write": the names of the lines of a chart, for the note of its
// card.
QString legendText(const QList<QPair<QString, QColor>>& lines);

// Tiles that reflow with the window: as many equal columns as fit (each at
// least `minColumnWidth`, at most `maxColumns`), rows balanced so a narrow
// window shows 3 + 2 rather than 4 + 1, and never a horizontal scroll bar.
class ResponsiveGrid : public QWidget {
  Q_OBJECT
 public:
  ResponsiveGrid(int minColumnWidth, int maxColumns, QWidget* parent = nullptr);
  void addWidget(QWidget* w);
  // Hidden items leave no hole: the rest closes up.
  void setItemVisible(QWidget* w, bool visible);

  bool hasHeightForWidth() const override { return true; }
  int heightForWidth(int width) const override;
  QSize sizeHint() const override;
  QSize minimumSizeHint() const override;

 protected:
  void resizeEvent(QResizeEvent* e) override;

 private:
  int columnsFor(int width) const;
  void relayout(int columns, bool force = false);
  QList<QWidget*> visibleItems() const;

  int minColumnWidth_, maxColumns_, columns_ = 0;
  QGridLayout* grid_;
  QList<QWidget*> items_;
  QList<QWidget*> hidden_;  // isHidden() is true for every child until the window shows
};

// A row whose items go on below where they do not fit, each at the size it
// likes: a page must never scroll sideways, whatever the language and font.
class FlowLayout : public QLayout {
  Q_OBJECT
 public:
  explicit FlowLayout(int horizontalSpacing = 6, int verticalSpacing = 6, QWidget* parent = nullptr);
  ~FlowLayout() override;
  // The items added from here on, not the first of all, go to the right end of
  // the line they share with some of those before.
  void addSpring() { spring_ = static_cast<int>(items_.size()); }

  void addItem(QLayoutItem* item) override { items_.push_back(item); }
  int count() const override { return static_cast<int>(items_.size()); }
  QLayoutItem* itemAt(int index) const override { return items_.value(index); }
  QLayoutItem* takeAt(int index) override;
  Qt::Orientations expandingDirections() const override { return {}; }
  bool hasHeightForWidth() const override { return true; }
  int heightForWidth(int width) const override { return place({0, 0, width, 0}, false); }
  void setGeometry(const QRect& rect) override;
  QSize sizeHint() const override;     // all of them in one line
  QSize minimumSize() const override;  // the widest

 private:
  // Returns the height taken; moves the items only when told to.
  int place(const QRect& rect, bool move) const;

  int horizontal_, vertical_, spring_ = -1;
  QList<QLayoutItem*> items_;
};

// Parts side by side, or one below the other where they do not fit.
class SideBySide : public QWidget {
  Q_OBJECT
 public:
  // `from`: the width from which there is room in one line for those that share
  // it, next to those that are as wide as they like.
  explicit SideBySide(int from, QWidget* parent = nullptr);
  // Its share of the line; 0: as wide as it likes to be, and no more.
  void addWidget(QWidget* w, int stretch);

  bool hasHeightForWidth() const override { return true; }
  int heightForWidth(int width) const override;
  QSize sizeHint() const override;
  QSize minimumSizeHint() const override;

 protected:
  void resizeEvent(QResizeEvent* e) override;
  bool event(QEvent* e) override;

 private:
  bool inLine(int width) const { return width >= from_ + besides(); }
  int besides() const;  // taken by those that are as wide as they like
  void arrange();

  int from_;
  QBoxLayout* box_;
  QList<QPair<QWidget*, int>> parts_;
};

// One line of text that ends in "…" where there is no room for all of it;
// the tooltip then says the rest.
class ElidedLabel : public QLabel {
  Q_OBJECT
 public:
  explicit ElidedLabel(const QString& text = {}, Qt::TextElideMode mode = Qt::ElideRight, QWidget* parent = nullptr);
  QSize minimumSizeHint() const override;

 protected:
  bool event(QEvent* e) override;
  void paintEvent(QPaintEvent* e) override;

 private:
  bool fits() const;
  Qt::TextElideMode mode_;
};

// Text that takes one line where it can and more where it must; a QLabel
// that wraps likes a block of short lines better, whatever room there is.
class WrapLabel : public QLabel {
  Q_OBJECT
 public:
  explicit WrapLabel(const QString& text = {}, QWidget* parent = nullptr);
  QSize sizeHint() const override;
};

// Makes what `box` lays out like to be that wide, without needing to.
void prefersWidth(QBoxLayout* box, int width);

// A check box whose text goes on more lines where it does not fit.
class WrapCheckBox : public QCheckBox {
  Q_OBJECT
 public:
  explicit WrapCheckBox(const QString& text, QWidget* parent = nullptr);
  int heightForWidth(int width) const override;
  QSize sizeHint() const override;         // on one line
  QSize minimumSizeHint() const override;  // the longest word

 protected:
  void paintEvent(QPaintEvent* e) override;
  bool hitButton(const QPoint& pos) const override { return rect().contains(pos); }

 private:
  QSize indicator() const;
  int textLeft() const;  // after the box
};

// A page split into tabs: a row of pill buttons that stays put at the top
// and one scrolling area per tab below it, switched with a short fade.
// With a single visible tab the row is hidden (nothing to choose).
class TabbedPage : public QWidget {
  Q_OBJECT
 public:
  explicit TabbedPage(QWidget* parent = nullptr);
  // `id` names the tab on the command line ("details" in --page processor/details).
  // With `fill`, the content gets the whole height of the page (for views
  // that scroll by themselves, like a tree next to a details panel).
  int addTab(const QString& id, const QString& title, QWidget* content, bool fill = false);
  // Another content for a tab, scrolled as far as the one before, which is
  // deleted at once.
  void replaceTab(int index, QWidget* content);
  void setTabVisible(int index, bool visible);
  bool showTab(const QString& id);
  void setCurrent(int index, bool animate = true);
  int current() const;
  QStringList tabIds() const { return ids_; }

 protected:
  void keyPressEvent(QKeyEvent* e) override;

 private:
  void updateBar();

  QWidget* bar_;
  QHBoxLayout* barLayout_;
  class QStackedWidget* stack_;
  QList<class QToolButton*> buttons_;
  class SlidingPill* pill_;
  QStringList ids_;
};

// Brings a page or a tab in: a short fade, coming up a little.
void fadeIn(QWidget* w);

// The highlight of the chosen one of a few buttons in a row: one for all of
// them, below their texts, that slides from one to the next.
class SlidingPill : public QWidget {
  Q_OBJECT
 public:
  // `radius` 0: as round as it gets.
  explicit SlidingPill(QWidget* bar, qreal radius = 0);
  // The buttons are checkable, in `bar` or below it, one at a time.
  void follow(QAbstractButton* button);

 protected:
  void paintEvent(QPaintEvent*) override;
  bool eventFilter(QObject* watched, QEvent* e) override;

 private:
  void slideTo(QAbstractButton* button);
  QRectF place(const QAbstractButton* button) const;
  // Where the highlight is now.
  QRectF now() const;
  // It is drawn again where it was and where it is.
  void moved();

  QPointer<QAbstractButton> on_;
  QRectF from_;
  qreal radius_;
  motion::Run run_;
};

// What the pages lie on, see theme::paintBackdrop().
class Backdrop : public QWidget {
  Q_OBJECT
 public:
  explicit Backdrop(QWidget* parent = nullptr);

 protected:
  void paintEvent(QPaintEvent* e) override;
};

// Keeps a dialog as high as its texts take, when it opens and when one of them
// gets longer: Qt opens a window at two thirds of the screen at most, and what
// does not fit is cut.
void keepWhole(QDialog* dialog);

// Ties each label of `w` to the field it stands before: for who has the
// screen read out, the label is the name of the field.
void nameFields(QWidget* w);

// Shows what has the keyboard, with an outline over its edge, once it is the
// keyboard that moves it (Tab): a click draws none. One for the whole app.
class KeyboardFocus : public QObject {
  Q_OBJECT
 public:
  explicit KeyboardFocus(QObject* parent);
  // What is outlined now, if anything.
  QWidget* widget() const { return on_; }

 protected:
  bool eventFilter(QObject* watched, QEvent* e) override;

 private:
  void show(QWidget* w);

  QPointer<QWidget> on_;
  QPointer<QWidget> outline_;  // next to it: scrolled, clipped and hidden like it
  // What was used last to go somewhere, the Tab key or the mouse: Qt says Tab
  // also when a click opened the dialog.
  enum class Last { Neither, Keys, Mouse } last_ = Last::Neither;
};

// Gives a long tooltip the lines it needs: Qt writes a plain text in one, wider
// than the window if it is long. One for the whole app.
class WrappedTips : public QObject {
  Q_OBJECT
 public:
  explicit WrappedTips(QObject* parent);

 protected:
  bool eventFilter(QObject* watched, QEvent* e) override;
};

// Live line chart: one or more series sharing one scale, fixed (0..100 %) or
// following the visible history. The newest reading is where a pen stands at
// the right end: a new one moves the paper by a step, and the pen along the
// line, as on a strip chart.
class LiveChart : public QWidget {
  Q_OBJECT
 public:
  explicit LiveChart(QWidget* parent = nullptr);
  void addSeries(const lhw::Series* series, const QColor& color);
  // A load in percent, a temperature in °C: the line has the colours of its
  // values, see theme::loadColor() and theme::temperatureColor().
  void addLoad(const lhw::Series* series);
  void addTemperature(const lhw::Series* series, double crit = 0);
  // Takes them all off, for others.
  void clear();
  void setRange(double lo, double hi);  // fixed scale
  void setAutoRange(double minSpan);    // scale follows the data
  // Scale from 0 up to the highest value seen (at least `minTop`): rates
  // and other quantities that are never negative.
  void setAutoTop(double minTop);
  void setUnit(const QString& unit) { unit_ = unit; }
  void setShowScale(bool show) { showScale_ = show; }
  // At the bottom of a card with corners this round, from edge to edge.
  void setBleed(qreal radius);
  // What the scale goes from and to.
  lhw::Scale scale() const { return scale_; }

 protected:
  void paintEvent(QPaintEvent*) override;

 private:
  enum class Ink { Color, Load, Temperature };
  struct Line {
    const lhw::Series* series;
    QColor color;
    Ink ink;
    double crit;
  };
  QRectF plot() const;
  lhw::Scale wanted() const;
  SeriesInk inkOf(const Line& line, const QRectF& rect, double lo, double hi) const;
  void draw(const QRectF& rect, double lo, double hi);
  void add(const lhw::Series* series, const QColor& color, Ink ink, double crit);

  QList<Line> lines_;
  bool fixed_ = true;
  bool zeroBased_ = false;
  double lo_ = 0, hi_ = 100, minSpan_ = 1;
  QString unit_;
  bool showScale_ = true;
  qreal bleed_ = 0;

  lhw::Scale scale_;
  motion::Run pen_;
  motion::Glide low_, high_;
  // The lines as last drawn, moved from then on, and what they were drawn for.
  QPixmap paper_;
  size_t revision_ = 0;
  QString drawnFor_;
};

// A bar with rounded ends along `rect`, `value` (0..1) of it in the colours of
// `stops`, which go over the whole of it: a colour is a place, whatever the
// value. The rest is barely there, with a touch of `color`.
void paintBar(QPainter& p, const QRectF& rect, double value, const QGradientStops& stops, const QColor& color);

// Horizontal bar with rounded ends, on which a value slides to the next.
class Meter : public QWidget {
  Q_OBJECT
 public:
  explicit Meter(QWidget* parent = nullptr);
  void setValue(double fraction, const QColor& color);  // 0..1
  // A load: as far as it goes, it has the colours of theme::loadColor().
  void setLoad(double fraction);
  double value() const { return value_.target(); }
  QSize sizeHint() const override { return {120, 8}; }

 protected:
  void paintEvent(QPaintEvent*) override;

 private:
  void set(double fraction, const QColor& color, bool load);

  motion::Glide value_;
  QColor color_;
  bool load_ = false;
};

// An icon on a badge of its colour, that turns: a fan. Slower than the fan
// itself, which the eye could not follow, but the faster the faster.
class SpinningIcon : public QWidget {
  Q_OBJECT
 public:
  SpinningIcon(const QString& icon, const QColor& color, QWidget* parent = nullptr);
  // To be told at every reading; 0 or NaN: it stands still.
  void setRpm(double rpm);
  bool spinning() const { return timer_ != 0; }

 protected:
  void paintEvent(QPaintEvent*) override;
  void timerEvent(QTimerEvent* e) override;

 private:
  QString icon_;
  QColor color_;
  double turns_ = 0;  // a second
  double angle_ = 0;
  int timer_ = 0;
  QElapsedTimer since_;
};

// Rounded card frame (background + border from the theme).
class Card : public QFrame {
  Q_OBJECT
 public:
  explicit Card(QWidget* parent = nullptr);
  // The colour that lights its top left corner; none by default.
  void setHue(const QColor& hue);

  static constexpr qreal kRadius = 14;

 protected:
  void paintEvent(QPaintEvent*) override;
  void hideEvent(QHideEvent* e) override;

 private:
  QColor hue_;
  QPixmap surface_;  // while it is shown, and what it was made for
  QSize surfaceSize_;
  int surfaceRevision_ = 0;  // of the theme it was made with
};

// The type of a large value that changes: bold, `scale` times the size, with
// digits of equal width where the font has them, so that it does not wobble.
QFont figures(QFont font, double scale);

// The square behind the icon of a card, of the icon's colour.
QLabel* iconBadge(const QString& icon, const QColor& color, int side = 30);

// Dashboard tile: icon + caption on top, big value, a detail line, and at the
// bottom an optional meter (in the body) and chart. The colour of its quantity
// lights its corner.
class StatCard : public Card {
  Q_OBJECT
 public:
  StatCard(const QString& icon, const QColor& accent, const QString& caption, QWidget* parent = nullptr);
  void setValue(const QString& value, const QString& unit = {});
  void setDetail(const QString& detail);
  void setValueColor(const QColor& color);
  QVBoxLayout* body() const { return body_; }
  // Along the bottom, from edge to edge.
  void setChart(LiveChart* chart, int height);

 private:
  QLabel* value_;
  QLabel* unit_;
  QLabel* detail_;
  QVBoxLayout *all_, *body_;
};

// Titled card with "field: value" rows, the building block of the
// information pages (and, later, of the report).
struct InfoRow {
  QString field;
  QString value;
};
struct InfoSection {
  QString title;
  QString icon;
  QList<InfoRow> rows;
};

class InfoCard : public Card {
  Q_OBJECT
 public:
  explicit InfoCard(const InfoSection& section, QWidget* parent = nullptr);
};

// Card with an icon + title header, an optional note on the right of the
// header, and a free body layout underneath.
class SectionCard : public Card {
  Q_OBJECT
 public:
  SectionCard(const QString& icon, const QString& title, QWidget* parent = nullptr);
  QVBoxLayout* body() const { return body_; }
  // Rich text allowed (coloured counts and the like).
  void setNote(const QString& note);

 private:
  QLabel* note_;
  QVBoxLayout* body_;
};

// SectionCard whose "field: value" rows change live. Rows are keyed, so a
// refresh only swaps texts; rows not set since clearMarks() can be hidden.
class LiveInfoCard : public SectionCard {
  Q_OBJECT
 public:
  LiveInfoCard(const QString& icon, const QString& title, QWidget* parent = nullptr);
  // The value is shown as it is: names come from devices and networks, and
  // must not be read as markup. Without one there is no row.
  void setRow(const QString& key, const QString& field, const QString& value, const QString& tooltip = {});
  // The value is HTML, with anything not ours escaped; its links can be clicked.
  void setRichRow(const QString& key, const QString& field, const QString& html, const QString& tooltip = {});
  // Start of a refresh; hideUnmarked() then hides the rows it did not set.
  void clearMarks() { marked_.clear(); }
  void hideUnmarked();
  // No row was set since clearMarks().
  bool isEmpty() const { return marked_.isEmpty(); }

 private:
  struct Row {
    QLabel* field;
    QLabel* value;
  };
  void put(const QString& key, const QString& field, const QString& value, const QString& tooltip, bool rich);
  class QGridLayout* grid_;
  QHash<QString, Row> rows_;
  QSet<QString> marked_;
};

// A bar split into coloured parts that add up to a whole, with a legend
// (dot, label, amount) underneath.
class SegmentBar : public QWidget {
  Q_OBJECT
 public:
  struct Segment {
    QString label;
    double value = 0;
    QColor color;
    QString amount;  // shown next to the label
  };
  explicit SegmentBar(QWidget* parent = nullptr);
  void setSegments(const QList<Segment>& segments, double total);
  QSize sizeHint() const override { return {400, 52}; }
  QSize minimumSizeHint() const override { return {200, 52}; }

 protected:
  void paintEvent(QPaintEvent*) override;

 private:
  QList<Segment> segments_;
  double total_ = 0;
};

// Wrapping row of rounded badges, e.g. instruction-set extensions: "on"
// badges are tinted with the accent, "off" ones are dimmed outlines.
class BadgeFlow : public QWidget {
  Q_OBJECT
 public:
  struct Badge {
    QString text;
    bool on = true;
    QString tooltip;
  };
  explicit BadgeFlow(QWidget* parent = nullptr);
  void setBadges(const QList<Badge>& badges);

  bool hasHeightForWidth() const override { return true; }
  int heightForWidth(int width) const override;
  QSize sizeHint() const override;
  QSize minimumSizeHint() const override { return {100, heightForWidth(100)}; }

 protected:
  void paintEvent(QPaintEvent*) override;
  bool event(QEvent* e) override;

 private:
  // Badge rectangles laid out for `width`.
  QList<QRectF> layoutFor(int width) const;
  QList<Badge> badges_;
};

// In a list with nothing in it, what it is waiting for.
void sayWhyEmpty(QTreeWidget* list, const QString& text);

// For a list that is emptied and filled again while people look at it: once
// this goes out of scope, it is scrolled to where it was.
class KeepScroll {
 public:
  explicit KeepScroll(QTreeWidget* list);
  ~KeepScroll();
  Q_DISABLE_COPY_MOVE(KeepScroll)

 private:
  QTreeWidget* list_;
  int at_;
};
