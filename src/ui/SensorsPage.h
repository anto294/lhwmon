#pragma once

#include <QAbstractItemModel>
#include <QSortFilterProxyModel>
#include <QStyledItemDelegate>
#include <QWidget>
#include <vector>

#include "Hwmon.h"
#include "Series.h"

struct Snapshot;
class QTreeView;
class QLineEdit;
class QCheckBox;
class QLabel;

// Tree model of every hwmon channel, grouped by chip: Sensor | Current |
// Min | Max | Average | History. Min/Max/Average are the values observed
// since the last reset (not the chip's alarm limits, which go in the tooltip).
class SensorModel : public QAbstractItemModel {
  Q_OBJECT
 public:
  enum Column { Name, Current, Min, Max, Average, History, ColumnCount };
  enum Role { SeriesRole = Qt::UserRole + 1, KindRole, ActiveRole, IsChipRole, ChipNameRole };

  explicit SensorModel(const std::vector<lhw::Chip>& chips, QObject* parent = nullptr);

  void update(const Snapshot& s);
  void resetStatistics();

  QModelIndex index(int row, int column, const QModelIndex& parent = {}) const override;
  QModelIndex parent(const QModelIndex& child) const override;
  int rowCount(const QModelIndex& parent = {}) const override;
  int columnCount(const QModelIndex& = {}) const override { return ColumnCount; }
  QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override;
  QVariant headerData(int section, Qt::Orientation o, int role = Qt::DisplayRole) const override;

 signals:
  // Emitted once, after the first snapshot decided which channels are connected.
  void activityKnown();

 private:
  struct Row {
    const lhw::Sensor* sensor;
    lhw::Series series{120};
    bool active = true;
  };
  struct Group {
    const lhw::Chip* chip;
    std::vector<Row> rows;
  };
  const std::vector<lhw::Chip>& chips_;
  std::vector<Group> groups_;
  bool activityDecided_ = false;
};

class SensorFilter : public QSortFilterProxyModel {
  Q_OBJECT
 public:
  using QSortFilterProxyModel::QSortFilterProxyModel;
  void setShowUnused(bool show);
  void setText(const QString& text);
  // Basic mode: temperatures and fans only.
  void setEssentialOnly(bool on);

 protected:
  bool filterAcceptsRow(int row, const QModelIndex& parent) const override;

 private:
  template <typename F>
  void changeFilter(F&& apply);
  bool showUnused_ = false;
  bool essentialOnly_ = false;
  QString text_;
};

// Paints the sensor and chip names with their icons and the history sparkline.
class SensorDelegate : public QStyledItemDelegate {
  Q_OBJECT
 public:
  using QStyledItemDelegate::QStyledItemDelegate;
  void paint(QPainter* p, const QStyleOptionViewItem& opt, const QModelIndex& index) const override;
  QSize sizeHint(const QStyleOptionViewItem& opt, const QModelIndex& index) const override;
};

class SensorsPage : public QWidget {
  Q_OBJECT
 public:
  explicit SensorsPage(const std::vector<lhw::Chip>& chips, QWidget* parent = nullptr);
  void onSnapshot(const Snapshot& s);
  int visibleSensorCount() const;
  // Basic mode: temperatures and fans, no unused channels, no average column.
  void setExpert(bool expert);

 private:
  void expandAll();

  SensorModel* model_;
  SensorFilter* filter_;
  QTreeView* view_;
  QLineEdit* search_;
  QCheckBox* showUnused_;
  QLabel* count_;
};
