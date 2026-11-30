#include "main_window.h"

#include "mlt_runtime.h"
#include "Widgets/Button.h"
#include "Common/Icon.h"
#include "QFluentWidgets.h"

#include <QAudioOutput>
#include <QCloseEvent>
#include <QDockWidget>
#include <QDir>
#include <QStandardPaths>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QFileDialog>
#include <QEvent>
#include <qt_windows.h>
#include <windowsx.h>
#include <QMediaPlayer>
#include <QMediaMetaData>
#include <QUndoCommand>
#include <functional>
#include <limits>
#include <QSettings>
#include <QScrollArea>
#include <QTimer>
#include <QUrl>
#include <QPainter>
#include <QMouseEvent>
#include <QMenu>
#include <QToolButton>
#include <QStyle>
#include <QToolBar>
#include <QGraphicsView>
#include <QGraphicsScene>
#include <QGraphicsRectItem>
#include <QPainterPath>
#include <cmath>
#include <QVideoFrame>
#include <QVideoSink>

namespace {

// 预览面和停靠面板分开。视频帧在这里按原比例缩放并居中绘制。
class PreviewSurface : public QWidget
{
public:
    using QWidget::QWidget;

    void setFrame(const QVideoFrame &frame)
    {
        m_image = frame.toImage();
        update();
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter painter(this);
        painter.fillRect(rect(), Qt::black);
        if (!m_image.isNull()) {
            const QSize fitted = m_image.size().scaled(size(), Qt::KeepAspectRatio);
            const QPoint origin((width() - fitted.width()) / 2, (height() - fitted.height()) / 2);
            painter.setRenderHint(QPainter::SmoothPixmapTransform);
            painter.drawImage(QRect(origin, fitted), m_image);
        }
    }

private:
    QImage m_image;
};

} // namespace
#include <QFileInfo>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QMimeData>
#include <QProgressBar>
#include <QPushButton>
#include <QVBoxLayout>

namespace {

class WorkflowNode : public QGraphicsRectItem
{
public:
    explicit WorkflowNode(const QString &title, const QString &detail)
        : QGraphicsRectItem(0, 0, 170, 82)
    {
        setBrush(Qt::white);
        setPen(QPen(QColor("#cbd9df")));
        setFlags(ItemIsMovable | ItemIsSelectable | ItemSendsGeometryChanges);
        setZValue(1);
        auto *heading = new QGraphicsSimpleTextItem(title, this);
        QFont font = heading->font();
        font.setBold(true);
        font.setPointSize(11);
        heading->setFont(font);
        heading->setBrush(QColor("#152b37"));
        heading->setPos(14, 17);
        auto *description = new QGraphicsSimpleTextItem(detail, this);
        description->setBrush(QColor("#576c78"));
        description->setPos(14, 47);
        for (int x : {-4, 166}) {
            auto *port = new QGraphicsEllipseItem(x, 37, 8, 8, this);
            port->setPen(Qt::NoPen);
            port->setBrush(QColor("#007c79"));
        }
    }

    std::function<void()> moved;

protected:
    QVariant itemChange(GraphicsItemChange change, const QVariant &value) override
    {
        if (change == ItemPositionHasChanged && moved) {
            moved();
        }
        return QGraphicsRectItem::itemChange(change, value);
    }
};

QWidget *makeWorkflowPage(QWidget *parent)
{
    auto *page = new QWidget(parent);
    page->setObjectName("assetWorkflowPage");
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(24, 22, 24, 24);
    auto *title = new QLabel(QStringLiteral("资产工作流"), page);
    title->setStyleSheet("font-size: 24px; font-weight: 600; color: #152b37;");
    layout->addWidget(title);
    auto *view = new QGraphicsView(page);
    view->setObjectName("workflowCanvas");
    view->setRenderHint(QPainter::Antialiasing);
    view->setDragMode(QGraphicsView::ScrollHandDrag);
    view->setFrameShape(QFrame::NoFrame);
    auto *scene = new QGraphicsScene(view);
    view->setScene(scene);
    scene->setSceneRect(0, 0, 860, 390);
    QPixmap grid(18, 18);
    grid.fill(QColor("#eef3f6"));
    QPainter dots(&grid);
    dots.setPen(QColor("#c9d5de"));
    dots.drawPoint(9, 9);
    dots.end();
    scene->setBackgroundBrush(QBrush(grid));

    QList<WorkflowNode *> nodes{
        new WorkflowNode(QStringLiteral("导入素材"), QStringLiteral("读取资产列表")),
        new WorkflowNode(QStringLiteral("理解片段"), QStringLiteral("摘要与时间码")),
        new WorkflowNode(QStringLiteral("匹配语境"), QStringLiteral("筛选候选片段")),
        new WorkflowNode(QStringLiteral("人工审核"), QStringLiteral("确认后交给剪辑"))
    };
    QList<QGraphicsPathItem *> edges;
    for (int index = 0; index < nodes.size(); ++index) {
        scene->addItem(nodes[index]);
        nodes[index]->setPos(28 + 207 * index, index % 2 ? 176 : 138);
        if (index > 0) {
            edges.append(scene->addPath(QPainterPath(), QPen(QColor("#008981"), 2)));
        }
    }
    const auto connectNodes = [nodes, edges] {
        for (int index = 0; index < edges.size(); ++index) {
            const QPointF from = nodes[index]->scenePos() + QPointF(170, 41);
            const QPointF to = nodes[index + 1]->scenePos() + QPointF(0, 41);
            const qreal bend = qMax(20.0, qAbs(to.x() - from.x()) / 2);
            QPainterPath path(from);
            path.cubicTo(from + QPointF(bend, 0), to - QPointF(bend, 0), to);
            edges[index]->setPath(path);
        }
    };
    for (auto *node : nodes) {
        node->moved = connectNodes;
    }
    connectNodes();
    layout->addWidget(view, 1);
    return page;
}

QString workspaceLayoutFile()
{
    return QDir(QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation))
        .filePath("workspace-layout.ini");
}

QStringList localDropPaths(const QMimeData *mime)
{
    QStringList paths;
    for (const auto &url : mime->urls()) {
        if (url.isLocalFile()) {
            paths.append(url.toLocalFile());
        }
    }
    return paths;
}

// 浮动的素材面板也能直接接收从文件管理器拖入的素材。
class AssetList : public QListWidget
{
public:
    explicit AssetList(QWidget *parent) : QListWidget(parent)
    {
        setAcceptDrops(true);
        setDragDropMode(QAbstractItemView::DropOnly);
        setDropIndicatorShown(false);
    }

    std::function<void(const QStringList &)> import;

protected:
    void dragEnterEvent(QDragEnterEvent *event) override
    {
        dragMoveEvent(event);
    }

    void dragMoveEvent(QDragMoveEvent *event) override
    {
        if (!localDropPaths(event->mimeData()).isEmpty()) {
            event->setDropAction(Qt::CopyAction);
            event->accept();
        }
    }

    void dropEvent(QDropEvent *event) override
    {
        const auto paths = localDropPaths(event->mimeData());
        if (!paths.isEmpty()) {
            import(paths);
            event->setDropAction(Qt::CopyAction);
            event->accept();
        }
    }
};

QString timeLabel(qint64 ticks)
{
    const qint64 ms = ticks / ticksPerMillisecond;
    return QString("%1:%2.%3").arg(ms / 60000).arg(ms / 1000 % 60, 2, 10, QLatin1Char('0'))
        .arg(ms % 1000, 3, 10, QLatin1Char('0'));
}

// 编辑命令保存应用和撤销操作，供裁剪、切开、换轨和添加轨道共用。
class TrimCommand : public QUndoCommand
{
public:
    TrimCommand(const QString &label, std::function<void()> apply, std::function<void()> revert)
        : QUndoCommand(label), m_apply(std::move(apply)), m_revert(std::move(revert)) {}

    void redo() override { m_apply(); }
    void undo() override { m_revert(); }

private:
    std::function<void()> m_apply;
    std::function<void()> m_revert;
};

} // namespace

