#pragma once

#include <QAbstractItemModel>
#include <QDialog>
#include <QSortFilterProxyModel>
#include <QStyledItemDelegate>
#include <QVector>
#include <QWidget>
#include <vector>

#include "Hwmon.h"
#include "SensorSettings.h"
#include "Series.h"

struct Snapshot;
class SensorPrefs;
class QTreeView;
class QLineEdit;
class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
class QLabel;
class QToolButton;
class QPushButton;

// Tree model of every hwmon channel, grouped by chip: Sensor | Current |
// Min | Max | Average | History. Min/Max/Average are the values observed
// since the last reset (not the chip's alarm limits, which go in the
// tooltip). Names, order, hidden channels and decimals follow SensorPrefs;
// the values arrive already corrected (Snapshot::sensors).
class SensorModel : public QAbstractItemModel {
  Q_OBJECT
 public:
  enum Column { Name, Current, Min, Max, Average, History, ColumnCount };
  enum Role {
    SeriesRole = Qt::UserRole + 1,
    KindRole,
    ActiveRole,
    GoneRole,  // the device was unplugged
    IsChipRole,
    ChipNameRole,
    HiddenRole,  // the channel or its whole chip is hidden
    ChipRole,    // index into the chips
    SensorRole,  // index into the chip's sensors; -1 on chip rows
  };

  SensorModel(const std::vector<lhw::Chip>& chips, const SensorPrefs* prefs, QObject* parent = nullptr);

  void update(const Snapshot& s);
  void resetStatistics();
  // The customisations changed: rebuilds the rows, and restarts the
  // statistics of channels whose correction changed.
  void reload();
  // There are more chips, after the others, which go on as they were.
  void chipsAdded();
  // The temperature unit changed: repaint every value.
  void refreshValues();

  QModelIndex index(int row, int column, const QModelIndex& parent = {}) const override;
  QModelIndex parent(const QModelIndex& child) const override;
  int rowCount(const QModelIndex& parent = {}) const override;
  int columnCount(const QModelIndex& = {}) const override { return ColumnCount; }
  QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override;
  QVariant headerData(int section, Qt::Orientation o, int role = Qt::DisplayRole) const override;

 signals:
  // Emitted once, after the first snapshot decided which channels are connected.
  void activityKnown();
  // One that had nothing to show then has now: a fan that started, a card
  // that woke up. `chipIsNew`: the first of its chip.
  void sensorAppeared(const QModelIndex& chip, bool chipIsNew);
  // The device of this chip was unplugged, or is back.
  void chipMoved(const QModelIndex& chip, bool gone);

 private:
  struct Row {
    size_t sensor;  // index into the chip's sensors
    int flat;       // index into Snapshot::sensors and series_
  };
  struct Group {
    size_t chip;
    std::vector<Row> rows;
  };
  void build();
  void addSensors();  // of the chips that have none here yet

  const std::vector<lhw::Chip>& chips_;
  const SensorPrefs* prefs_;
  std::vector<int> chipStart_;  // flat index of each chip's first sensor
  std::vector<bool> gone_;      // per chip
  std::vector<lhw::Series> series_;
  std::vector<bool> decided_;    // whether the next two are known: from its first reading on
  std::vector<bool> active_;     // has something to show
  std::vector<bool> mayAppear_;  // not yet, but could: watched
  std::vector<Group> groups_;
  lhw::SensorSettings applied_;  // corrections behind the current statistics
  bool activityKnown_ = false;
};

class SensorFilter : public QSortFilterProxyModel {
  Q_OBJECT
 public:
  using QSortFilterProxyModel::QSortFilterProxyModel;
  void setShowUnused(bool show);
  void setShowHidden(bool show);
  void setText(const QString& text);
  // Basic mode: temperatures and fans only.
  void setEssentialOnly(bool on);

 protected:
  bool filterAcceptsRow(int row, const QModelIndex& parent) const override;

 private:
  template <typename F>
  void changeFilter(F&& apply);
  bool showUnused_ = false;
  bool showHidden_ = false;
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

// Name, correction, decimals and visibility of one channel.
class SensorDialog : public QDialog {
  Q_OBJECT
 public:
  // `raw`: the channel's latest reading as the chip reports it (NaN if none).
  SensorDialog(const lhw::Chip& chip, const lhw::Sensor& sensor, lhw::SensorCustom custom, double raw,
               QWidget* parent = nullptr);
  lhw::SensorCustom result() const;

 private:
  void updatePreview();
  void setFields(const lhw::SensorCustom& c);

  const lhw::Sensor sensor_;  // a copy: the lists may change while the dialog is open
  double raw_;
  QLineEdit* name_;
  QDoubleSpinBox* scale_;
  QDoubleSpinBox* offset_;
  QComboBox* decimals_;
  QCheckBox* hidden_;
  QLabel* preview_;
};

class SensorsPage : public QWidget {
  Q_OBJECT
 public:
  SensorsPage(const std::vector<lhw::Chip>& chips, SensorPrefs* prefs, QWidget* parent = nullptr);
  void onSnapshot(const Snapshot& s);
  // There are more chips, after the others.
  void chipsAdded();
  int visibleSensorCount() const;
  // Basic mode: temperatures and fans, no unused channels, no average column.
  void setExpert(bool expert);
  // Opens the customisation dialog of a sensor ("chip id/attr"); for tests
  // and screenshots. False if there is no such sensor.
  bool customiseSensor(const QString& id);
  // Fixes the Diagnostics page found, shown on the "Missing a sensor?" button.
  void setSuggestions(int count);

 signals:
  void diagnosticsRequested();

 private:
  void expandAll();
  void updateCount();
  bool eventFilter(QObject* watched, QEvent* e) override;
  // So that no column is beyond the edge, until the user sizes one.
  void fitColumns();
  void showMenu(const QPoint& pos);
  void customise(size_t chip, size_t sensor);
  void renameChip(size_t chip);
  void updateHiddenToggle();

  const std::vector<lhw::Chip>& chips_;
  SensorPrefs* prefs_;
  SensorModel* model_;
  SensorFilter* filter_;
  QTreeView* view_;
  QLineEdit* search_;
  QCheckBox* showUnused_;
  QCheckBox* showHidden_;
  QLabel* count_;
  QPushButton* missing_;
  bool fitting_ = false, widthsChosen_ = false;
  QVector<double> raw_;  // last readings as reported, for the dialog's preview
};
