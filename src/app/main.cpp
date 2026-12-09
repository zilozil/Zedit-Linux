#include "AppController.h"
#include "FrameProvider.h"

#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QUrl>

int main(int argc, char** argv)
{
    QGuiApplication::setOrganizationName(QStringLiteral("zedit"));
    QGuiApplication::setApplicationName(QStringLiteral("Zedit"));
    QGuiApplication::setApplicationVersion(QStringLiteral(ZEDIT_VERSION));

    QGuiApplication app(argc, argv);
    QQuickStyle::setStyle(QStringLiteral("Basic"));

    zedit::AppController controller;

    QQmlApplicationEngine engine;
    engine.addImageProvider(QStringLiteral("frames"), controller.frameProvider());
    engine.rootContext()->setContextProperty(QStringLiteral("App"), &controller);
    engine.load(QUrl(QStringLiteral("qrc:/zedit/qml/Main.qml")));

    if (engine.rootObjects().isEmpty())
        return 1;

    return app.exec();
}
