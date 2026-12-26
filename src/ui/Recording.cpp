#include "Recording.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <algorithm>
#include <charconv>
#include <cmath>
#include <utility>

namespace {

// Rows kept of a recording; a longer one is thinned out, with every peak.
constexpr size_t kRows = 20000;
constexpr size_t kMaxColumns = 4096;
constexpr qint64 kMaxLine = qint64{1} << 20;

QString iconOf(const QString& unit) {
  if (unit == QLatin1String("temp")) return QStringLiteral("thermometer");
  if (unit == QLatin1String("RPM")) return QStringLiteral("fan");
  if (unit == QLatin1String("V") || unit == QLatin1String("A")) return QStringLiteral("bolt");
  if (unit == QLatin1String("W") || unit == QLatin1String("J")) return QStringLiteral("power");
  if (unit == QLatin1String("MHz")) return QStringLiteral("clock");
  if (unit == QLatin1String("B/s")) return QStringLiteral("network");
  return QStringLiteral("gauge");
}

// One line of CSV, quotes and all.
void splitCsv(const QByteArray& line, QList<QByteArray>& out) {
  out.clear();
  QByteArray cell;
  bool quoted = false;
  for (qsizetype i = 0; i < line.size(); i++) {
    const char c = line[i];
    if (quoted) {
      if (c != '"')
        cell += c;
      else if (i + 1 < line.size() && line[i + 1] == '"')
        cell += line[++i];
      else
        quoted = false;
    } else if (c == '"') {
      quoted = true;
    } else if (c == ',') {
      out << cell;
      cell.clear();
    } else {
      cell += c;
    }
  }
  out << cell;
}

double secondsOf(const QString& text) {
  const QDateTime at = QDateTime::fromString(text, Qt::ISODateWithMs);
  return at.isValid() ? static_cast<double>(at.toMSecsSinceEpoch()) / 1000.0 : qQNaN();
}

// When a file begins; 0 where it does not say (it is refused later).
double startOf(const QString& path) {
  QFile in(path);
  if (!in.open(QIODevice::ReadOnly)) return 0;
  QByteArray line = in.readLine(kMaxLine);
  double time = 0;
  if (line.startsWith('{')) {
    time = secondsOf(QJsonDocument::fromJson(line).object().value(QStringLiteral("time")).toString());
  } else {
    QList<QByteArray> cells;
    splitCsv(in.readLine(kMaxLine).trimmed(), cells);
    time = secondsOf(QString::fromUtf8(cells.first()));
  }
  return std::isfinite(time) ? time : 0;
}

class Reader {
 public:
  explicit Reader(const std::atomic<bool>* cancel) : cancel_(cancel) {
    out_.rows = lhw::DigestHistory(0, kRows, lhw::DigestHistory::Full::Thin);
  }

  bool file(const QString& path, QString* error) {
    QFile in(path);
    if (!in.open(QIODevice::ReadOnly)) {
      *error = QCoreApplication::translate("Recording", "Cannot open %1: %2").arg(path, in.errorString());
      return false;
    }
    columns_.clear();
    const QByteArray first = in.readLine(kMaxLine).trimmed();
    const bool json = first.startsWith('{');
    const bool ok = json ? jsonLine(first) : csvHeader(first);
    if (!ok || (columns_.empty() && !json)) {
      *error =
          QCoreApplication::translate("Recording", "%1 is not a recording of lhwmon.").arg(QFileInfo(path).fileName());
      return false;
    }
    while (!in.atEnd()) {
      if (cancel_ && *cancel_) return false;
      const QByteArray line = in.readLine(kMaxLine);
      if (!line.endsWith('\n')) break;  // still being written, or cut short
      if (json)
        jsonLine(line);
      else
        csvLine(line.trimmed());
    }
    return true;
  }

