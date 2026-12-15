// Persistent normal Qt application, independent of the standalone shell.
#include <QApplication>
#include <QLabel>
#include <QTimer>
#include <QWindow>
#include <QFileInfo>
#include <QDir>
#include <QDebug>

int main(int argc,char **argv)
{
    QApplication app(argc,argv);
    app.setDesktopFileName("org.unityqt.reloadfixture");
    if (app.arguments().size()!=2 || !app.platformName().startsWith("wayland")) return 2;
    const QDir evidence(app.arguments().at(1));
    QLabel window;
    window.setWindowTitle("UnityQt Reload Fixture");
    window.setAlignment(Qt::AlignCenter);
    window.resize(480,320);
    window.showMaximized();
    int ticks=0;
    QTimer timer;
    QObject::connect(&timer,&QTimer::timeout,&app,[&]{
        if (QFileInfo::exists(evidence.filePath("fixture-stop"))) {
            app.quit(); return;
        }
        window.setText(QStringLiteral("UnityQt persistent application — tick %1").arg(++ticks));
        if (window.windowHandle() && window.windowHandle()->isExposed() && window.isMaximized())
            qInfo()<<"UNITYQT_FIXTURE_HEARTBEAT"<<ticks;
    });
    timer.start(250);
    QTimer::singleShot(qEnvironmentVariable("UNITYQT_TRAY_GATE")=="1" ? 210000 : 110000,&app,[&]{app.exit(9);});
    return app.exec();
}