// 时间线视图绘制标尺、轨道和片段，并通过回调请求主窗口修改编辑数据。
class TimelineLane : public QWidget
{
public:
    explicit TimelineLane(QWidget *parent) : QWidget(parent)
    {
        setFixedHeight(rulerHeight + 2 * trackHeight);
        setMinimumWidth(250);
        setMouseTracking(true);
        setAccessibleName("Video timeline");
    }

    void setRange(qint64 duration, const QList<ClipRange> &clips, qint64 playhead, const QString &name, int tracks,
                  const QString &musicName, qint64 musicLength)
    {
        m_duration = duration;
        m_clips = clips;
        m_playhead = playhead;
        m_name = name;
        m_musicName = musicName;
        m_musicLength = musicLength;
        if (m_tracks != tracks) {
            m_tracks = tracks;
            setFixedHeight(rulerHeight + trackHeight * (m_tracks + 1));
        }
        update();
    }

    void setPlayhead(qint64 tick)
    {
        if (tick == m_playhead || m_duration <= 0) {
            return;
        }
        const int before = xFor(m_playhead);
        m_playhead = tick;
        const int after = xFor(m_playhead);
        update(QRect(before - 5, 0, 11, height()));
        update(QRect(after - 5, 0, 11, height()));
    }

    std::function<void(qint64, bool)> seek;
    std::function<void(int, bool, qint64)> trim;
    std::function<void(int, int, int)> moveClip;

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter painter(this);
        painter.fillRect(rect(), QColor("#131a23"));
        painter.fillRect(0, 0, width(), rulerHeight, QColor("#202a36"));
        for (int track = 0; track <= m_tracks; ++track) {
            const int top = trackTop(track);
            painter.fillRect(0, top, gutter, trackHeight, QColor("#263341"));
            painter.fillRect(gutter, top, width() - gutter, trackHeight,
                             QColor(track % 2 ? "#202c39" : "#19232e"));
            painter.setPen(QColor("#d7e2ed"));
            painter.drawText(QRect(12, top, gutter - 16, trackHeight),
                             Qt::AlignVCenter, track == m_tracks ? QString("A1  Music")
                                                                  : QString("V%1  Video").arg(track + 1));
            painter.setPen(QColor("#344353"));
            painter.drawLine(0, top + trackHeight - 1, width(), top + trackHeight - 1);
        }
        if (m_duration <= 0) {
            painter.setPen(QColor("#d7e2ed"));
            painter.drawText(QRect(gutter + 12, rulerHeight, width() - gutter - 12, height() - rulerHeight),
                             Qt::AlignVCenter, "Drop a video to start");
            return;
        }

        // 按约 92 像素的目标间距选择刻度，窗口宽度变化时重新计算。
        const double desiredStep = double(m_duration) / availableWidth() * 92;
        const qint64 steps[] = {9000, 18000, 45000, 90000, 180000, 450000, 900000,
                                1800000, 5400000, 10800000, 27000000, 54000000};
        qint64 step = steps[0];
        for (auto candidate : steps) {
            step = candidate;
            if (step >= desiredStep) {
                break;
            }
        }
        if (step < desiredStep) {
            step = qint64(std::ceil(desiredStep / step)) * step;
        }
        for (qint64 tick = 0; tick <= m_duration; tick += step) {
            const int x = xFor(tick);
            painter.setPen(QColor("#8193a6"));
            painter.drawLine(x, rulerHeight - 8, x, rulerHeight);
            if (x < width() - 55) {
                painter.drawText(x + 4, 15, timeLabel(tick));
            }
            painter.setPen(QColor("#2d3b49"));
            painter.drawLine(x, rulerHeight + 1, x, height());
        }

        qint64 start = 0;
        for (int index = 0; index < m_clips.size(); ++index) {
            const qint64 end = start + m_clips[index].length();
            const QRect clip(xFor(start), trackTop(m_clips[index].track) + 8, qMax(1, xFor(end) - xFor(start)), clipHeight);
            painter.fillRect(clip, QColor(index == m_index && m_drag == Drag::Move ? "#27504e" : "#34716e"));
            painter.setPen(QColor("#97d2c5"));
            painter.drawRect(clip.adjusted(0, 0, -1, -1));
            if (clip.width() > 23) {
                painter.setPen(QColor("#f2f9f7"));
                painter.drawText(clip.adjusted(9, 0, -9, 0), Qt::AlignVCenter,
                                 painter.fontMetrics().elidedText(m_name, Qt::ElideMiddle, clip.width() - 18));
            }
            start = end;
        }
        if (m_drag == Drag::Move && m_moved) {
            qint64 boundary = 0;
            for (int index = 0; index < m_target; ++index) {
                boundary += m_clips[index].length();
            }
            painter.setPen(QPen(QColor("#e6faf5"), 3));
            const int top = trackTop(m_targetTrack);
            painter.drawLine(xFor(boundary), top + 5, xFor(boundary), top + trackHeight - 5);
        } else if ((m_drag == Drag::In || m_drag == Drag::Out) && m_moved) {
            painter.setPen(QPen(QColor("#e6faf5"), 2));
            const int top = trackTop(m_clips[m_index].track);
            painter.drawLine(int(m_mouseX), top + 5, int(m_mouseX), top + trackHeight - 5);
        }

        if (m_musicLength > 0) {
            const int left = xFor(0);
            const int right = xFor(qMin(m_musicLength, m_duration));
            const QRect music(left, trackTop(m_tracks) + 8, qMax(1, right - left), clipHeight);
            painter.fillRect(music, QColor("#625287"));
            painter.setPen(QColor("#c4b6ed"));
            painter.drawRect(music.adjusted(0, 0, -1, -1));
            if (music.width() > 22) {
                painter.setPen(QColor("#f5efff"));
                painter.drawText(music.adjusted(9, 0, -9, 0), Qt::AlignVCenter,
                                 painter.fontMetrics().elidedText(m_musicName, Qt::ElideMiddle, music.width() - 18));
            }
        }

        const int cursorX = xFor(m_playhead);
        painter.fillRect(cursorX - 4, 0, 9, 8, QColor("#ffb568"));
        painter.setPen(QColor("#ffb568"));
        painter.drawLine(cursorX, 8, cursorX, height());
    }

    void mousePressEvent(QMouseEvent *event) override
    {
        const auto point = event->position();
        if (event->button() != Qt::LeftButton || m_duration <= 0 || point.x() < gutter) {
            return;
        }
        m_drag = Drag::Playhead;
        m_press = point;
        m_moved = false;
        m_index = -1;
        qint64 start = 0;
        if (point.y() >= rulerHeight) {
            for (int index = 0; index < m_clips.size(); ++index) {
                const qint64 end = start + m_clips[index].length();
                const int top = trackTop(m_clips[index].track) + 8;
                if (point.y() >= top && point.y() < top + clipHeight
                    && point.x() >= xFor(start) && point.x() <= xFor(end)) {
                    m_index = index;
                    const double left = point.x() - xFor(start);
                    const double right = xFor(end) - point.x();
                    m_drag = qMin(left, right) <= 7 ? (left < right ? Drag::In : Drag::Out) : Drag::Move;
                    break;
                }
                start = end;
            }
        }
        if (m_drag == Drag::Playhead) {
            seek(tickAt(point.x()), false);
        }
    }

    void mouseMoveEvent(QMouseEvent *event) override
    {
        m_mouseX = event->position().x();
        const auto delta = event->position() - m_press;
        m_moved |= qAbs(delta.x()) >= 4 || qAbs(delta.y()) >= 4;
        if (m_drag == Drag::Playhead) {
            seek(tickAt(m_mouseX), false);
            return;
        } else if (m_drag == Drag::Move) {
            setCursor(Qt::ClosedHandCursor);
            // 纵向位置决定目标轨道，横向位置与各片段中点比较，得到插入边界。
            m_targetTrack = qBound(0, int(event->position().y() - rulerHeight) / trackHeight, m_tracks - 1);
            const qint64 tick = tickAt(m_mouseX);
            qint64 start = 0;
            m_target = 0;
            for (const auto &clip : m_clips) {
                if (tick < start + clip.length() / 2) {
                    break;
                }
                start += clip.length();
                ++m_target;
            }
        } else if (m_drag == Drag::In || m_drag == Drag::Out) {
            setCursor(Qt::SizeHorCursor);
        }
        update();
    }

    void mouseReleaseEvent(QMouseEvent *event) override
    {
        if (event->button() != Qt::LeftButton) {
            return;
        }
        // 拖动中只显示位置提示，松开鼠标时才提交一次编辑，便于单步撤销。
        const auto drag = m_drag;
        m_drag = Drag::None;
        unsetCursor();
        if (drag == Drag::Playhead) {
            seek(tickAt(event->position().x()), true);
            return;
        }
        if (drag == Drag::Move && m_moved) {
            moveClip(m_index, m_target, m_targetTrack);
        } else if ((drag == Drag::In || drag == Drag::Out) && m_moved) {
            const bool setIn = drag == Drag::In;
            const qint64 delta = qRound64((event->position().x() - m_press.x()) * m_duration
                                         / availableWidth() / ticksPerMillisecond) * ticksPerMillisecond;
            trim(m_index, setIn, (setIn ? m_clips[m_index].in : m_clips[m_index].out) + delta);
        } else if (drag == Drag::Move || drag == Drag::In || drag == Drag::Out) {
            seek(tickAt(event->position().x()), true);
        }
        update();
    }

