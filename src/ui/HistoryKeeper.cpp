#include "HistoryKeeper.h"

#include <QDir>
#include <QSettings>
#include <algorithm>
#include <cmath>
#include <memory>

#include "AppControl.h"
#include "AppSettings.h"
#include "Channels.h"

namespace {

constexpr const char* kKeep = "graphs/keep";
// Written so often: a crash loses no more than this, and a disk is not kept awake.
constexpr size_t kMinutesTogether = 10;
constexpr double kDay = 24 * 3600;

}  // namespace

HistoryKeeper::HistoryKeeper(ChannelCatalog* catalog, const QString& folder, Files files, QObject* parent)
    : QObject(parent), catalog_(catalog), folder_(folder.toStdString()), mode_(files) {
  updateIds();
  if (mode_ == Files::Keep && keeping()) files_ = std::make_unique<lhw::MinuteFiles>(folder_, kDays);
  connect(catalog_, &ChannelCatalog::grew, this, [this] {
    updateIds();
    startOver();  // the files may know them from another time
  });
}

// The files are to be read again, when somebody looks.
void HistoryKeeper::startOver() {
  turn_++;
  loadedFrom_ = wanted_ = std::numeric_limits<double>::infinity();
}

HistoryKeeper::~HistoryKeeper() {
  if (loader_.joinable()) loader_.join();
  if (auto row = meter_.finish()) pending_.push_back(std::move(*row));
  write();
}

bool HistoryKeeper::keeping() { return QSettings().value(QLatin1String(kKeep), true).toBool(); }

QString HistoryKeeper::folderFor(const QString& machineKey) { return QDir(app::historyFolder()).filePath(machineKey); }

void HistoryKeeper::setKeeping(bool on) {
  QSettings().setValue(QLatin1String(kKeep), on);
  if (on) {
    if (!files_ && mode_ == Files::Keep) files_ = std::make_unique<lhw::MinuteFiles>(folder_, kDays);
    return;
  }
  files_.reset();
  pending_.clear();
  lhw::removePaths({app::historyFolder().toStdString()});
  // Forgotten here as well, down to the start of this run.
  lhw::DigestHistory now(ids_.size());
  keepOwn(now);
  digests_ = std::move(now);
  startOver();
  emit loaded();
}

// Adds what is in memory, of this run alone or of all that `into` does not
// have.
void HistoryKeeper::keepOwn(lhw::DigestHistory& into) const {
  std::vector<lhw::Digest> values(ids_.size());
  for (size_t i = reads() ? 0 : digests_.lowerBound(started_ - 60); i < digests_.size(); i++) {
    const double time = digests_.time(i);
    const size_t at = into.lowerBound(time);
    if (at < into.size() && into.time(at) == time) continue;
    for (size_t c = 0; c < values.size(); c++) values[c] = digests_.at(c, i);
    into.put(time, values);
  }
}

void HistoryKeeper::updateIds() {
  const auto& channels = catalog_->channels();
  for (size_t i = ids_.size(); i < channels.size(); i++) ids_.push_back(channels[i].id.toStdString());
  digests_.grow(ids_.size());
}

void HistoryKeeper::write() {
  if (!files_ || pending_.empty()) return;
  std::string error;
  if (files_->append(ids_, pending_, &error)) {
    pending_.clear();
    told_ = false;
    return;
  }
  if (!told_) qWarning("The history of the graphs cannot be written: %s", error.c_str());
  told_ = true;
  // Tried again with the next ones, up to a day of them.
  const auto most = static_cast<size_t>(kDay / 60);
  if (pending_.size() > most) pending_.erase(pending_.begin(), pending_.end() - static_cast<std::ptrdiff_t>(most));
}

void HistoryKeeper::onSnapshot() {
  const double now = catalog_->time();
  if (now - last_ > kDays * kDay) {
    // The first one; or the clock was wrong until now, and so was what was
    // looked for in the files.
    started_ = now;
    startOver();
  }
  last_ = now;
  auto row = meter_.push(now, catalog_->values());
  if (!row) return;
  digests_.put(row->middle(), row->values);
  if (!files_) return;
  pending_.push_back(std::move(*row));
  if (pending_.size() >= kMinutesTogether && !loading_) write();
}

double HistoryKeeper::oldestFile() const {
  if (!reads()) return qQNaN();
  const auto names = lhw::MinuteFiles::list(folder_);
  return names.empty() ? qQNaN() : static_cast<double>(lhw::MinuteFiles::dayOf(names.front())) * kDay;
}

void HistoryKeeper::need(double from) {
  if (!reads() || !std::isfinite(from)) return;
  from = std::floor(from / kDay) * kDay;  // files are of a day
  if (from >= loadedFrom_) return;
  wanted_ = std::min(wanted_, from);
  if (loading_) return;
  // From here on the files have everything up to now, and are left alone
  // until they have been read.
  write();
  loading_ = true;
  if (loader_.joinable()) loader_.join();
  loader_ = std::thread([this, folder = folder_, ids = ids_, from = wanted_, to = last_, turn = turn_] {
    auto read = std::make_shared<lhw::DigestHistory>(ids.size());
    lhw::MinuteFiles::read(folder, ids, from, to, *read);
    QMetaObject::invokeMethod(
        this, [this, read, from, turn] { finishLoading(*read, from, turn); }, Qt::QueuedConnection);
  });
}

void HistoryKeeper::finishLoading(lhw::DigestHistory& read, double from, int turn) {
  loading_ = false;
  if (!reads()) return;  // turned off meanwhile
  read.grow(ids_.size());
  // What this run has and the files do not: the last minutes, or all of them
  // where they could not be written or were not to be kept for a while.
  keepOwn(read);
  digests_ = std::move(read);
  if (turn == turn_) loadedFrom_ = from;
  const double more = wanted_;
  wanted_ = std::numeric_limits<double>::infinity();
  if (more < loadedFrom_) need(more);  // asked for meanwhile
  emit loaded();
}
