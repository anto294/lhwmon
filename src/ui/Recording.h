#pragma once

#include <QString>
#include <QStringList>
#include <atomic>
#include <optional>
#include <vector>

#include "Channels.h"
#include "GraphChart.h"
#include "LongHistory.h"

// What the Logging page wrote (CSV or JSON Lines), or the samples of a chart
// saved as CSV, read back for the graphs.
struct Recording {
  std::vector<Channel> channels;
  lhw::DigestHistory rows;
  std::vector<TimeMark> marks;
  double start = 0, end = 0;  // seconds since the epoch
};

// Several files make one recording: a long one has a file per day. Nullopt,
// and `error`, when one is not a recording or cannot be read; `cancel` ends it
// early, the same way. May run in any thread.
std::optional<Recording> readRecording(const QStringList& files, QString* error,
                                       const std::atomic<bool>* cancel = nullptr);