private:
    enum class Drag { None, Playhead, In, Out, Move };
    static constexpr int gutter = 88;
    static constexpr int rulerHeight = 28;
    static constexpr int trackHeight = 64;
    static constexpr int clipHeight = 46;
    int trackTop(int track) const { return rulerHeight + track * trackHeight; }
    int availableWidth() const { return qMax(1, width() - gutter - 10); }

    // 绘制和鼠标命中使用同一比例，左侧留出轨道名称栏。
    int xFor(qint64 tick) const
    {
        return gutter + qRound(availableWidth() * (double(tick) / m_duration));
    }

    qint64 tickAt(double x) const
    {
        const qint64 ms = qRound64(qBound(0.0, (x - gutter) / availableWidth(), 1.0)
                                  * (m_duration / ticksPerMillisecond));
        return ms * ticksPerMillisecond;
    }

    qint64 m_duration = 0;
    QList<ClipRange> m_clips;
    qint64 m_playhead = 0;
    QPointF m_press;
    int m_tracks = 1;
    int m_targetTrack = 0;
    double m_mouseX = 0;
    int m_index = -1;
    int m_target = 0;
    bool m_moved = false;
    QString m_name;
    QString m_musicName;
    qint64 m_musicLength = 0;
    Drag m_drag = Drag::None;
};

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
{
    QFWIns.setThemeColor(QColor("#007c79"));
    setWindowTitle("Motion Timeline Workbench");
    setWindowFlag(Qt::FramelessWindowHint);
    auto *titleBar = new QWidget(this);
    titleBar->setObjectName("windowTitleBar");
    titleBar->setFixedHeight(46);
    titleBar->setAttribute(Qt::WA_StyledBackground);
    titleBar->setStyleSheet(
        "#windowTitleBar { background: #eff4f6; border-bottom: 1px solid #d8e2e7; }"
        "QLabel#workbenchTitle { color: #19333d; font-size: 14px; font-weight: 600; border: none; }"
        "QLabel#workbenchMark { background: #d5ebe8; border: 1px solid #c2ded9; border-radius: 8px; }"
        "QToolButton { color: #324956; background: transparent; border: 1px solid transparent;"
        "border-radius: 6px; padding: 6px 9px; }"
        "QToolButton:hover, QToolButton:pressed { background: #e0eaee; }"
        "QToolButton::menu-indicator { image: none; }"
        "QPushButton { background: transparent; border: 1px solid transparent; border-radius: 6px; }"
        "QPushButton:hover { background: #dfe9ed; }"
        "QPushButton:pressed { background: #d2e0e5; }"
        "QPushButton:focus, QToolButton:focus { border-color: #007c79; }"
        "#closeWindow:hover { background: #f8dfe0; }"
        "#closeWindow:pressed { background: #f3c6c9; }");
    auto *titleLayout = new QHBoxLayout(titleBar);
    titleLayout->setContentsMargins(12, 5, 8, 6);
    titleLayout->setSpacing(4);
    auto *mark = new QLabel(titleBar);
    mark->setObjectName("workbenchMark");
    mark->setFixedSize(28, 28);
    mark->setAlignment(Qt::AlignCenter);
    mark->setPixmap(FluentIcon(FluentIcon::MOVIE).icon().pixmap(16, 16));
    titleLayout->addWidget(mark);
    titleLayout->addSpacing(5);
    m_windowTitle = new QLabel(windowTitle(), titleBar);
    m_windowTitle->setObjectName("workbenchTitle");
    m_windowTitle->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Expanding);
    titleLayout->addWidget(m_windowTitle);
    titleLayout->addSpacing(12);

    auto addTitleMenuButton = [&](const QString &label) {
        auto *button = new QToolButton(titleBar);
        button->setText(label + QStringLiteral("  ▾"));
        button->setAccessibleName(label);
        button->setPopupMode(QToolButton::InstantPopup);
        titleLayout->addWidget(button);
        return button;
    };
    auto *fileButton = addTitleMenuButton(QStringLiteral("文件"));
    auto *fileMenu = new QMenu(fileButton);
    m_openProjectAction = fileMenu->addAction(QStringLiteral("打开项目…"), this, &MainWindow::openProject);
    m_saveProjectAction = fileMenu->addAction(QStringLiteral("保存项目"), this, [this] { saveProject(false); });
    m_saveProjectAsAction = fileMenu->addAction(QStringLiteral("另存为…"), this, [this] { saveProject(true); });
    m_openProjectAction->setObjectName("openProjectAction");
    m_saveProjectAction->setObjectName("saveProjectAction");
    m_saveProjectAsAction->setObjectName("saveProjectAsAction");
    m_openProjectAction->setShortcut(QKeySequence::Open);
    m_saveProjectAction->setShortcut(QKeySequence::Save);
    m_saveProjectAsAction->setShortcut(QKeySequence::SaveAs);
    addActions({m_openProjectAction, m_saveProjectAction, m_saveProjectAsAction});
    fileMenu->addSeparator();
    m_importMediaAction = fileMenu->addAction(QStringLiteral("导入视频…"), this, [this] { chooseMedia(false); });
    m_exportMediaAction = fileMenu->addAction(QStringLiteral("导出 MP4…"), this, &MainWindow::exportMedia);
    fileButton->setMenu(fileMenu);

    auto *editButton = addTitleMenuButton(QStringLiteral("编辑"));
    m_editMenu = new QMenu(editButton);
    auto *undoAction = m_editMenu->addAction(QStringLiteral("撤销"), &m_history, &QUndoStack::undo);
    auto *redoAction = m_editMenu->addAction(QStringLiteral("重做"), &m_history, &QUndoStack::redo);
    undoAction->setEnabled(false);
    redoAction->setEnabled(false);
    connect(&m_history, &QUndoStack::canUndoChanged, undoAction, &QAction::setEnabled);
    connect(&m_history, &QUndoStack::canRedoChanged, redoAction, &QAction::setEnabled);
    m_editMenu->addSeparator();
    m_splitAction = m_editMenu->addAction(QStringLiteral("在播放头处切开"), this, &MainWindow::splitClip);
    editButton->setMenu(m_editMenu);

    auto *viewButton = addTitleMenuButton(QStringLiteral("视图"));
    m_panelsMenu = new QMenu(viewButton);
    m_panelsMenu->addAction(QStringLiteral("剪辑工作区"), this, [this] { showWorkspace(false); });
    m_panelsMenu->addAction(QStringLiteral("资产工作流"), this, [this] { showWorkspace(true); });
    m_panelsMenu->addSeparator();
    viewButton->setMenu(m_panelsMenu);
    titleLayout->addStretch();

    auto addWindowButton = [&](QStyle::StandardPixmap symbol, const QString &label) {
        auto *button = new QPushButton(titleBar);
        button->setIcon(style()->standardIcon(symbol, nullptr, titleBar));
        button->setIconSize(QSize(13, 13));
        button->setFixedSize(35, 31);
        button->setAccessibleName(label);
        button->setToolTip(label);
        titleLayout->addWidget(button);
        return button;
    };
    auto *minimize = addWindowButton(QStyle::SP_TitleBarMinButton, "Minimize");
    m_maximizeButton = addWindowButton(QStyle::SP_TitleBarMaxButton, "Maximize");
    auto *closeButton = addWindowButton(QStyle::SP_TitleBarCloseButton, "Close");
    closeButton->setObjectName("closeWindow");
    connect(minimize, &QPushButton::clicked, this, &QWidget::showMinimized);
    connect(m_maximizeButton, &QPushButton::clicked, this, [this] {
        if (isMaximized()) {
            showNormal();
        } else {
            showMaximized();
        }
    });
    connect(closeButton, &QPushButton::clicked, this, &QWidget::close);
    setMenuWidget(titleBar);

    auto *sidebar = new QToolBar(this);
    sidebar->setObjectName("workspaceSidebar");
    sidebar->setMovable(false);
    sidebar->setFloatable(false);
    sidebar->setAllowedAreas(Qt::LeftToolBarArea);
    sidebar->setStyleSheet("QToolBar#workspaceSidebar { background: #e9f0f4; border: none; }");
    auto *nav = new QWidget(sidebar);
    auto *navLayout = new QVBoxLayout(nav);
    navLayout->setContentsMargins(7, 12, 7, 8);
    navLayout->setSpacing(8);
    m_editWorkspaceButton = new QPushButton(FluentIcon(FluentIcon::CUT).icon(), QStringLiteral("剪辑"), nav);
    m_workflowWorkspaceButton = new QPushButton(FluentIcon(FluentIcon::LAYOUT).icon(), QStringLiteral("工作流"), nav);
    m_editWorkspaceButton->setObjectName("editWorkspaceButton");
    m_workflowWorkspaceButton->setObjectName("workflowWorkspaceButton");
    for (auto *button : {m_editWorkspaceButton, m_workflowWorkspaceButton}) {
        button->setCheckable(true);
        button->setFixedSize(98, 40);
        button->setStyleSheet(
            "QPushButton { color: #324956; background: transparent; border: none; border-radius: 8px;"
            "text-align: left; padding-left: 12px; font-weight: 600; }"
            "QPushButton:hover { background: #dae8ee; }"
            "QPushButton:checked { color: #005e5a; background: #cce8e6; }"
            "QPushButton:focus { border: 1px solid #007c79; }");
        navLayout->addWidget(button);
    }
    m_editWorkspaceButton->setChecked(true);
    navLayout->addStretch();
    sidebar->addWidget(nav);
    addToolBar(Qt::LeftToolBarArea, sidebar);
    m_workflowPage = makeWorkflowPage(this);
    setCentralWidget(m_workflowPage);
    m_workflowPage->hide();
    connect(m_editWorkspaceButton, &QPushButton::clicked, this, [this] { showWorkspace(false); });
    connect(m_workflowWorkspaceButton, &QPushButton::clicked, this, [this] { showWorkspace(true); });
    resize(1120, 760);
    setDockOptions(QMainWindow::AnimatedDocks | QMainWindow::AllowNestedDocks
                   | QMainWindow::AllowTabbedDocks);
    setAcceptDrops(true);

    auto *media = new QWidget(this);
    auto *mediaLayout = new QVBoxLayout(media);
    auto *toolbar = new QHBoxLayout;

    m_openButton = new PushButton("Open media...", new FluentIcon(FluentIcon::FOLDER), media);
    m_previewButton = new PushButton("Play preview", media);
    m_stopPreviewButton = new PushButton("Stop preview", media);
    m_exportButton = new PrimaryPushButton("Export MP4...", new FluentIcon(FluentIcon::SEND), media);
    toolbar->addWidget(m_openButton);
    toolbar->addWidget(m_previewButton);
    toolbar->addWidget(m_stopPreviewButton);
    toolbar->addWidget(m_exportButton);
    m_cancelButton = new PushButton("Cancel export", media);
    toolbar->addWidget(m_cancelButton);
    toolbar->addStretch();
    mediaLayout->addLayout(toolbar);

    m_sourceLabel = new QLabel("No media selected", media);
    m_sourceLabel->setWordWrap(true);
    mediaLayout->addWidget(m_sourceLabel);

    auto *statusLayout = new QHBoxLayout;
    m_statusLabel = new QLabel("Ready", media);
    m_progressBar = new QProgressBar(media);
    m_progressBar->setRange(0, 0);
    m_progressBar->hide();
    statusLayout->addWidget(m_statusLabel, 1);
    statusLayout->addWidget(m_progressBar);
    mediaLayout->addLayout(statusLayout);

    auto *mediaDock = createPanel("Media and export", "mediaDock", media);
    addDockWidget(Qt::TopDockWidgetArea, mediaDock);

    auto *central = new QWidget(this);
    auto *layout = new QVBoxLayout(central);
    auto *timelineControls = new QHBoxLayout;
    m_markIn = new PushButton("Set in", central);
    m_markOut = new PushButton("Set out", central);
    auto *undo = new PushButton("Undo", central);
    auto *redo = new PushButton("Redo", central);
    undo->setShortcut(QKeySequence::Undo);
    redo->setShortcut(QKeySequence::Redo);
    undo->setEnabled(false);
    redo->setEnabled(false);
    m_timeLabel = new QLabel(central);
    timelineControls->addWidget(m_markIn);
    timelineControls->addWidget(m_markOut);
    timelineControls->addWidget(undo);
    timelineControls->addWidget(redo);
    timelineControls->addWidget(m_timeLabel, 1);
    layout->addLayout(timelineControls);
    // 时间线工具栏和标尺放在同一个面板中，停靠或浮动时一起移动。
    auto *timelineToolbar = new QWidget(central);
    timelineToolbar->setObjectName("timelineToolbar");
    timelineToolbar->setFixedHeight(32);
    auto *tools = new QHBoxLayout(timelineToolbar);
    tools->setContentsMargins(0, 0, 0, 0);
    m_split = new PushButton("Split at playhead", new FluentIcon(FluentIcon::CUT), timelineToolbar);
    m_split->setShortcut(QKeySequence("Ctrl+B"));
    tools->addWidget(m_split);
    m_addTrack = new PushButton("+ Video track", timelineToolbar);
    tools->addWidget(m_addTrack);
    m_addMusicButton = new PushButton("Music", new FluentIcon(FluentIcon::MUSIC), timelineToolbar);
    m_removeMusicButton = new PushButton("Remove music", timelineToolbar);
    tools->addWidget(m_addMusicButton);
    tools->addWidget(m_removeMusicButton);
    connect(m_addMusicButton, &QPushButton::clicked, this, &MainWindow::chooseMusic);
    connect(m_removeMusicButton, &QPushButton::clicked, this, [this] {
        m_project.music.clear();
        m_musicPlayer->setSource(QUrl());
        markProjectChanged();
        updateActions();
    });
    connect(m_addTrack, &QPushButton::clicked, this, [this] {
        const auto setCount = [this](int count) {
            m_project.timeline.trackCount = count;
            markProjectChanged();
            updateActions();
        };
        const int before = m_project.timeline.trackCount;
        m_history.push(new TrimCommand("Add video track",
                                       [setCount, before] { setCount(before + 1); },
                                       [setCount, before] { setCount(before); }));
    });
    tools->addStretch();
    connect(m_split, &QPushButton::clicked, this, &MainWindow::splitClip);
    layout->addWidget(timelineToolbar);

    auto *tracks = new QScrollArea(central);
    tracks->setWidgetResizable(true);
    tracks->setFrameShape(QFrame::NoFrame);
    tracks->setMinimumHeight(102);

    tracks->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_lane = new TimelineLane(tracks);
    tracks->setWidget(m_lane);
    layout->addWidget(tracks, 1);
    m_lane->seek = [this](qint64 tick, bool finished) { scrubTimeline(tick, finished); };
    m_scrubSeekTimer.setSingleShot(true);
    m_scrubSeekTimer.setInterval(40);
    connect(&m_scrubSeekTimer, &QTimer::timeout, this, &MainWindow::seekSourceAtPlayhead);
    m_lane->trim = [this](int index, bool setIn, qint64 tick) { trimClip(index, setIn, tick); };
    m_lane->moveClip = [this](int from, int boundary, int track) {
        if (const auto edited = m_project.timeline.moveClip(from, boundary, track)) {
            applyClips("Move clip", *edited);
        }
    };
    connect(m_markIn, &QPushButton::clicked, this, [this] { editTrim(true, m_project.timeline.playhead); });
    connect(m_markOut, &QPushButton::clicked, this, [this] { editTrim(false, m_project.timeline.playhead); });
    connect(undo, &QPushButton::clicked, &m_history, &QUndoStack::undo);
    connect(redo, &QPushButton::clicked, &m_history, &QUndoStack::redo);
    connect(&m_history, &QUndoStack::canUndoChanged, undo, &QPushButton::setEnabled);
    connect(&m_history, &QUndoStack::canRedoChanged, redo, &QPushButton::setEnabled);
    auto *timelineDock = createPanel("Timeline", "timelineDock", central);
    auto *preview = new QWidget(this);
    auto *previewLayout = new QVBoxLayout(preview);
    previewLayout->setContentsMargins(0, 0, 0, 0);
    previewLayout->setSpacing(0);
    auto *video = new PreviewSurface(preview);
    video->setMinimumSize(240, 135);
    previewLayout->addWidget(video, 1);
    auto *transport = new QHBoxLayout;
    transport->setContentsMargins(8, 6, 8, 6);
    m_playPauseButton = new PrimaryPushButton("Play", preview);
    m_playPauseButton->setObjectName("previewPlayPause");
    m_playPauseButton->setMinimumWidth(72);
    m_skipForwardButton = new PushButton("+1 s", preview);
    m_skipForwardButton->setObjectName("previewSkipForward");
    m_skipForwardButton->setAccessibleName("Forward one second");
    m_skipForwardButton->setToolTip("Forward one second");
    transport->addStretch();
    transport->addWidget(m_playPauseButton);
    transport->addWidget(m_skipForwardButton);
    transport->addStretch();
    previewLayout->addLayout(transport);
    m_previewDock = createPanel("Preview", "previewDock", preview);
    // 首次启动时按媒体、预览、时间线从上到下排列，随后尝试恢复已保存的布局。
    splitDockWidget(mediaDock, m_previewDock, Qt::Vertical);
    splitDockWidget(m_previewDock, timelineDock, Qt::Vertical);

    m_player = new QMediaPlayer(this);
    m_player->setAudioOutput(new QAudioOutput(m_player));
    m_musicPlayer = new QMediaPlayer(this);
    m_musicPlayer->setObjectName("musicPlayer");
    auto *musicOutput = new QAudioOutput(m_musicPlayer);
    musicOutput->setVolume(0.35f);
    m_musicPlayer->setAudioOutput(musicOutput);
    connect(m_musicPlayer, &QMediaPlayer::durationChanged, this, [this] {
        syncMusic(true);
        refreshTimeline();
    });
    connect(m_musicPlayer, &QMediaPlayer::errorOccurred, this,
            [this](QMediaPlayer::Error error, const QString &message) {
        if (error != QMediaPlayer::NoError) {
            m_statusLabel->setText("Music could not play. " + message);
            refreshTimeline();
        }
    });
    auto *sink = new QVideoSink(video);
    connect(sink, &QVideoSink::videoFrameChanged, video, &PreviewSurface::setFrame);
    m_player->setVideoSink(sink);

    auto *assetPanel = new QWidget(this);
    auto *assetLayout = new QVBoxLayout(assetPanel);
    m_importAssetsButton = new PrimaryPushButton("Import videos...", new FluentIcon(FluentIcon::ADD), assetPanel);
    auto *assetList = new AssetList(assetPanel);
    assetList->setObjectName("assetLibrary");
    assetList->setAccessibleName("Imported video assets");
    assetList->setTextElideMode(Qt::ElideMiddle);
    assetList->setMinimumWidth(175);
    m_assets = assetList;
    m_assetStatus = new QLabel(assetPanel);
    m_assetStatus->setWordWrap(true);
    assetLayout->addWidget(m_importAssetsButton);
    auto *assetSearch = new QLineEdit(assetPanel);
    assetSearch->setPlaceholderText("Search assets");
    assetSearch->setClearButtonEnabled(true);
    assetSearch->setStyleSheet("QLineEdit { background: white; border: 1px solid #d8dfe6; "
                               "border-radius: 5px; padding: 6px; }"
                               "QLineEdit:focus { border: 1px solid #007c79; }");
    assetLayout->addWidget(assetSearch);
    assetLayout->addWidget(m_assets, 1);
    const auto filterAssets = [this, assetSearch] {
        const auto query = assetSearch->text().trimmed();
        for (int row = 0; row < m_assets->count(); ++row) {
            auto *item = m_assets->item(row);
            item->setHidden(!item->text().contains(query, Qt::CaseInsensitive));
        }
    };
    connect(assetSearch, &QLineEdit::textChanged, this, filterAssets);
    connect(m_assets->model(), &QAbstractItemModel::rowsInserted, this, filterAssets);
    assetLayout->addWidget(m_assetStatus);
    auto *assetsDock = createPanel("Assets", "assetsDock", assetPanel);
    splitDockWidget(m_previewDock, assetsDock, Qt::Horizontal);
    resizeDocks({m_previewDock, assetsDock}, {850, 240}, Qt::Horizontal);
    resizeDocks({mediaDock, m_previewDock, timelineDock}, {120, 380, 235}, Qt::Vertical);
    assetList->import = [this](const QStringList &paths) { importAssets(paths, false); };
    connect(m_importAssetsButton, &QPushButton::clicked, this, [this] { chooseMedia(false); });
    connect(m_assets, &QListWidget::itemActivated, this, [this](QListWidgetItem *item) {
        const auto path = item->data(Qt::UserRole).toString();
        if (!QFileInfo(path).isReadable()) {
            m_assetStatus->setText("File unavailable: " + QFileInfo(path).fileName());
            return;
        }
        if (!m_export.isRunning() && path != m_project.source) {
            loadMedia(path);
        }
    });

    QSettings settings;
    for (const auto &path : m_assetCatalog.paths()) {
        addAssetRow(path);
    }
    m_assetStatus->setText(m_assets->count() ? QString("%1 videos").arg(m_assets->count())
                                            : "Drop videos here to import.");
    QSettings layoutSettings(workspaceLayoutFile(), QSettings::IniFormat);
    restoreGeometry(layoutSettings.value("window/geometry", settings.value("window/geometry")).toByteArray());
    restoreState(layoutSettings.value("window/docks", settings.value("window/docks")).toByteArray(), 1);

    // 恢复完成后才启用自动保存，避免布局恢复过程中的事件写入中间状态。
    m_layoutSaveTimer.setSingleShot(true);
    m_layoutSaveTimer.setInterval(350);
    connect(&m_layoutSaveTimer, &QTimer::timeout, this, &MainWindow::saveWorkspaceLayout);
    installEventFilter(this);
    m_layoutAutosaveReady = true;

    connect(m_openButton, &QPushButton::clicked, this, [this] { chooseMedia(true); });
    connect(m_previewButton, &QPushButton::clicked, this, &MainWindow::playPreview);
    connect(m_playPauseButton, &QPushButton::clicked, this, [this] {
        if (m_player->playbackState() == QMediaPlayer::PlayingState) {
            m_player->pause();
        } else {
            playPreview();
        }
    });
    connect(m_skipForwardButton, &QPushButton::clicked, this, [this] {
        const qint64 target = qMin(m_project.timeline.duration(), m_project.timeline.playhead + 1000 * ticksPerMillisecond);
        seekTimeline(target, target < m_project.timeline.duration());
    });
    // 媒体时长可用后，用覆盖全长的单个初始片段建立时间线。
    connect(m_player, &QMediaPlayer::durationChanged, this, [this](qint64 duration) {
        if (m_loadedProjectTimeline) {
            restoreProjectPosition();
            updateActions();
            return;
        }
        m_project.timeline.sourceDuration = qMin(duration, qint64(std::numeric_limits<int>::max())) * ticksPerMillisecond;
        m_project.timeline.clips.clear();
        if (m_project.timeline.sourceDuration > 0) {
            m_project.timeline.clips.append(ClipRange{0, m_project.timeline.sourceDuration});
        }
        m_activeClip = m_project.timeline.clips.isEmpty() ? -1 : 0;
        m_history.clear();
        m_project.timeline.playhead = 0;
        refreshTimeline();
        updateActions();
    });
    // 播放器给出源视频位置，用当前片段的入点把它折算到编辑时间线上。
    connect(m_player, &QMediaPlayer::positionChanged, this, [this](qint64 position) {
        if (m_activeClip < 0 || m_activeClip >= m_project.timeline.clips.size()) {
            return;
        }
        const auto clip = m_project.timeline.clips[m_activeClip];
        const qint64 tick = position * ticksPerMillisecond;
        const qint64 start = m_project.timeline.clipStart(m_activeClip);
        if (m_player->playbackState() != QMediaPlayer::PlayingState) {
            return;
        }
        // 越过出点时跳到下一个片段的源入点，最后一段结束后停在时间线末尾。
        if (tick >= clip.out) {
            if (m_activeClip + 1 < m_project.timeline.clips.size()) {
                ++m_activeClip;
                m_project.timeline.playhead = start + clip.length();
                m_player->setPosition(m_project.timeline.clips[m_activeClip].in / ticksPerMillisecond);
            } else {
                seekTimeline(m_project.timeline.duration());
            }
        } else {
            m_project.timeline.playhead = start + qMax(qint64(0), tick - clip.in);
        }
        syncMusic(false);
        refreshTimeline();
    });
    // 当源文件先播到末尾时，也要按编辑顺序判断是否还有下一个片段。
    connect(m_player, &QMediaPlayer::mediaStatusChanged, this, [this](QMediaPlayer::MediaStatus status) {
        if (status != QMediaPlayer::EndOfMedia || m_project.timeline.clips.isEmpty()) {
            return;
        }
        if (m_activeClip + 1 < m_project.timeline.clips.size()) {
            seekTimeline(m_project.timeline.clipStart(m_activeClip + 1));
            m_player->play();
        } else {
            m_project.timeline.playhead = m_project.timeline.duration();
            refreshTimeline();
        }
    });
    connect(m_player, &QMediaPlayer::seekableChanged, this, [this] {
        restoreProjectPosition();
        updateActions();
    });
    refreshTimeline();

    connect(m_stopPreviewButton, &QPushButton::clicked, this, [this] {
        m_player->stop();
        seekTimeline(0);
    });
    connect(m_previewDock, &QDockWidget::visibilityChanged, this, [this](bool visible) {
        if (!visible) {
            QTimer::singleShot(0, this, [this] {
                if (m_previewDock->isHidden()) {
                    m_player->pause();
                }
            });
        }
    });
    connect(m_player, &QMediaPlayer::playbackStateChanged, this, [this](QMediaPlayer::PlaybackState state) {
        syncMusic(true);
        updateActions();
        if (!m_export.isRunning()) {
            m_statusLabel->setText(state == QMediaPlayer::PlayingState ? "Playing preview." :
                                   state == QMediaPlayer::PausedState ? "Preview paused." : "Preview stopped.");
        }
    });
    connect(m_player, &QMediaPlayer::errorOccurred, this,
            [this](QMediaPlayer::Error error, const QString &message) {
        if (error != QMediaPlayer::NoError && !m_export.isRunning()) {
            m_statusLabel->setText("Preview failed. " + message);
        }
    });
    connect(m_cancelButton, &QPushButton::clicked, &m_export, &MeltJob::cancel);
    connect(m_exportButton, &QPushButton::clicked, this, &MainWindow::exportMedia);
    connect(&m_export, &MeltJob::completed, this, [this](const QString &error, bool canceled) {
        m_progressBar->hide();
        m_statusLabel->setText(canceled ? "Export canceled." :
                               error.isEmpty() ? "Export completed." : "Export failed.");
        updateActions();
        if (!error.isEmpty() && !canceled) {
            QMessageBox::critical(this, "Export failed", error);
        }
    });
    updateActions();
}

