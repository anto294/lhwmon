#pragma once

#include <QWidget>

class ChannelCatalog;
class ChannelPicker;
class DesktopManager;
class QCheckBox;
class QComboBox;
class QLabel;
class QPushButton;
class QSpinBox;

// The tray icon and the compact panel: what they show and how they behave.
class DesktopPage : public QWidget {
  Q_OBJECT
 public:
  DesktopPage(ChannelCatalog* catalog, DesktopManager* desktop, QWidget* parent = nullptr);
  void setExpert(bool expert);
  void onSnapshot();

 private:
  void load();
  void save();
  void fillTrayChannels();
  void updatePanelButton();

  ChannelCatalog* catalog_;
  DesktopManager* desktop_;
  bool loading_ = false;

  ChannelPicker* picker_;
  QCheckBox* tray_;
  QComboBox* trayChannel_;
  QLabel* trayPreview_;
  QCheckBox* closeToTray_;
  QCheckBox* startInTray_;
  QLabel* noTray_;
  QPushButton* panelButton_;
  QCheckBox* onTop_;
  QComboBox* layout_;
  QComboBox* scale_;
  QSpinBox* opacity_;
  QCheckBox* panelAtStart_;
  QList<QWidget*> expertRows_;
};