  std::optional<Recording> finish(QString* error) {
    if (times_.empty()) {
      *error = QCoreApplication::translate("Recording", "There is no reading in it.");
      return std::nullopt;
    }
    // Thinned or not, a row stands for the usual time between two.
    std::sort(steps_.begin(), steps_.end());
    out_.rows.setStep(steps_.empty() ? 1 : steps_[steps_.size() / 2]);
    out_.start = times_.front();
    out_.end = times_.back();
    for (size_t i = 0; i < out_.channels.size(); i++) out_.channels[i].decimals = std::min(decimals_[i], 3);
    return std::move(out_);
  }

 private:
  // A column of the file under way: the channel it goes to, and how.
  struct Column {
    size_t channel = 0;
    bool fahrenheit = false;
  };

  // "AMD CPU · Tctl" and "°C"; the same in another file is the same channel.
  Column channelFor(const QString& id, const QString& name, const QString& unit) {
    Column column;
    column.fahrenheit = unit == QStringLiteral("°F");
    if (const auto it = known_.constFind(id); it != known_.constEnd()) {
      column.channel = *it;
      return column;
    }
    Channel ch;
    ch.id = id;
    const qsizetype dot = name.indexOf(QStringLiteral(" · "));
    ch.group = dot < 0 ? QCoreApplication::translate("Recording", "Recording") : name.left(dot);
    ch.name = dot < 0 ? name : name.mid(dot + 3);
    ch.unit = column.fahrenheit || unit == QStringLiteral("°C") ? QStringLiteral("temp") : unit;
    ch.icon = iconOf(ch.unit);
    ch.zeroBased =
        QStringList{QStringLiteral("%"), QStringLiteral("RPM"), QStringLiteral("W"), QStringLiteral("B/s")}.contains(
            ch.unit);
    ch.read = [](const Snapshot&) { return qQNaN(); };
    column.channel = out_.channels.size();
    known_.insert(id, column.channel);
    out_.channels.push_back(std::move(ch));
    decimals_.push_back(0);
    out_.rows.grow(out_.channels.size());
    return column;
  }

  bool csvHeader(const QByteArray& line) {
    splitCsv(line, cells_);
    if (cells_.isEmpty() || cells_[0] != "time") return false;
    event_ = cells_.size() > 1 && cells_[1] == "event";
    QHash<QString, int> seen;
    for (qsizetype i = event_ ? 2 : 1; i < cells_.size() && columns_.size() < kMaxColumns; i++) {
      const QString header = QString::fromUtf8(cells_[i]);
      const qsizetype bracket = header.endsWith(QLatin1Char(']')) ? header.lastIndexOf(QStringLiteral(" [")) : -1;
      QString name = bracket < 0 ? header : header.left(bracket);
      const QString unit = bracket < 0 ? QString() : header.mid(bracket + 2, header.size() - bracket - 3);
      // Two drives of the same model, two sensors without a name.
      if (const int n = ++seen[name]; n > 1) name += QStringLiteral(" (%1)").arg(n);
      columns_.push_back(channelFor(name, name, unit));
    }
    return true;
  }

  void csvLine(const QByteArray& line) {
    splitCsv(line, cells_);
    const double time = secondsOf(QString::fromUtf8(cells_[0]));
    if (!std::isfinite(time)) return;
    if (event_ && cells_.size() > 1 && !cells_[1].isEmpty()) {
      if (cells_[1] == "marker" || cells_[1].startsWith("marker: ")) mark(time, QString::fromUtf8(cells_[1].mid(8)));
      return;
    }
    const qsizetype first = event_ ? 2 : 1;
    values_.assign(out_.channels.size(), {});
    for (size_t i = 0; i < columns_.size(); i++) {
      const qsizetype cell = first + static_cast<qsizetype>(i);
      if (cell >= cells_.size()) break;
      const QByteArray& text = cells_[cell];
      double v = 0;
      const auto r = std::from_chars(text.data(), text.data() + text.size(), v);
      if (text.isEmpty() || r.ec != std::errc() || r.ptr != text.data() + text.size()) continue;
      const qsizetype dot = text.indexOf('.');
      set(columns_[i], v, dot < 0 ? 0 : static_cast<int>(text.size() - dot - 1));
    }
    row(time);
  }