// Frameless window and Windows hit-test approach adapted from FLCYR/QtFrameless (MIT).
bool MainWindow::nativeEvent(const QByteArray &eventType, void *message, qintptr *result)
{
    auto *native = static_cast<MSG *>(message);
    if (native->message != WM_NCHITTEST || !m_windowTitle) {
        return QMainWindow::nativeEvent(eventType, message, result);
    }

    POINT cursor{GET_X_LPARAM(native->lParam), GET_Y_LPARAM(native->lParam)};
    RECT area{};
    if (!ScreenToClient(native->hwnd, &cursor) || !GetClientRect(native->hwnd, &area)
        || area.right <= 0 || area.bottom <= 0) {
        return QMainWindow::nativeEvent(eventType, message, result);
    }
    // Windows 给出物理像素，命中测试前按客户区尺寸换算为 Qt 的窗口坐标。
    const QPoint local(int(qint64(cursor.x) * width() / area.right),
                       int(qint64(cursor.y) * height() / area.bottom));

    constexpr int resizeBand = 5;
    if (!isMaximized() && !isFullScreen()) {
        const bool left = local.x() < resizeBand;
        const bool right = local.x() >= width() - resizeBand;
        const bool top = local.y() < resizeBand;
        const bool bottom = local.y() >= height() - resizeBand;
        if (top || bottom || left || right) {
            static constexpr int hits[][3] = {
                {HTTOPLEFT, HTTOP, HTTOPRIGHT},
                {HTLEFT, HTCLIENT, HTRIGHT},
                {HTBOTTOMLEFT, HTBOTTOM, HTBOTTOMRIGHT}
            };
            *result = hits[top ? 0 : bottom ? 2 : 1][left ? 0 : right ? 2 : 1];
            return true;
        }
    }
    const auto *titleBar = m_windowTitle->parentWidget();
    const QPoint titlePoint = titleBar->mapFrom(this, local);
    if (titleBar->rect().contains(titlePoint) && !qobject_cast<QAbstractButton *>(titleBar->childAt(titlePoint))) {
        *result = HTCAPTION;
        return true;
    }
    return QMainWindow::nativeEvent(eventType, message, result);
}

