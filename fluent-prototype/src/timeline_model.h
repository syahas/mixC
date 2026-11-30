#pragma once

#include <QList>
#include <QtTypes>
#include <optional>

inline constexpr qint64 ticksPerSecond = 90000;
inline constexpr qint64 ticksPerMillisecond = ticksPerSecond / 1000;
inline constexpr int maxVideoTracks = 512;

struct ClipRange {
    qint64 in = 0;
    qint64 out = 0;
    int track = 0;

    qint64 length() const { return out - in; }
};

struct Timeline {
    qint64 sourceDuration = 0;
    QList<ClipRange> clips;
    int trackCount = 1;
    qint64 playhead = 0;

    qint64 clipStart(int index) const;
    qint64 duration() const;
    int clipAt(qint64 tick) const;
    qint64 sourceTick(int index, qint64 tick) const;

    std::optional<QList<ClipRange>> moveClip(int from, int boundary, int track) const;
    std::optional<QList<ClipRange>> trimClip(int index, bool setIn, qint64 sourceTick, double fps) const;
    std::optional<QList<ClipRange>> splitClip(qint64 tick, double fps) const;
};
