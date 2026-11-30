#pragma once

#include <QStringList>

struct AssetImportResult {
    QStringList added;
    QString first;
    int duplicates = 0;
    int rejected = 0;
};

class AssetCatalog
{
public:
    AssetCatalog();

    static QString videoFilter();
    const QStringList &paths() const { return m_paths; }
    AssetImportResult import(const QStringList &paths);

private:
    QStringList m_paths;
};
