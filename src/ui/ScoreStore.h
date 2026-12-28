#pragma once

#include <QByteArray>
#include <QDateTime>
#include <QString>
#include <vector>

#include "ScoreFile.h"

// The scores kept on this computer: its own, and those of others added from
// their files. Each stays the file it was, byte by byte, in a folder of the
// saved results: a seal is of a file, not of what it says.
struct KeptScore {
  QString file;  // its name in the folder
  bool mine = false;
  QDateTime when;  // it was taken; of somebody else's: when it was added
  QString name;    // the user's own for it; may be empty. Never in the file.
  QByteArray text;
  lhw::ScoreReading reading;
};

class ScoreStore {
 public:
  // `authority`: the key seals are checked with.
  explicit ScoreStore(QString folder = {}, const lhw::Ed25519Key* authority = lhw::scoreAuthority());

  // The oldest first.
  const std::vector<KeptScore>& all() const { return scores_; }
  // Its index; -1 when it is no score, or could not be written (`error` then
  // says why).
  int add(const QByteArray& text, bool mine, QString* error = nullptr);
  // The index of the same file, if it is here already; -1.
  int find(const QByteArray& text) const;
  bool rename(int index, const QString& name, QString* error = nullptr);
  bool remove(int index, QString* error = nullptr);

  // Why a file was not taken, for people to read.
  static QString errorText(lhw::ScoreReadError error);

 private:
  void load();
  bool saveNames(QString* error) const;

  QString folder_;
  const lhw::Ed25519Key* authority_;
  std::vector<KeptScore> scores_;
};
