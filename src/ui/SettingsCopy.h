#pragma once

// The settings in a file: to take them up again after a reinstallation, or to
// go back to them. A JSON file with what QSettings holds, readable by a person.
//
// What is kept for each computer ("fans/<machine>") goes back to the computer it
// was of. The token of remote monitoring is a file of its own, never in a copy.

#include <QByteArray>
#include <QDateTime>
#include <QMap>
#include <QString>
#include <QStringList>
#include <QVariant>
#include <optional>

struct SettingsCopy {
  QString version;  // of the lhwmon that saved it
  QDateTime saved;
  QString machine;  // where it was saved: SystemProfile::machineKey()
  // Two choices of the Settings page that are files of their own; unset where
  // lhwmon does not offer them.
  std::optional<bool> atLogin, inMenu;
  QMap<QString, QVariant> values;

  // The settings as they are now.
  static SettingsCopy now(const QString& machine);

  QByteArray toFile() const;
  // Nothing when `file` is not a copy, with the reason in `error`.
  static std::optional<SettingsCopy> fromFile(const QByteArray& file, QString* error);

  // Whether it holds what is kept for this computer.
  bool knows(const QString& machine) const;

  // What its alerts run, as the user: whoever wrote the file chose it, so it is
  // shown and asked about first.
  QStringList commands() const;
  void dropCommands();

  // Puts the copy in place of the settings. What it leaves out goes back to the
  // default, but for the computers it knows nothing of. False when the settings
  // cannot be written.
  bool restore() const;
};
