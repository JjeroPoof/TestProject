#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QDir>

#include "FileListModel.h"

int main(int argc, char *argv[])
{
    QGuiApplication app(argc, argv);
    QQmlApplicationEngine engine;
    FileListModel file_model;

    QString startDir;
    if (argc >= 2 && QDir(argv[1]).exists())
        startDir = QDir(argv[1]).absolutePath();
    else
        startDir = QDir::currentPath();

    file_model.setDirectory(startDir);

    engine.rootContext()->setContextProperty("fileModel", &file_model);
    engine.loadFromModule("testproject.main.ui", "Main");

    if (engine.rootObjects().isEmpty()) {
        qCritical() << "Error: No root objects loaded from QML. Check QML file path/module.";
        return -1;
    }

    return app.exec();
}
