#include <QGuiApplication>
#include <QQuickView>
#include <QQuickItem>
#include <QTimer>
#include <QImage>
#include <QDebug>
#include <QtMath>

int main(int argc, char **argv) {
    QGuiApplication app(argc, argv);
    const auto args = app.arguments();
    if (args.size()!=2) return 2;
    QQuickView view;
    view.setResizeMode(QQuickView::SizeRootObjectToView);
    view.setSource(QUrl::fromLocalFile(QStringLiteral(LAUNCHER_QML)));
    if(view.status()!=QQuickView::Ready || !view.rootObject()) return 3;
    view.resize(64,744);
    view.show();
    if(args.at(1)=="--preview") return app.exec();
    QTimer::singleShot(1500,&app,[&]{
        const auto im=view.grabWindow();
        const auto dpr=view.devicePixelRatio();
        const bool geometry=!im.isNull() && qAbs(im.width()-qRound(64*dpr))<=1 && qAbs(im.height()-qRound(744*dpr))<=1;
        const bool scale=qAbs(dpr-qEnvironmentVariable("QT_SCALE_FACTOR").toDouble())<0.01;
        const bool artwork=view.rootObject()->property("dashReady").toBool()
            && view.rootObject()->property("allTilesReady").toBool();
        const bool spacing=view.rootObject()->property("pitch").toInt()==59
            && view.rootObject()->property("tileSize").toInt()==54;
        const bool saved=!im.isNull() && im.save(args.at(1));
        qInfo()<<"logical"<<view.size()<<"physical"<<im.size()<<"DPR"<<dpr<<"geometry"<<geometry<<"all tile artwork"<<artwork<<"spacing"<<spacing<<"saved"<<saved;
        app.exit(geometry && scale && artwork && spacing && saved ? 0 : 4);
    });
    return app.exec();
}
