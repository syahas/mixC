#include "project_file.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <limits>

QString ProjectFile::save(const QString &path, const Project &projectState)
{
    const auto directory = QFileInfo(path).absoluteDir();
    QJsonArray clips;
    for (const auto &clip : projectState.timeline.clips) {
        clips.append(QJsonObject{{"in", clip.in}, {"out", clip.out}, {"track", clip.track + 1}});
    }
    const QJsonObject project{
        {"format", "motion-timeline-workbench"},
        {"version", 1},
        {"timebase", ticksPerSecond},
        {"source", directory.relativeFilePath(projectState.source)},
        {"sourceDuration", projectState.timeline.sourceDuration},
        {"music", projectState.music.isEmpty() ? QString() : directory.relativeFilePath(projectState.music)},
        {"videoTracks", projectState.timeline.trackCount},
        {"playhead", projectState.timeline.playhead},
        {"clips", clips}
    };
    const auto bytes = QJsonDocument(project).toJson();
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size() || !file.commit()) {
        return file.errorString();
    }

    return {};
}

QString ProjectFile::load(const QString &path, Project &projectState)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly) || file.size() > 16 * 1024 * 1024) {
        return "Could not read the project file, or it exceeds 16 MB.";
    }
    const auto project = QJsonDocument::fromJson(file.readAll()).object();
    const int tracks = project.value("videoTracks").toInt();
    const qint64 duration = project.value("sourceDuration").toInteger();
    const qint64 playhead = project.value("playhead").toInteger(-1);
    if (project.value("format").toString() != "motion-timeline-workbench"
        || project.value("version").toInt() != 1 || project.value("timebase").toInt() != ticksPerSecond
        || tracks < 1 || tracks > maxVideoTracks || duration <= 0
        || duration > qint64(std::numeric_limits<int>::max()) * ticksPerMillisecond
        || playhead < 0 || !project.value("source").isString() || !project.value("music").isString()) {
        return "Unsupported or invalid project file.";
    }

    QList<ClipRange> clips;
    qint64 total = 0;
    for (const auto &entry : project.value("clips").toArray()) {
        const auto values = entry.toObject();
        const qint64 in = values.value("in").toInteger(-1);
        const qint64 out = values.value("out").toInteger(-1);
        const int track = values.value("track").toInt();
        if (in < 0 || out <= in || out > duration || track < 1 || track > tracks) {
            return "The project contains an invalid clip range.";
        }
        clips.append({in, out, track - 1});
        total += out - in;
    }
    if (clips.isEmpty() || playhead > total) {
        return "The project has no clips or its playhead is outside the timeline.";
    }

    const auto directory = QFileInfo(path).absoluteDir();
    const auto source = QDir::cleanPath(directory.absoluteFilePath(project.value("source").toString()));
    const auto musicReference = project.value("music").toString();
    const auto music = musicReference.isEmpty() ? QString() : QDir::cleanPath(directory.absoluteFilePath(musicReference));
    for (const auto &media : {source, music}) {
        if (!media.isEmpty() && (!QFileInfo(media).isFile() || !QFileInfo(media).isReadable())) {
            return "Project media could not be opened:\n" + media;
        }
    }
    projectState = {source, music, {duration, clips, tracks, playhead}};
    return {};
}
