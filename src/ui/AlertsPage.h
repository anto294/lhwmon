#pragma once

#include <QDialog>
#include <QWidget>
#include <optional>

#include "AlertManager.h"

class ChannelCatalog;
class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QSpinBox;
class QTreeWidget;

// Creating or editing one alert.
class AlertDialog : public QDialog {
  Q_OBJECT
 public:
  AlertDialog(AlertManager* manager, ChannelCatalog* catalog, const Alert& alert, bool expert,
              QWidget* parent = nullptr);
  Alert alert() const;

 private:
  // The channel at a place of the catalog; an empty one below 0.
  const Channel& shown(int index) const;
  void channelChanged();
  void updateSummary();

  AlertManager* manager_;
  ChannelCatalog* catalog_;
  Alert alert_;
  QComboBox* channel_;
  QComboBox* condition_;
  QDoubleSpinBox* threshold_;
  QDoubleSpinBox* hysteresis_;
  QSpinBox* duration_;
  QSpinBox* cooldown_;
  QCheckBox* notify_;
  QCheckBox* sound_;
  QCheckBox* cleared_;
  QCheckBox* runCommand_;
  QLineEdit* command_;
  QLabel* now_;
  QLabel* summary_;
  std::optional<int> shownUnit_;  // channel the spin boxes are set up for
  bool state_ = false;            // it tells how something stands: no threshold to type
};

// The alerts with their live state, and what they did recently.
class AlertsPage : public QWidget {
  Q_OBJECT
 public:
  AlertsPage(AlertManager* manager, ChannelCatalog* catalog, QWidget* parent = nullptr);
  void setExpert(bool expert) { expert_ = expert; }
  void onSnapshot();

 private:
  void fillAlerts();
  void updateStates();
  void fillHistory();
  void edit(int index);
  int selected() const;

  AlertManager* manager_;
  ChannelCatalog* catalog_;
  bool expert_ = false;
  bool filling_ = false;
  QTreeWidget* list_;
  QTreeWidget* history_;
  QPushButton* edit_;
  QPushButton* remove_;
  QPushButton* drives_;
  QPushButton* clearHistory_;
};