void MainWindow::changeEvent(QEvent *event)
{
    QMainWindow::changeEvent(event);
    if (event->type() == QEvent::WindowStateChange && m_maximizeButton) {
        const QString label = isMaximized() ? "Restore" : "Maximize";
        m_maximizeButton->setIcon(style()->standardIcon(
            isMaximized() ? QStyle::SP_TitleBarNormalButton : QStyle::SP_TitleBarMaxButton,
            nullptr, m_maximizeButton));
        m_maximizeButton->setAccessibleName(label);
        m_maximizeButton->setToolTip(label);
    }
}

// 工作区面板统一通过此处创建，并登记到“视图”菜单，关闭后可从菜单重新打开。
QDockWidget *MainWindow::createPanel(const QString &title, const QString &id, QWidget *content)
{
    auto *panel = new QDockWidget(title, this);
    panel->setObjectName(id);
    panel->setAllowedAreas(Qt::AllDockWidgetAreas);
    panel->setFeatures(QDockWidget::DockWidgetClosable | QDockWidget::DockWidgetMovable
                       | QDockWidget::DockWidgetFloatable);
    content->setObjectName("workspacePanelSurface");
    content->setAttribute(Qt::WA_StyledBackground);
    content->setStyleSheet("QWidget#workspacePanelSurface { background-color: #f4f6f9; }");
    panel->setWidget(content);
    m_panelsMenu->addAction(panel->toggleViewAction());
    panel->installEventFilter(this);
    connect(panel, &QDockWidget::dockLocationChanged, this, &MainWindow::scheduleLayoutSave);
    connect(panel, &QDockWidget::topLevelChanged, this, &MainWindow::scheduleLayoutSave);
    connect(panel, &QDockWidget::visibilityChanged, this, &MainWindow::scheduleLayoutSave);
    return panel;
}

