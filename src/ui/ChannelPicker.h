#pragma once

#include <QStringList>
#include <QWidget>

class ChannelCatalog;
class QLabel;
class QLineEdit;
class QPushButton;
class QTreeWidget;
class QTreeWidgetItem;

// Any channels of the catalog, ticked in a list grouped like the Sensors
// page, with a filter, a count and a Clear button. Channels without a
// reading yet, or hidden on the Sensors page, are listed only when ticked.
class ChannelPicker : public QWidget {
  Q_OBJECT
 public:
  explicit ChannelPicker(ChannelCatalog* catalog, QWidget* parent = nullptr);
  // Channel ids, in catalog order; those of a device that is not plugged in
  // come last, and are not on the list until it is.
  QStringList chosen() const { return chosen_; }
  void setChosen(const QStringList& ids);
  void setListMinimumHeight(int height);

 signals:
  void chosenChanged(const QStringList& ids);  // by the user

 private:
  void fill();
  void updateCount();
  void setChosenFromSet(const QSet<QString>& ids);

  ChannelCatalog* catalog_;
  QStringList chosen_;
  bool filling_ = false;
  QLineEdit* filter_;
  QTreeWidget* list_;
  QLabel* count_;
  QPushButton* clear_;
};
