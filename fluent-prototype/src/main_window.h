#pragma once

#include "mlt_runtime.h"
#include "project_file.h"
#include "asset_catalog.h"

#include <QMainWindow>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QUndoStack>

class QAction;
class QCloseEvent;
class QDockWidget;
class QDragEnterEvent;
class QDropEvent;
class QLabel;
class QListWidget;
class QMediaPlayer;
class QMenu;
class QProgressBar;
class TimelineLane;
class QPushButton;

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);

protected:
    bool nativeEvent(const QByteArray &eventType, void *message, qintptr *result) override;
    void changeEvent(QEvent *event) override;
    bool eventFilter(QObject *watched, QEvent *event) override;
    void closeEvent(QCloseEvent *event) override;
    void dragEnterEvent(QDragEnterEvent *event) override;
    void dropEvent(QDropEvent *event) override;

private:
    QDockWidget *createPanel(const QString &title, const QString &id, QWidget *content);
    void showWorkspace(bool workflow);
    void scheduleLayoutSave();
    void saveWorkspaceLayout();
    bool confirmProjectReplacement();
    bool saveProject(bool saveAs);
    void openProject();
    void restoreProjectPosition();
    void markProjectChanged();
    void chooseMedia(bool openFirst);
    void importAssets(const QStringList &paths, bool openFirst);
    void addAssetRow(const QString &path);
    void loadMedia(const QString &path);
    void exportMedia();
    void editTrim(bool setIn, qint64 tick);
    void trimClip(int index, bool setIn, qint64 sourceTick);
    void splitClip();
    void playPreview();
    void seekTimeline(qint64 tick, bool keepPlaying = false);
    void seekSourceAtPlayhead();
    void scrubTimeline(qint64 tick, bool finished);
    void updateTimelineCursor();
    void applyClips(const QString &label, const QList<ClipRange> &clips);
    void refreshTimeline();
    void chooseMusic();
    void syncMusic(bool seek);
    void updateActions();


    Project m_project;
    AssetCatalog m_assetCatalog;
    QString m_projectPath;
    bool m_projectDirty = false;
    bool m_loadedProjectTimeline = false;
    bool m_restoreProjectPosition = false;
    QAction *m_openProjectAction = nullptr;
    QAction *m_saveProjectAction = nullptr;
    QAction *m_saveProjectAsAction = nullptr;
    QAction *m_importMediaAction = nullptr;
    QAction *m_exportMediaAction = nullptr;
    QAction *m_splitAction = nullptr;
    int m_activeClip = -1;
    QPushButton *m_addTrack = nullptr;
    QPushButton *m_split = nullptr;
    QUndoStack m_history;
    TimelineLane *m_lane = nullptr;
    QLabel *m_timeLabel = nullptr;
    QPushButton *m_markIn = nullptr;
    QPushButton *m_markOut = nullptr;
    QTimer m_scrubSeekTimer;
    QTimer m_layoutSaveTimer;
    bool m_layoutAutosaveReady = false;
    QMenu *m_panelsMenu = nullptr;
    QMenu *m_editMenu = nullptr;
    QPushButton *m_editWorkspaceButton = nullptr;
    QPushButton *m_workflowWorkspaceButton = nullptr;
    QWidget *m_workflowPage = nullptr;
    QByteArray m_editDockState;
    bool m_workflowActive = false;
    QDockWidget *m_previewDock = nullptr;
    QListWidget *m_assets = nullptr;
    QPushButton *m_importAssetsButton = nullptr;
    QLabel *m_assetStatus = nullptr;
    QMediaPlayer *m_player = nullptr;
    QMediaPlayer *m_musicPlayer = nullptr;
    QPushButton *m_addMusicButton = nullptr;
    QPushButton *m_removeMusicButton = nullptr;
    MeltJob m_export;
    QLabel *m_windowTitle = nullptr;
    QPushButton *m_maximizeButton = nullptr;
    QLabel *m_sourceLabel = nullptr;
    QLabel *m_statusLabel = nullptr;
    QProgressBar *m_progressBar = nullptr;
    QPushButton *m_openButton = nullptr;
    QPushButton *m_previewButton = nullptr;
    QPushButton *m_playPauseButton = nullptr;
    QPushButton *m_skipForwardButton = nullptr;
    QPushButton *m_stopPreviewButton = nullptr;
    QPushButton *m_exportButton = nullptr;
    QPushButton *m_cancelButton = nullptr;
};


