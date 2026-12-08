#pragma once

#include <QStringList>
#include <QWidget>

class ChannelCatalog;

// A small borderless window with a few live readings, for keeping an eye on
// them over games and other full windows. Dragged anywhere with the mouse;
// right click for its menu. Values with an alert raised are drawn in red.
class CompactPanel : public QWidget {
  Q_OBJECT
 public:
  explicit CompactPanel(ChannelCatalog* catalog, QWidget* parent = nullptr);

  void setChannels(const QStringList& ids);
  void setRaised(const QStringList& ids);  // channels with an alert raised
  void setRow(bool row);                   // side by side instead of a column
  void setScale(int scale);                // 0 small, 1 normal, 2 large
  void setOpacity(int percent);            // of the background
  void setOnTop(bool onTop);
  // New readings in the catalog.
  void refresh();

  QSize sizeHint() const override;

 signals:
  void openRequested();     // double click, or the menu
  void chooseRequested();   // "Choose sensors…"
  void onTopToggled(bool);  // from the menu
  void closeRequested();    // "Close panel"

 protected:
  void paintEvent(QPaintEvent*) override;
  void mousePressEvent(QMouseEvent* e) override;
  void mouseDoubleClickEvent(QMouseEvent* e) override;
  void contextMenuEvent(QContextMenuEvent* e) override;
  void closeEvent(QCloseEvent* e) override;

 private:
  struct Item {
    int index;  // in the catalog
    QString name, value;
    bool raised = false;
    int valueMax = 0;  // widest value so far (row layout)
  };
  int cellWidth(const Item& it) const;
  int smallIcon() const;
  void relayout();
  QFont nameFont() const;
  QFont valueFont() const;

  ChannelCatalog* catalog_;
  QStringList ids_;
  QStringList raised_;
  QList<Item> items_;
  bool row_ = false;
  int scale_ = 1;
  int opacity_ = 90;
  bool onTop_ = true;
  // Widest name and value so far: the panel grows but does not twitch.
  int nameWidth_ = 0;
  int valueWidth_ = 0;
};
