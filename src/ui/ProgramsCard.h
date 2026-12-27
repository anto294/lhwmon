#pragma once

#include <QList>

#include "Widgets.h"

struct Snapshot;

// The programs that take most of the processor, or of the memory. It says
// when it is in sight: only then are they looked for.
class ProgramsCard : public SectionCard {
  Q_OBJECT
 public:
  enum class Of { Processor, Memory };
  explicit ProgramsCard(Of of, QWidget* parent = nullptr);
  void onSnapshot(const Snapshot& s);

 signals:
  void looked(bool now);

 protected:
  void showEvent(QShowEvent* e) override;
  void hideEvent(QHideEvent* e) override;

 private:
  static constexpr int kRows = 5;
  struct Row {
    ElidedLabel* name;
    Meter* share;
    QLabel* value;
  };
  Of of_;
  QList<Row> rows_;  // none in a sandbox
};
