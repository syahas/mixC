#pragma once

#include "timeline_model.h"
#include <QString>

struct Project {
    QString source;
    QString music;
    Timeline timeline;
};

namespace ProjectFile {
QString save(const QString &path, const Project &project);
QString load(const QString &path, Project &project);
}
