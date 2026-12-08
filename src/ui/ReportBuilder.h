#pragma once

#include <QCoreApplication>
#include <QString>
#include <QStringList>

#include "Report.h"
#include "SystemProfile.h"

struct Snapshot;
class ChannelCatalog;

// Fills an lhw::Report with what every page shows, in the user's language:
// the machine's static facts (SystemProfile) and the latest live readings.
class ReportBuilder {
  Q_DECLARE_TR_FUNCTIONS(ReportBuilder)

 public:
  struct Part {
    QString key;    // "processor"
    QString title;  // "Processor"
  };
  // Every part a report can hold, in report order.
  static QList<Part> parts();

  ReportBuilder(const SystemProfile& profile, const Snapshot* latest, const ChannelCatalog* catalog);
  // A report of the given parts (all of them when `keys` is empty).
  lhw::Report build(const QStringList& keys = {}) const;
  // What a private report shows in place of a hidden value, and says about it.
  static lhw::ReportOptions options(bool privacy);

 private:
  lhw::ReportSection summary() const;
  lhw::ReportSection operatingSystem() const;
  lhw::ReportSection motherboard() const;
  lhw::ReportSection processor() const;
  lhw::ReportSection memory() const;
  lhw::ReportSection graphics() const;
  lhw::ReportSection storage() const;
  lhw::ReportSection network() const;
  lhw::ReportSection devices() const;
  lhw::ReportSection power() const;
  lhw::ReportSection sensors() const;

  const SystemProfile& p_;
  const Snapshot* s_;
  const ChannelCatalog* catalog_;
};