bool MainWindow::eventFilter(QObject *watched, QEvent *event)
{
    switch (event->type()) {
    case QEvent::Move:
    case QEvent::Resize:
    case QEvent::WindowStateChange:
    case QEvent::LayoutRequest:
        scheduleLayoutSave();
        break;
    default:
        break;
    }
    return QMainWindow::eventFilter(watched, event);
}

void MainWindow::showWorkspace(bool workflow)
{
    m_editWorkspaceButton->setChecked(!workflow);
    m_workflowWorkspaceButton->setChecked(workflow);
    if (workflow == m_workflowActive) {
        return;
    }

    if (workflow) {
        m_layoutSaveTimer.stop();
        m_editDockState = saveState(1);
        m_workflowActive = true;
        m_player->pause();
        for (auto *dock : findChildren<QDockWidget *>(QString(), Qt::FindDirectChildrenOnly)) {
            dock->hide();
        }
        m_workflowPage->show();
    } else {
        m_workflowPage->hide();
        restoreState(m_editDockState, 1);
        m_workflowActive = false;
    }
    m_editMenu->parentWidget()->setEnabled(!workflow);
    for (auto *dock : findChildren<QDockWidget *>(QString(), Qt::FindDirectChildrenOnly)) {
        dock->toggleViewAction()->setEnabled(!workflow);
    }
    scheduleLayoutSave();
}

