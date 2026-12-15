#include <QGuiApplication>
#include <QWindow>
#include <QTimer>
#include <QDebug>
#include <QColor>
#include <QBackingStore>
#include <QPainter>
#include <QEvent>

class FixtureWindow : public QWindow {
    QBackingStore backing{this};
public:
    FixtureWindow() { setSurfaceType(QSurface::RasterSurface); }
    bool event(QEvent *e) override {
        if (e->type()==QEvent::Close) qInfo()<<"fixture close event";
        if (e->type()==QEvent::WindowStateChange) qInfo()<<"fixture window state"<<windowState();
        return QWindow::event(e);
    }
    void exposeEvent(QExposeEvent *) override {
        if (!isExposed()) return;
        backing.resize(size());
        const QRect region(QPoint(0,0),size());
        backing.beginPaint(region);
        QPainter p(backing.paintDevice());
        p.fillRect(region,QColor("#dedbd5"));
        p.end();
        backing.endPaint();
        backing.flush(region);
    }
};
int main(int argc, char **argv) {
    QGuiApplication app(argc,argv);
    app.setDesktopFileName("org.unityplasma.windowprobe");
    FixtureWindow window;
    if (app.arguments().contains("--group")) {
        FixtureWindow second;
        window.setTitle("UnityPlasma Group A");
        second.setTitle("UnityPlasma Group B");
        window.resize(480,320);
        second.resize(480,320);
        window.show();
        QTimer::singleShot(1200,&app,[&]{second.show();second.requestActivate();});
        QTimer::singleShot(27000,&app,[&]{qCritical()<<"group watchdog";app.exit(5);});
        return app.exec();
    }
    if (app.arguments().contains("--dash")) {
        window.setTitle("UnityPlasma Dash Fixture");
        window.resize(480,320);
        window.show();
        window.requestActivate();
        qInfo()<<"dash fixture launched";
        QTimer::singleShot(8000,&app,[&]{window.close();app.quit();});
        return app.exec();
    }
    if (app.arguments().contains("--pin")) {
        window.setTitle("UnityPlasma Pin Fixture");
        window.resize(480,320);
        window.show();
        window.requestActivate();
        qInfo()<<"pin fixture launched";
        QTimer::singleShot(12000,&app,[&]{window.close();app.quit();});
        return app.exec();
    }
    if (app.arguments().contains("--launcher")) {
        window.setTitle("UnityPlasma Launcher Fixture");
        window.resize(480,320);
        window.show();
        window.requestActivate();
        QTimer::singleShot(16000,&app,[&]{window.close();app.quit();});
        return app.exec();
    }
    if (app.arguments().contains("--controls")) {
        window.setTitle("UnityPlasma Control Fixture");
        window.resize(480,320);
        window.showMaximized();
        window.requestActivate();
        QTimer::singleShot(26000,&app,[&]{qCritical()<<"control test watchdog";app.exit(5);});
        return app.exec();
    }
    window.setTitle("UnityPlasma Window A");
    window.resize(480,320);
    window.show();
    window.requestActivate();
    qInfo()<<"shown";
    QTimer::singleShot(4500,&app,[&]{window.setTitle("UnityPlasma Window B"); qInfo()<<"renamed";});
    QTimer::singleShot(9000,&app,[&]{window.showMaximized(); qInfo()<<"maximization requested";});
    QTimer::singleShot(13500,&app,[&]{window.close(); qInfo()<<"closed"; app.quit();});
    return app.exec();
}
