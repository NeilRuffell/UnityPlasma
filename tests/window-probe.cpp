#include <QGuiApplication>
#include <QWindow>
#include <QTimer>
#include <QDebug>
#include <QColor>
#include <QBackingStore>
#include <QPainter>

class FixtureWindow : public QWindow {
    QBackingStore backing{this};
public:
    FixtureWindow() { setSurfaceType(QSurface::RasterSurface); }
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
