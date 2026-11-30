#include "timeline_model.h"

#include <QtMath>

namespace {
qint64 minimumClipLength(double fps)
{
    return fps > 0 ? qRound64(ticksPerSecond / fps) : ticksPerMillisecond;
}
}

qint64 Timeline::clipStart(int index) const
{
    qint64 result = 0;
    for (int i = 0; i < index; ++i) {
        result += clips[i].length();
    }
    return result;
}

qint64 Timeline::duration() const
{
    return clipStart(clips.size());
}

int Timeline::clipAt(qint64 tick) const
{
    qint64 end = 0;
    for (int index = 0; index < clips.size(); ++index) {
        end += clips[index].length();
        if (tick < end) {
            return index;
        }
    }
    return clips.size() - 1;
}

qint64 Timeline::sourceTick(int index, qint64 tick) const
{
    return clips[index].in + tick - clipStart(index);
}

std::optional<QList<ClipRange>> Timeline::moveClip(int from, int boundary, int track) const
{
    if (from < 0 || from >= clips.size() || boundary < 0 || boundary > clips.size()
        || track < 0 || track >= trackCount) {
        return std::nullopt;
    }
    // The insertion boundary is measured before removing the clip.
    const int to = boundary > from ? boundary - 1 : boundary;
    if (from == to && clips[from].track == track) {
        return std::nullopt;
    }
    auto edited = clips;
    edited[from].track = track;
    edited.move(from, to);
    return edited;
}

std::optional<QList<ClipRange>> Timeline::trimClip(int index, bool setIn, qint64 tick, double fps) const
{
    if (index < 0 || index >= clips.size()) {
        return std::nullopt;
    }
    const auto &clip = clips[index];
    const qint64 minimum = minimumClipLength(fps);
    if (clip.length() <= minimum) {
        return std::nullopt;
    }
    const qint64 bounded = setIn ? qBound(qint64(0), tick, clip.out - minimum)
                                 : qBound(clip.in + minimum, tick, sourceDuration);
    if (bounded == (setIn ? clip.in : clip.out)) {
        return std::nullopt;
    }
    auto edited = clips;
    (setIn ? edited[index].in : edited[index].out) = bounded;
    return edited;
}

std::optional<QList<ClipRange>> Timeline::splitClip(qint64 tick, double fps) const
{
    const int index = clipAt(tick);
    if (index < 0) {
        return std::nullopt;
    }
    const auto clip = clips[index];
    const qint64 raw = sourceTick(index, tick);
    const qint64 cut = fps > 0 ? qRound64(qRound64(raw * fps / ticksPerSecond) * ticksPerSecond / fps) : raw;
    const qint64 minimum = minimumClipLength(fps);
    if (cut - clip.in < minimum || clip.out - cut < minimum) {
        return std::nullopt;
    }
    auto edited = clips;
    edited[index].out = cut;
    edited.insert(index + 1, ClipRange{cut, clip.out, clip.track});
    return edited;
}
