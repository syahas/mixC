#include "mlt_runtime.h"
#include "timeline_model.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QStandardPaths>
#include <QUuid>
#include <windows.h>

namespace {

QString shotcutDirectory()
{
    const QString configured = qEnvironmentVariable("SHOTCUT_PATH");
    const QString bundled = QDir(QCoreApplication::applicationDirPath()).filePath("Shotcut");
    for (const QString &path : {configured, bundled}) {
        if (!path.isEmpty() && QFileInfo(QDir(path).filePath("melt.exe")).isFile()) {
            return QDir(path).absolutePath();
        }
    }
    return {};
}

} // namespace

std::optional<QList<MeltRange>> meltRangesForTimeline(const Timeline &timeline, double fps)
{
    QList<MeltRange> ranges;
    const auto &clips = timeline.clips;
    if (clips.isEmpty() || (clips.size() == 1 && clips.first().in == 0
                           && clips.first().out == timeline.sourceDuration)) {
        return ranges;
    }
    if (!(fps > 0.0)) {
        return std::nullopt;
    }

    // Timeline out points are exclusive. MLT expects an inclusive last frame.
    for (const auto &clip : clips) {
        const qint64 first = qRound64(clip.in * fps / ticksPerSecond);
        const qint64 last = qRound64(clip.out * fps / ticksPerSecond) - 1;
        ranges.append(MeltRange{first, qMax(first, last)});
    }
    return ranges;
}

MeltJob::MeltJob(QObject *parent)
    : QObject(parent)
{
    m_timeout.setSingleShot(true);
    connect(&m_timeout, &QTimer::timeout, this, [this] {
        m_timedOut = true;
        m_process.kill();
    });
    connect(&m_process, &QProcess::started, this, &MeltJob::started);
    connect(&m_process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) {
            finish(m_process.errorString());
        }
    });
    connect(&m_process, &QProcess::finished, this, [this](int code, QProcess::ExitStatus status) {
        QString error;
        if (m_timedOut) {
            error = "The export exceeded its two-hour time limit.";
        } else if (!m_canceled && (status != QProcess::NormalExit || code != 0)) {
            error = QString("%1 exited with code %2.").arg(m_mixing ? "FFmpeg" : "melt").arg(code);
        } else if (!m_canceled && m_staging) {
            const QString path = m_staging->filePath(m_mixing ? "mixed.mp4" : "export.mp4");
            const QString nativePath = QDir::toNativeSeparators(path);
            const QString nativeOutput = QDir::toNativeSeparators(m_output);
            if (QFileInfo(path).size() == 0) {
                error = QString("%1 did not produce an MP4 file.").arg(m_mixing ? "FFmpeg" : "melt");
            } else if (!m_mixing && !m_music.isEmpty()) {
                // Mix after rendering the edited video. The original audio determines the output length.
                m_mixing = true;
                m_process.setStandardOutputFile(m_logPath, QIODevice::Append);
                m_process.start(m_mixProgram, {
                    "-nostdin", "-hide_banner", "-loglevel", "error", "-y", "-i", path, "-i", m_music,
                    "-filter_complex", "[1:a:0]volume=0.35[bed];[0:a:0][bed]amix=inputs=2:duration=first:normalize=0,"
                                       "alimiter=limit=0.95:level=0:latency=1[mixed]",
                    "-map", "0:v:0", "-map", "[mixed]", "-c:v", "copy", "-c:a", "aac",
                    "-movflags", "+faststart", m_staging->filePath("mixed.mp4")
                });
                return;
            } else if (!MoveFileExW(reinterpret_cast<LPCWSTR>(nativePath.utf16()),
                                    reinterpret_cast<LPCWSTR>(nativeOutput.utf16()),
                                    MOVEFILE_REPLACE_EXISTING)) {
                error = QString("Could not save the exported MP4 (Windows error %1).").arg(GetLastError());
            }
        }
        finish(error);
    });
}

MeltJob::~MeltJob()
{
    disconnect(&m_process, nullptr, this, nullptr);
    if (m_process.state() != QProcess::NotRunning) {
        m_process.kill();
        m_process.waitForFinished(1000);
    }
}

QString MeltJob::runtimeError()
{
    if (!shotcutDirectory().isEmpty()) {
        return {};
    }
    return "Set SHOTCUT_PATH to the directory containing melt.exe, or put Shotcut/melt.exe beside the app.";
}

bool MeltJob::isRunning() const
{
    return m_active;
}

void MeltJob::start(const QString &source, const QString &output, const QList<MeltRange> &ranges, const QString &music)
{
    if (m_active) {
        return;
    }
    m_active = true;
    m_canceled = false;
    m_timedOut = false;
    m_logPath.clear();
    m_output = output;
    m_music = music;
    m_mixing = false;

    const QString shotcut = shotcutDirectory();
    if (shotcut.isEmpty()) {
        finish(runtimeError());
        return;
    }

    m_mixProgram = QDir(shotcut).filePath("ffmpeg.exe");
    if (!m_music.isEmpty() && !QFileInfo(m_mixProgram).isFile()) {
        finish("Music export requires ffmpeg.exe in the Shotcut directory.");
        return;
    }

    const QString logDirectory = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation)
                                 + "/logs";
    QDir().mkpath(logDirectory);
    m_logPath = QDir(logDirectory).filePath(
        "melt-" + QUuid::createUuid().toString(QUuid::WithoutBraces) + ".log");

    const QString input = QFileInfo(source).absoluteFilePath();
    QStringList args;
    if (ranges.isEmpty()) {
        args << input;
    }
    for (const auto &range : ranges) {
        args << input << QString("in=%1").arg(range.first) << QString("out=%1").arg(range.last);
    }
    if (!output.isEmpty()) {
        m_staging = std::make_unique<QTemporaryDir>(
            QFileInfo(output).absoluteDir().filePath(".motion-timeline-XXXXXX"));
        if (!m_staging->isValid()) {
            finish("Could not create a temporary export directory: " + m_staging->errorString());
            return;
        }

        args << "-consumer" << ("avformat:" + m_staging->filePath("export.mp4"))
             << "vcodec=libx264" << "acodec=aac" << "f=mp4";
        m_timeout.start(2 * 60 * 60 * 1000);
    }

    QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
    environment.insert("PATH", shotcut + ";" + environment.value("PATH"));
    environment.remove("MLT_PROFILE");
    environment.insert("MLT_DATA", QDir(shotcut).filePath("share/mlt"));
    m_process.setProcessEnvironment(environment);
    m_process.setWorkingDirectory(shotcut);
    m_process.setProcessChannelMode(QProcess::MergedChannels);
    m_process.setStandardOutputFile(m_logPath);
    m_process.setStandardInputFile(QProcess::nullDevice());
    m_process.start(QDir(shotcut).filePath("melt.exe"), args << "-silent");
}

void MeltJob::cancel()
{
    if (m_active) {
        m_canceled = true;
        m_process.kill();
    }
}

void MeltJob::finish(const QString &error)
{
    m_timeout.stop();
    m_active = false;
    m_staging.reset();
    QString message = error;
    if (message.isEmpty() || m_canceled) {
        QFile::remove(m_logPath);
    } else if (!m_logPath.isEmpty()) {
        QFile log(m_logPath);
        if (log.open(QIODevice::ReadOnly) && log.seek(qMax<qint64>(0, log.size() - 2048))) {
            message += "\n\n" + QString::fromUtf8(log.read(2048)).trimmed();
        }
        message += "\n\nFull log: " + m_logPath;
    }
    emit completed(message, m_canceled);
}