void MainWindow::scheduleLayoutSave()
{
    if (m_layoutAutosaveReady && !isMinimized()) {
        // 合并一次连续拖动或缩放产生的事件，在调整结束后保存最终布局。
        m_layoutSaveTimer.start();
    }
}

void MainWindow::saveWorkspaceLayout()
{
    const QString path = workspaceLayoutFile();
    if (!QDir().mkpath(QFileInfo(path).absolutePath())) {
        m_statusLabel->setText("Could not create the workspace layout folder: " + path);
        return;
    }

    QSettings settings(path, QSettings::IniFormat);
    const auto geometry = saveGeometry();
    const auto docks = m_workflowActive ? m_editDockState : saveState(1);
    if (settings.value("window/geometry").toByteArray() != geometry
        || settings.value("window/docks").toByteArray() != docks) {
        settings.setValue("window/geometry", geometry);
        settings.setValue("window/docks", docks);
    }
    settings.sync();
    if (settings.status() != QSettings::NoError) {
        m_statusLabel->setText("Could not save the workspace layout: " + path);
    }
}

void MainWindow::closeEvent(QCloseEvent *event)
{
    if (!confirmProjectReplacement()) {
        event->ignore();
        return;
    }
    QMainWindow::closeEvent(event);
    if (event->isAccepted()) {
        m_layoutAutosaveReady = false;
        m_layoutSaveTimer.stop();
        saveWorkspaceLayout();
    }
}

void MainWindow::dragEnterEvent(QDragEnterEvent *event)
{
    if (!m_export.isRunning() && !localDropPaths(event->mimeData()).isEmpty()) {
        event->setDropAction(Qt::CopyAction);
        event->accept();
    }
}

void MainWindow::dropEvent(QDropEvent *event)
{
    const auto paths = localDropPaths(event->mimeData());
    if (!m_export.isRunning() && !paths.isEmpty()) {
        importAssets(paths, false);
        event->setDropAction(Qt::CopyAction);
        event->accept();
    }
}

void MainWindow::chooseMedia(bool openFirst)
{
    const auto paths = QFileDialog::getOpenFileNames(this, "Import videos", {},
        AssetCatalog::videoFilter());
    if (!paths.isEmpty()) {
        importAssets(paths, openFirst);
    }
}

void MainWindow::addAssetRow(const QString &path)
{
    const QFileInfo file(path);
    auto *item = new QListWidgetItem(file.fileName());
    item->setData(Qt::UserRole, path);
    item->setToolTip(path);
    m_assets->addItem(item);
}

// 保存规范化的文件引用，同一文件即使用不同路径拼写导入也只登记一次。
void MainWindow::importAssets(const QStringList &paths, bool openFirst)
{
    if (m_export.isRunning()) {
        return;
    }

    const auto result = m_assetCatalog.import(paths);
    for (const auto &path : result.added) {
        addAssetRow(path);
    }
    m_assetStatus->setText(QString("Imported %1. Duplicates %2. Unavailable or unsupported %3.")
                               .arg(result.added.size()).arg(result.duplicates).arg(result.rejected));
    if (!result.first.isEmpty() && (openFirst || m_project.source.isEmpty()) && result.first != m_project.source) {
        loadMedia(result.first);
    }
}

void MainWindow::markProjectChanged()
{
    m_projectDirty = !m_project.source.isEmpty();
}

bool MainWindow::confirmProjectReplacement()
{
    if (!m_projectDirty || m_project.timeline.clips.isEmpty()) {
        return true;
    }
    const auto choice = QMessageBox::question(this, "Unsaved project", "Save changes to the current project?",
        QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel, QMessageBox::Save);
    return choice == QMessageBox::Discard || (choice == QMessageBox::Save && saveProject(false));
}

bool MainWindow::saveProject(bool saveAs)
{
    if (m_project.source.isEmpty() || m_project.timeline.clips.isEmpty() || m_export.isRunning()) {
        return false;
    }
    QString path = m_projectPath;
    if (saveAs || path.isEmpty()) {
        const auto suggested = path.isEmpty() ? QFileInfo(m_project.source).completeBaseName() + ".mtw" : path;
        path = QFileDialog::getSaveFileName(this, "Save project", suggested, "Motion Timeline Project (*.mtw)");
        if (path.isEmpty()) {
            return false;
        }
        if (!path.endsWith(".mtw", Qt::CaseInsensitive)) {
            path += ".mtw";
        }
    }

    const auto error = ProjectFile::save(path, m_project);
    if (!error.isEmpty()) {
        QMessageBox::warning(this, "Save project", error);
        return false;
    }

    m_projectPath = path;
    m_projectDirty = false;
    m_statusLabel->setText("Project saved: " + QFileInfo(path).fileName());
    return true;
}

void MainWindow::openProject()
{
    const auto path = QFileDialog::getOpenFileName(this, "Open project", m_projectPath,
        "Motion Timeline Project (*.mtw)");
    if (path.isEmpty()) {
        return;
    }

    Project loaded;
    const auto error = ProjectFile::load(path, loaded);
    if (!error.isEmpty()) {
        QMessageBox::warning(this, "Open project", error);
        return;
    }
    if (!confirmProjectReplacement()) {
        return;
    }

    m_player->stop();
    m_scrubSeekTimer.stop();
    m_projectPath = path;
    m_projectDirty = false;
    m_loadedProjectTimeline = true;
    m_restoreProjectPosition = true;
    m_project = std::move(loaded);
    m_sourceLabel->setText(m_project.source);
    m_musicPlayer->setSource(m_project.music.isEmpty() ? QUrl() : QUrl::fromLocalFile(m_project.music));
    m_activeClip = m_project.timeline.clipAt(m_project.timeline.playhead);
    m_history.clear();
    m_player->setSource(QUrl::fromLocalFile(m_project.source));
    restoreProjectPosition();
    updateActions();
    m_statusLabel->setText("Project opened: " + QFileInfo(path).fileName());
}

void MainWindow::restoreProjectPosition()
{
    if (m_restoreProjectPosition && m_player->duration() > 0 && m_player->isSeekable()) {
        m_restoreProjectPosition = false;
        seekTimeline(m_project.timeline.playhead);
    }
}

void MainWindow::loadMedia(const QString &path)
{
    if (path == m_project.source || !confirmProjectReplacement()) {
        return;
    }
    m_player->stop();
    m_scrubSeekTimer.stop();
    m_projectPath.clear();
    m_loadedProjectTimeline = false;
    m_restoreProjectPosition = false;
    m_project.source = path;
    markProjectChanged();
    m_sourceLabel->setText(path);
    m_statusLabel->setText("Media selected. Click Play preview to start.");
    m_player->setSource(QUrl::fromLocalFile(path));
    updateActions();
}

void MainWindow::playPreview()
{
    m_previewDock->show();
    m_previewDock->raise();
    if (m_player->mediaStatus() == QMediaPlayer::InvalidMedia) {
        m_statusLabel->setText("Preview failed. " + m_player->errorString());
        return;
    }
    seekTimeline(m_project.timeline.playhead >= m_project.timeline.duration() ? 0 : m_project.timeline.playhead);
    m_statusLabel->setText("Starting preview...");
    m_player->play();
}

