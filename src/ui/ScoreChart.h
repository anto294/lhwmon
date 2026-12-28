#pragma once

#include <QList>
#include <QString>
#include <QWidget>

#include "Motion.h"

// Where the points of a score come from: a row for each job, with a bar for
// one core and one for all of them, from zero, next to the line of the 1000
// points everybody is measured by. Another score, to compare with, is a mark
// on each bar.
class ScoreChart : public QWidget {
  Q_OBJECT
 public:
  struct Bar {
    double points = 0;  // 0: not known yet
    double other = 0;   // 0: nothing to compare with
    QString tip;        // what was measured, for the pointer
    int color = 0;      // 0 one core, 1 all cores, 2 memory
  };
  struct Row {
    QString name;
    QList<Bar> bars;
  };
  explicit ScoreChart(QWidget* parent = nullptr);
  void setRows(const QList<Row>& rows);
  // The colours of the bars, by Bar::color.
  static QColor barColor(int color);

  QSize sizeHint() const override;
  QSize minimumSizeHint() const override;

 protected:
  void paintEvent(QPaintEvent* e) override;
  bool event(QEvent* e) override;

 private:
  struct Place {
    QRectF names, bars;  // the columns
    double top = 1000;   // the points at the right end of the bars
  };
  Place place() const;
  qreal rowHeight(const Row& row) const;
  // The bar at `at`; null: none.
  const Bar* barAt(const QPointF& at) const;

  QList<Row> rows_;
  QList<double> from_;  // the bars as they were, to go from
  double topFrom_ = 1500, top_ = 1500;
  motion::Run run_;
};
