#include <QGuiApplication>
#include <QQuickView>
#include <QImage>
#include <QQuickItem>
#include <QTimer>
#include <QDebug>
#include <QtMath>

int main(int argc, char **argv) {
    QGuiApplication app(argc, argv);
    const auto args = app.arguments();
    if (args.size() != 2) {
        qCritical() << "usage: panel-probe OUTPUT.png | --preview";
        return 2;
    }
    QQuickView view;
    view.setResizeMode(QQuickView::SizeRootObjectToView);
    view.setSource(QUrl::fromLocalFile(QStringLiteral(PANEL_QML)));
    if (view.status() != QQuickView::Ready || !view.rootObject()) return 3;
    view.resize(1366, 24);
    view.setTitle(QStringLiteral("UnityPlasma panel fixture (unqualified)"));
    view.show();
    if (args.at(1) == "--preview") return app.exec();
    QTimer::singleShot(1200, &app, [&] {
        const auto image = view.grabWindow();
        const auto dpr = view.devicePixelRatio();
        bool geometry = !image.isNull()
            && qAbs(image.width() - qRound(1366*dpr)) <= 1
            && qAbs(image.height() - qRound(24*dpr)) <= 1;
        bool paint = geometry && image.pixelColor(image.width()/2, 0)
            != image.pixelColor(image.width()/2, image.height()-1);
        bool saved = !image.isNull() && image.save(args.at(1));
        qInfo() << "logical" << view.size() << "pixels" << image.size()
                << "DPR" << dpr << "geometry" << geometry << "paint" << paint << "saved" << saved;
        bool scale = qAbs(dpr - qEnvironmentVariable("QT_SCALE_FACTOR").toDouble()) < 0.01;
        app.exit(geometry && paint && saved && scale ? 0 : 4);
    });
    return app.exec();
}