  bool jsonLine(const QByteArray& line) {
    const QJsonDocument doc = QJsonDocument::fromJson(line);
    if (!doc.isObject()) return false;
    const QJsonObject o = doc.object();
    const double time = secondsOf(o.value(QStringLiteral("time")).toString());
    if (!std::isfinite(time)) return false;
    if (const QString event = o.value(QStringLiteral("event")).toString(); !event.isEmpty()) {
      if (event == QLatin1String("marker")) mark(time, o.value(QStringLiteral("text")).toString());
      for (const auto& value : o.value(QStringLiteral("columns")).toArray()) {
        const QJsonObject column = value.toObject();
        const QString id = column.value(QStringLiteral("id")).toString();
        if (id.isEmpty() || byId_.size() >= static_cast<qsizetype>(kMaxColumns)) continue;
        byId_.insert(id, channelFor(id, column.value(QStringLiteral("name")).toString(),
                                    column.value(QStringLiteral("unit")).toString()));
      }
      return true;
    }
    values_.assign(out_.channels.size(), {});
    const QJsonObject values = o.value(QStringLiteral("values")).toObject();
    for (auto it = values.begin(); it != values.end(); ++it) {
      const auto column = byId_.constFind(it.key());
      if (column == byId_.constEnd() || !it.value().isDouble()) continue;
      // The digits are gone with the text; three say as much as any sensor.
      const double v = it.value().toDouble();
      int decimals = 0;
      for (double x = v; decimals < 3 && std::abs(x - std::round(x)) > 1e-6; x *= 10) decimals++;
      set(*column, v, decimals);
    }
    row(time);
    return true;
  }

  void set(const Column& column, double v, int decimals) {
    if (column.fahrenheit) v = (v - 32) / 1.8;
    values_[column.channel] = lhw::Digest::of(v);
    decimals_[column.channel] = std::max(decimals_[column.channel], decimals);
    out_.channels[column.channel].seen = true;
  }

  void row(double time) {
    if (!times_.empty()) {
      const double step = time - times_.back();
      if (step > 0 && steps_.size() < 1000) steps_.push_back(step);
      if (step < 0) time = times_.back();  // a clock that was set back
    }
    // The first and the last are all that is needed later.
    if (times_.size() < 2)
      times_.push_back(time);
    else
      times_.back() = time;
    out_.rows.put(time, values_);
  }

  void mark(double time, const QString& text) {
    if (out_.marks.size() < 1000) out_.marks.push_back({time, text});
  }

  const std::atomic<bool>* cancel_;
  Recording out_;
  QHash<QString, size_t> known_;
  std::vector<int> decimals_;    // most seen, per channel
  std::vector<Column> columns_;  // CSV
  QHash<QString, Column> byId_;  // JSON Lines
  bool event_ = false;
  QList<QByteArray> cells_;
  std::vector<lhw::Digest> values_;
  std::vector<double> times_, steps_;
};

}  // namespace

std::optional<Recording> readRecording(const QStringList& files, QString* error, const std::atomic<bool>* cancel) {
  QString why;
  Reader reader(cancel);
  // By what is in them: a name can be given by anybody.
  std::vector<std::pair<double, QString>> sorted;
  sorted.reserve(static_cast<size_t>(files.size()));
  for (const QString& file : files) sorted.emplace_back(startOf(file), file);
  std::sort(sorted.begin(), sorted.end());
  for (const auto& [start, file] : sorted) {
    if (reader.file(file, &why)) continue;
    if (error) *error = why;
    return std::nullopt;
  }
  auto out = reader.finish(&why);
  if (!out && error) *error = why;
  return out;
}
