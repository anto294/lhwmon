#pragma once

#include <QList>
#include <QWidget>
#include <functional>
#include <string>

#include "Report.h"

class QCheckBox;
class QComboBox;
class QLabel;
class QPlainTextEdit;
class QPushButton;

// Tools → Report: the whole machine as an HTML, plain-text or JSON file,
// with identifiers (serial numbers, MAC addresses, ...) left out unless
// the user asks for them.
class ReportPage : public QWidget {
  Q_OBJECT
 public:
  // `make` builds a report of the given parts (all when empty).
  using Maker = std::function<lhw::Report(const QStringList& parts)>;
  // `debugFile` writes the debug file (core/DebugFile.h); called on
  // another thread.
  using DebugMaker = std::function<std::string()>;
  ReportPage(Maker make, DebugMaker debugFile, QWidget* parent = nullptr);
  void setExpert(bool expert);

  // The report as the options stand, written out.
  QString render() const;

 private:
  lhw::ReportFormat format() const;
  QStringList selectedParts() const;
  void save();
  void saveDebugFile();
  void saveSettings() const;
  void updatePreview();

  Maker make_;
  DebugMaker debugFile_;
  bool expert_ = false;
  QComboBox* format_;
  QCheckBox* privacy_;
  QWidget* partsBox_;
  QList<QCheckBox*> parts_;
  QPushButton* copy_;
  QLabel* status_;
  QPushButton* debugButton_;
  QLabel* debugStatus_;
  QWidget* previewCard_;
  QPlainTextEdit* preview_;
};
