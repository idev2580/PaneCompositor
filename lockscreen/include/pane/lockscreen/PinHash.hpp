// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include <QByteArray>
#include <QString>

// The lock screen PIN (docs/design/LockScreen.md 2.3 and 7, answers 3, 4).
// Only a hash is stored, in ~/.config/pane/lockscreen-pin (mode 0600),
// made with libxcrypt's yescrypt ("$y$"). No file means no PIN is set,
// and the lock screen uses the account password.
namespace pane::lockscreen {

[[nodiscard]] QString pinFilePath();
// Digits only, at least 4 (answer 4), at most 32.
[[nodiscard]] bool isValidPin(const QString& pin);
// A new yescrypt hash of `pin`, or an empty array on failure.
[[nodiscard]] QByteArray hashPin(const QByteArray& pin);
// True when `pin` matches `hash` (compared in constant time).
[[nodiscard]] bool verifyPin(const QByteArray& pin, const QByteArray& hash);
// The stored hash, or empty when no PIN is set.
[[nodiscard]] QByteArray readPinHash();
[[nodiscard]] bool pinIsSet();
// Replaces the stored hash atomically. The file is never readable by
// other users, not even for a moment.
[[nodiscard]] bool writePinHash(const QByteArray& hash, QString* error = nullptr);
// Removes the stored PIN. True when no PIN is left.
[[nodiscard]] bool removePinHash(QString* error = nullptr);

} // namespace pane::lockscreen