void MainWindow::chooseMusic()
{
    const auto path = QFileDialog::getOpenFileName(this, "Add background music", {},
        "Audio files (*.mp3 *.wav *.flac *.m4a *.aac *.ogg *.opus *.wma)");
    if (path.isEmpty()) {
        return;
    }
    m_project.music = path;
    markProjectChanged();
    m_musicPlayer->setSource(QUrl::fromLocalFile(path));
    updateActions();
}

void MainWindow::syncMusic(bool seek)
{
    const qint64 position = m_project.timeline.playhead / ticksPerMillisecond;
    if (m_project.music.isEmpty() || m_musicPlayer->duration() <= position) {
        m_musicPlayer->pause();
        return;
    }

    const bool playing = m_player->playbackState() == QMediaPlayer::PlayingState;
    if (!playing) {
        m_musicPlayer->pause();
    }
    if (seek || qAbs(m_musicPlayer->position() - position) > 220) {
        m_musicPlayer->setPosition(position);
    }
    if (playing && m_musicPlayer->playbackState() != QMediaPlayer::PlayingState) {
        m_musicPlayer->play();
    }
}

void MainWindow::seekTimeline(qint64 tick, bool keepPlaying)
{
    m_scrubSeekTimer.stop();
    if (!keepPlaying) {
        m_player->pause();
    }
    m_project.timeline.playhead = qBound(qint64(0), tick, m_project.timeline.duration());
    seekSourceAtPlayhead();
    syncMusic(true);
    refreshTimeline();
}

void MainWindow::seekSourceAtPlayhead()
{
    m_activeClip = m_project.timeline.clipAt(m_project.timeline.playhead);
    if (m_activeClip >= 0) {
        const qint64 position = m_project.timeline.sourceTick(m_activeClip, m_project.timeline.playhead)
                               / ticksPerMillisecond;
        if (m_player->position() != position) {
            m_player->setPosition(position);
        }
    }
}

void MainWindow::scrubTimeline(qint64 tick, bool finished)
{
    if (m_player->playbackState() == QMediaPlayer::PlayingState) {
        m_player->pause();
    }

    // 播放头跟随鼠标，解码器每次只处理最新位置。
    m_project.timeline.playhead = qBound(qint64(0), tick, m_project.timeline.duration());
    updateTimelineCursor();
    if (finished) {
        m_scrubSeekTimer.stop();
        seekSourceAtPlayhead();
        syncMusic(true);
    } else if (!m_scrubSeekTimer.isActive()) {
        m_scrubSeekTimer.start();
    }
}

void MainWindow::applyClips(const QString &label, const QList<ClipRange> &clips)
{
    const auto previous = m_project.timeline.clips;
    const auto apply = [this](const QList<ClipRange> &range) {
        m_project.timeline.clips = range;
        markProjectChanged();
        seekTimeline(m_project.timeline.playhead);
    };
    m_history.push(new TrimCommand(label, [apply, clips] { apply(clips); },
                                   [apply, previous] { apply(previous); }));
}

void MainWindow::editTrim(bool setIn, qint64 tick)
{
    const int index = m_project.timeline.clipAt(tick);
    if (index >= 0) {
        trimClip(index, setIn, m_project.timeline.sourceTick(index, tick));
    }
}

void MainWindow::trimClip(int index, bool setIn, qint64 sourceTick)
{
    const double fps = m_player->metaData().value(QMediaMetaData::VideoFrameRate).toDouble();
    if (const auto edited = m_project.timeline.trimClip(index, setIn, sourceTick, fps)) {
        applyClips(setIn ? "Set in" : "Set out", *edited);
    }
}

void MainWindow::splitClip()
{
    const double fps = m_player->metaData().value(QMediaMetaData::VideoFrameRate).toDouble();
    if (const auto edited = m_project.timeline.splitClip(m_project.timeline.playhead, fps)) {
        applyClips("Split clip", *edited);
    }
}

void MainWindow::refreshTimeline()
{
    m_lane->setRange(m_project.timeline.duration(), m_project.timeline.clips, m_project.timeline.playhead, QFileInfo(m_project.source).fileName(), m_project.timeline.trackCount,
                     QFileInfo(m_project.music).fileName(), m_musicPlayer->duration() * ticksPerMillisecond);
    updateTimelineCursor();
}

void MainWindow::updateTimelineCursor()
{
    m_lane->setPlayhead(m_project.timeline.playhead);
    m_timeLabel->setText(QString("%1  /  %2").arg(timeLabel(m_project.timeline.playhead), timeLabel(m_project.timeline.duration())));
    const bool ready = !m_export.isRunning() && m_player->isSeekable() && !m_project.timeline.clips.isEmpty();
    const int index = m_project.timeline.clipAt(m_project.timeline.playhead);
    m_skipForwardButton->setEnabled(ready && m_project.timeline.playhead < m_project.timeline.duration());
    const bool canSplit = ready && index >= 0 && m_project.timeline.playhead > m_project.timeline.clipStart(index)
                          && m_project.timeline.playhead < m_project.timeline.clipStart(index + 1);
    m_split->setEnabled(canSplit);
    m_splitAction->setEnabled(canSplit);
}

void MainWindow::exportMedia()
{
    if (m_project.source.isEmpty() || m_export.isRunning()) {
        return;
    }

    const QString outputPath = QFileDialog::getSaveFileName(
        this,
        "Export MP4",
        {},
        "MP4 video (*.mp4)"
    );
    if (outputPath.isEmpty()) {
        return;
    }

    QString normalizedOutput = outputPath;
    if (!normalizedOutput.endsWith(".mp4", Qt::CaseInsensitive)) {
        normalizedOutput += ".mp4";
    }
    if (QFileInfo(m_project.source).absoluteFilePath().compare(
            QFileInfo(normalizedOutput).absoluteFilePath(),
            Qt::CaseInsensitive
        ) == 0) {
        QMessageBox::warning(
            this,
            "Invalid export path",
            "The output file must be different from the source media."
        );
        return;
    }

    // 按编辑顺序生成 MLT 的源帧区间。编辑出点不包含该帧，MLT 的末帧包含在区间内。
    const double fps = m_player->metaData().value(QMediaMetaData::VideoFrameRate).toDouble();
    const auto ranges = meltRangesForTimeline(m_project.timeline, fps);
    if (!ranges) {
        QMessageBox::warning(this, "Export MP4", "Could not determine the source frame rate for editing.");
        return;
    }

    const QString sourcePath = m_project.source;
    m_player->stop();
    m_statusLabel->setText("Exporting...");
    m_progressBar->show();
    m_export.start(sourcePath, normalizedOutput, *ranges, m_project.music);
    updateActions();
}

void MainWindow::updateActions()
{
    const bool exporting = m_export.isRunning();
    const bool hasSource = !m_project.source.isEmpty();
    const bool timelineReady = m_project.timeline.sourceDuration > 0 && m_player->isSeekable() && !exporting;
    m_lane->setEnabled(timelineReady);
    m_markIn->setEnabled(timelineReady);
    m_markOut->setEnabled(timelineReady);
    m_addTrack->setEnabled(!exporting && m_project.timeline.trackCount < maxVideoTracks);
    m_addMusicButton->setEnabled(!exporting);
    m_removeMusicButton->setEnabled(!exporting && !m_project.music.isEmpty());
    m_cancelButton->setEnabled(exporting);
    m_openButton->setEnabled(!exporting);
    m_openProjectAction->setEnabled(!exporting);
    m_importMediaAction->setEnabled(!exporting);
    m_exportMediaAction->setEnabled(hasSource && !exporting);
    const bool canSaveProject = !exporting && hasSource && !m_project.timeline.clips.isEmpty();
    m_saveProjectAction->setEnabled(canSaveProject);
    m_saveProjectAsAction->setEnabled(canSaveProject);
    m_importAssetsButton->setEnabled(!exporting);
    m_assets->setEnabled(!exporting);
    const bool playing = m_player->playbackState() == QMediaPlayer::PlayingState;
    m_previewButton->setEnabled(hasSource && !exporting);
    m_playPauseButton->setEnabled(hasSource && !exporting);
    m_playPauseButton->setText(playing ? "Pause" : "Play");
    m_stopPreviewButton->setEnabled(m_player->playbackState() != QMediaPlayer::StoppedState && !exporting);
    m_exportButton->setEnabled(hasSource && !exporting);
    refreshTimeline();
}



