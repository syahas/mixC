#pragma once

#include <QList>
#include <QProcess>
#include <QTemporaryDir>
#include <QTimer>
#include <memory>
#include <optional>

struct MeltRange {
    qint64 first;
    qint64 last;
};

struct Timeline;
std::optional<QList<MeltRange>> meltRangesForTimeline(const Timeline &timeline, double fps);

class MeltJob : public QObject
{
    Q_OBJECT

public:
    explicit MeltJob(QObject *parent = nullptr);
    ~MeltJob() override;

    static QString runtimeError();
    bool isRunning() const;
    void start(const QString &source, const QString &output = {}, const QList<MeltRange> &ranges = {},
               const QString &music = {});
    void cancel();

signals:
    void started();
    void completed(const QString &error, bool canceled);

private:
    void finish(const QString &error);

    QProcess m_process;
    QTimer m_timeout;
    QString m_logPath;
    QString m_output;
    QString m_music;
    QString m_mixProgram;
    bool m_mixing = false;
    std::unique_ptr<QTemporaryDir> m_staging;
    bool m_active = false;
    bool m_canceled = false;
    bool m_timedOut = false;
};
