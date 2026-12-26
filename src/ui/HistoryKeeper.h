#pragma once

#include <QObject>
#include <QString>
#include <limits>
#include <memory>
#include <string>
#include <thread>
#include <vector>

#include "LongHistory.h"

class ChannelCatalog;

// The readings of the last week, a minute at a time, for the graphs. They are
// kept in files, so that the graphs go back to before lhwmon was started; a
// folder per computer, as the settings.
class HistoryKeeper : public QObject {
  Q_OBJECT
 public:
  static constexpr int kDays = 7;

  enum class Files {
    None,  // everything stays in memory: this is another computer (--sysroot)
    Read,  // for a run that only takes a picture (--screenshot)
    Keep,
  };
  HistoryKeeper(ChannelCatalog* catalog, const QString& folder, Files files = Files::Keep, QObject* parent = nullptr);
  ~HistoryKeeper() override;  // writes what is left

  // Whether the readings outlive the app ("graphs/keep"). Turned off, those
  // kept so far are deleted, of every computer.
  static bool keeping();
  void setKeeping(bool on);
  // The folder of the computer called `machineKey`.
  static QString folderFor(const QString& machineKey);

  const lhw::DigestHistory& digests() const { return digests_; }
  // The graphs go back to `from`: what the files have of it is read, in the
  // background; loaded() when it is there.
  void need(double from);
  // The start of the oldest day there are files of; NaN: no files.
  double oldestFile() const;

  // Called after the catalog has read a snapshot.
  void onSnapshot();

 signals:
  void loaded();

 private:
  bool reads() const { return mode_ != Files::None && keeping(); }
  void updateIds();
  void write();
  void finishLoading(lhw::DigestHistory& read, double from, int turn);
  void startOver();
  void keepOwn(lhw::DigestHistory& into) const;

  ChannelCatalog* catalog_;
  std::string folder_;
  Files mode_;
  std::vector<std::string> ids_;
  std::unique_ptr<lhw::MinuteFiles> files_;  // to write to; none: nothing is kept
  lhw::MinuteMeter meter_;
  lhw::DigestHistory digests_;
  std::vector<lhw::MinuteRow> pending_;  // not written yet
  double loadedFrom_ = std::numeric_limits<double>::infinity();
  double wanted_ = std::numeric_limits<double>::infinity();
  double started_ = 0;  // the first reading of this run
  double last_ = 0;     // the latest one
  int turn_ = 0;        // what is being read is of use only while this stays the same
  bool loading_ = false, told_ = false;
  std::thread loader_;
};
