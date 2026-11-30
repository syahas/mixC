#include "main_window.h"
#include "mlt_runtime.h"

#include <QApplication>
#include <QMessageBox>

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QApplication::setApplicationName("Motion Timeline Fluent Prototype");
    QApplication::setOrganizationName("MotionTimelineWorkbench");

    const QString error = MeltJob::runtimeError();
    if (!error.isEmpty()) {
        QMessageBox::critical(
            nullptr,
            QApplication::applicationName(),
            error
        );
        return 1;
    }

    MainWindow window;
    window.show();
    return app.exec();
}

