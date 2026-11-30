#include "asset_catalog.h"

#include <QFileInfo>
#include <QSet>
#include <QSettings>

namespace {
const QStringList videoPatterns{
    "*.mp4", "*.mov", "*.mkv", "*.avi", "*.webm", "*.m4v", "*.mts", "*.m2ts", "*.mxf"
};
}

AssetCatalog::AssetCatalog()
    : m_paths(QSettings().value("assets/paths").toStringList())
{
}

QString AssetCatalog::videoFilter()
{
    return "Video files (" + videoPatterns.join(' ') + ")";
}

AssetImportResult AssetCatalog::import(const QStringList &paths)
{
    AssetImportResult result;
    QSet<QString> existing;
    for (const auto &path : m_paths) {
        existing.insert(path.toCaseFolded());
    }
    for (const auto &path : paths) {
        const QFileInfo file(path);
        const auto canonical = file.canonicalFilePath();
        if (canonical.isEmpty() || !file.isFile() || !file.isReadable()
            || !videoPatterns.contains("*." + file.suffix().toLower())) {
            ++result.rejected;
            continue;
        }
        if (result.first.isEmpty()) {
            result.first = canonical;
        }
        const auto key = canonical.toCaseFolded();
        if (existing.contains(key)) {
            ++result.duplicates;
            continue;
        }
        existing.insert(key);
        result.added.append(canonical);
    }
    if (!result.added.isEmpty()) {
        m_paths.append(result.added);
        QSettings().setValue("assets/paths", m_paths);
    }
    return result;
}
