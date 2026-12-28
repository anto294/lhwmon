#include "ScoreStore.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QHash>
#include <QSaveFile>
#include <algorithm>
#include <utility>

#include "AppControl.h"

namespace {

const QString kMine = QStringLiteral("mine-"), kAdded = QStringLiteral("added-");
const QString kWhen = QStringLiteral("yyyyMMdd-HHmmss-zzz");
const QString kNames = QStringLiteral("names.txt");  // "<file><tab><name>"

bool write(const QString& path, const QByteArray& data, QString* error) {
  QSaveFile f(path);
  if (f.open(QIODevice::WriteOnly) && f.write(data) == data.size() && f.commit()) return true;
  if (error) *error = f.errorString();
  return false;
}

}  // namespace

ScoreStore::ScoreStore(QString folder, const lhw::Ed25519Key* authority)
    : folder_(folder.isEmpty() ? QDir(app::resultsFolder()).filePath(QStringLiteral("scores")) : std::move(folder)),
      authority_(authority) {
  load();
}

void ScoreStore::load() {
  const QDir dir(folder_);
  QHash<QString, QString> names;
  if (QFile f(dir.filePath(kNames)); f.open(QIODevice::ReadOnly))
    for (const QString& line : QString::fromUtf8(f.readAll()).split(QLatin1Char('\n')))
      if (const auto tab = line.indexOf(QLatin1Char('\t')); tab > 0) names[line.left(tab)] = line.mid(tab + 1);
  for (const QString& name : dir.entryList({QStringLiteral("*.json")}, QDir::Files)) {
    QFile f(dir.filePath(name));
    if (f.size() > static_cast<qint64>(lhw::kLargestScoreFile) || !f.open(QIODevice::ReadOnly)) continue;
    KeptScore s;
    s.file = name;
    s.mine = name.startsWith(kMine);
    s.text = f.readAll();
    s.name = names.value(name);
    const QString stamp = name.section(QLatin1Char('-'), 1).left(kWhen.size());
    s.when = QDateTime::fromString(stamp, kWhen);
    // One of another scale stays where it is, for the lhwmon that knows it.
    auto reading = lhw::readScore({s.text.constData(), static_cast<size_t>(s.text.size())}, authority_);
    if (!reading || !s.when.isValid()) continue;
    s.reading = std::move(*reading);
    scores_.push_back(std::move(s));
  }
  std::stable_sort(scores_.begin(), scores_.end(),
                   [](const KeptScore& a, const KeptScore& b) { return a.when < b.when; });
}

int ScoreStore::find(const QByteArray& text) const {
  for (size_t i = 0; i < scores_.size(); i++)
    if (scores_[i].text == text) return static_cast<int>(i);
  return -1;
}

int ScoreStore::add(const QByteArray& text, bool mine, QString* error) {
  lhw::ScoreReadError why{};
  auto reading = lhw::readScore({text.constData(), static_cast<size_t>(text.size())}, authority_, &why);
  if (!reading) {
    if (error) *error = errorText(why);
    return -1;
  }
  KeptScore s;
  s.mine = mine;
  // After all the others, also when two come in the same moment or the clock
  // was set back: their order is that of their times.
  s.when = QDateTime::currentDateTime();
  if (!scores_.empty() && s.when <= scores_.back().when) s.when = scores_.back().when.addMSecs(1);
  s.text = text;
  s.reading = std::move(*reading);
  if (!QDir().mkpath(folder_) && error)
    *error = QCoreApplication::translate("ScoreStore", "Cannot make the folder %1.").arg(folder_);
  const QDir dir(folder_);
  do {
    s.file = (mine ? kMine : kAdded) + s.when.toString(kWhen) + QStringLiteral(".json");
    if (!dir.exists(s.file)) break;
    s.when = s.when.addMSecs(1);
  } while (true);
  if (!write(dir.filePath(s.file), text, error)) return -1;
  scores_.push_back(std::move(s));
  return static_cast<int>(scores_.size()) - 1;
}

bool ScoreStore::rename(int index, const QString& name, QString* error) {
  if (index < 0 || index >= static_cast<int>(scores_.size())) return false;
  QString& now = scores_[static_cast<size_t>(index)].name;
  const QString before = std::exchange(now, name.simplified());
  if (saveNames(error)) return true;
  now = before;
  return false;
}

bool ScoreStore::remove(int index, QString* error) {
  if (index < 0 || index >= static_cast<int>(scores_.size())) return false;
  QFile f(QDir(folder_).filePath(scores_[static_cast<size_t>(index)].file));
  if (f.exists() && !f.remove()) {
    if (error) *error = f.errorString();
    return false;
  }
  scores_.erase(scores_.begin() + index);
  return saveNames(error);
}

bool ScoreStore::saveNames(QString* error) const {
  QString text;
  for (const KeptScore& s : scores_)
    if (!s.name.isEmpty()) text += s.file + QLatin1Char('\t') + s.name + QLatin1Char('\n');
  return write(QDir(folder_).filePath(kNames), text.toUtf8(), error);
}

QString ScoreStore::errorText(lhw::ScoreReadError error) {
  switch (error) {
    case lhw::ScoreReadError::OtherScale:
      return QCoreApplication::translate("ScoreStore",
                                         "It was taken with another scale. Points of two scales cannot be compared.");
    case lhw::ScoreReadError::Damaged:
      return QCoreApplication::translate("ScoreStore", "It is a score, but parts of it are missing or make no sense.");
    default:
      return QCoreApplication::translate("ScoreStore", "It is not a score saved by lhwmon.");
  }
}
