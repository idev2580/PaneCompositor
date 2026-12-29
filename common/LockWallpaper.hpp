// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include <QCryptographicHash>
#include <QDir>
#include <QFileInfo>
#include <QImageReader>
#include <QSaveFile>
#include <QSize>
#include <sys/stat.h>
#include <unistd.h>

namespace pane::lockWallpaper {

// Never fall back to a shared temporary directory.
inline bool privatePath(const QString& path, mode_t mode) {
    struct stat info{};
    return ::lstat(QFile::encodeName(path).constData(), &info) == 0 &&
        info.st_uid == ::geteuid() && (info.st_mode & (S_IFMT | 0777)) == mode;
}

inline QString directory(bool create) {
    const QString runtime = qEnvironmentVariable("XDG_RUNTIME_DIR");
    if (!QDir::isAbsolutePath(runtime) || !privatePath(runtime, S_IFDIR | 0700)) return {};
    const QString dir = runtime + "/pane-lock-wallpaper";
    if (create) ::mkdir(QFile::encodeName(dir).constData(), 0700);
    return privatePath(dir, S_IFDIR | 0700) ? dir : QString{};
}

// Include the inode and nanosecond change time so even replacements with
// the same filename, size and restored modification time invalidate the image.
inline QString pathFor(const QString& source, const QString& fit, QSize size) {
    if (size.isEmpty() || !QDir::isAbsolutePath(source) ||
        (fit != "cover" && fit != "contain" && fit != "stretch")) return {};
    struct stat info{};
    if (::stat(QFile::encodeName(source).constData(), &info) != 0 ||
        !S_ISREG(info.st_mode) || !QFileInfo(source).isReadable()) return {};
    const QString dir = directory(false);
    if (dir.isEmpty()) return {};
    const auto key = QStringLiteral("v1/%1/%2/%3/%4/%5/%6/%7/%8/%9")
        .arg(info.st_dev).arg(info.st_ino).arg(info.st_size)
        .arg(info.st_ctim.tv_sec).arg(info.st_ctim.tv_nsec)
        .arg(size.width()).arg(size.height()).arg(fit, source);
    return dir + "/" + QString::fromLatin1(
        QCryptographicHash::hash(key.toUtf8(), QCryptographicHash::Sha256).toHex()) + ".img";
}

inline bool available(const QString& path) {
    return !path.isEmpty() && privatePath(path, S_IFREG | 0600);
}

// Called on the shell worker only. The lock client can read a complete
// previous generation or decode the original, never a partial write.
inline QString prepare(const QString& source, const QString& fit, QSize size) {
    const QSize target = size;
    const QString path = pathFor(source, fit, target);
    if (path.isEmpty() || available(path)) return path;
    QImageReader reader(source);
    const QSize original = reader.size();
    if (original.isEmpty()) return {};
    if (fit == "cover") {
        const QSize crop = size.scaled(original, Qt::KeepAspectRatio);
        reader.setClipRect(QRect(QPoint((original.width() - crop.width()) / 2,
            (original.height() - crop.height()) / 2), crop));
    } else if (fit == "contain") {
        size = original.scaled(size, Qt::KeepAspectRatio);
    }
    reader.setScaledSize(size);
    const QImage image = reader.read();
    if (image.isNull()) return {};
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly) ||
        !file.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner) ||
        !image.save(&file, image.hasAlphaChannel() ? "PNG" : "BMP") ||
        pathFor(source, fit, target) != path || !file.commit()) return {};
    return path;
}
}
