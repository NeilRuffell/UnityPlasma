#include <QGuiApplication>
#include <QScreen>
#include <QWindow>
#include <QBackingStore>
#include <QPainter>
#include <QTimer>
#include <QJsonObject>
#include <QJsonDocument>
#include <QDebug>

static QJsonObject describe(QScreen *s) {
    const auto g=s->geometry(), a=s->availableGeometry();
    return {{"name",s->name()},{"x",g.x()},{"y",g.y()},{"w",g.width()},{"h",g.height()},
            {"dpr",s->devicePixelRatio()},{"ax",a.x()},{"ay",a.y()},{"aw",a.width()},{"ah",a.height()}};
}
static void report(const char *label,const QJsonObject &o) {
    qInfo().noquote()<<label<<QJsonDocument(o).toJson(QJsonDocument::Compact);
}
class Fixture : public QWindow {
    QBackingStore backing{this};
public:
    Fixture(){setSurfaceType(QSurface::RasterSurface);}
    void exposeEvent(QExposeEvent *) override {
        if(!isExposed()) return;
        backing.resize(size()); const QRect r(QPoint(0,0),size());
        backing.beginPaint(r); QPainter p(backing.paintDevice());
        p.fillRect(r,QColor("#dedbd5")); p.end(); backing.endPaint(); backing.flush(r);
    }
};
int main(int argc,char **argv) {
    QGuiApplication app(argc,argv);
    app.setDesktopFileName("org.unityplasma.outputprobe");
    const auto screens=app.screens();
    for(auto *s:screens) report("SCREEN",describe(s));
    if(screens.size()!=2) return 3;
    Fixture window;
    window.setTitle("UnityPlasma Output Fixture");
    window.setScreen(screens.last());
    window.resize(480,320);
    window.show();window.requestActivate();
    QTimer timer;
    QObject::connect(&timer,&QTimer::timeout,&app,[&]{
        if(window.screen() && window.isActive()) {
            auto data=describe(window.screen());
            data.insert("windowDpr",window.devicePixelRatio());
            report("ACTIVE",data);
        }
    });
    timer.start(500);
    QTimer::singleShot(9000,&app,[&]{window.close();app.quit();});
    return app.exec();
}
