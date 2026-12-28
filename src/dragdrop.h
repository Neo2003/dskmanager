#pragma once
#include <QStringList>
#include <QFileInfo>
#include <QMimeData>
#include <QUrl>

// Returns local .dsk files from a drag & drop payload.
inline QStringList dskUrlsFromMime(const QMimeData *mime)
{
    QStringList files;
    if (!mime || !mime->hasUrls()) return files;
    for (const QUrl &url : mime->urls()) {
        if (!url.isLocalFile()) continue;
        QString path = url.toLocalFile();
        if (path.toLower().endsWith(".dsk") && QFileInfo(path).isFile())
            files << path;
    }
    return files;
}
