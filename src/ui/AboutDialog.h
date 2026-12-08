#pragma once

#include <QDialog>

// About lhwmon: version and build, where settings live, licence, links to
// the project, its issues and releases, and how to support it (on GitHub).
// "Copy system details" puts what a bug report needs on the clipboard.
class AboutDialog : public QDialog {
  Q_OBJECT
 public:
  explicit AboutDialog(QWidget* parent = nullptr);

  // Version, Qt, system and desktop: the lines a bug report starts with.
  static QString systemDetails();
};
