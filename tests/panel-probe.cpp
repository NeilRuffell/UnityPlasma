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
    if (args.size() != 2 && args.size() != 4) {
        qCritical() << "usage: panel-probe OUTPUT.png [REF_STRIP.png DIFF.png] | --preview";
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
        bool comparison = true;
        if (args.size() == 4) {
            QImage ref(args.at(2));
            comparison = geometry && !ref.isNull() && ref.width() == 1 && ref.height() == image.height();
            if (comparison) {
                const int x0 = image.width()/4, x1 = image.width()*3/4;
                QImage diff(x1-x0, image.height(), QImage::Format_RGB32);
                qint64 sum = 0, count = 0;
                int maximum = 0;
                for (int y=0; y<image.height(); ++y) {
                    const QColor expected = ref.pixelColor(0,y);
                    for (int x=x0; x<x1; ++x) {
                        const QColor got = image.pixelColor(x,y);
                        const int r=qAbs(got.red()-expected.red()), g=qAbs(got.green()-expected.green()), b=qAbs(got.blue()-expected.blue());
                        maximum=qMax(maximum,qMax(r,qMax(g,b)));
                        sum+=r+g+b; count+=3;
                        diff.setPixelColor(x-x0,y,QColor(qMin(255,r*16),qMin(255,g*16),qMin(255,b*16)));
                    }
                }
                const double mean=double(sum)/count;
                const bool diffSaved=diff.save(args.at(3));
                comparison=maximum<=3 && mean<=1.0 && diffSaved;
                qInfo() << "background ROI" << x0 << x1 << "max channel error" << maximum << "mean channel error" << mean << "pass" << comparison;
            }
        }
        app.exit(geometry && paint && saved && scale && comparison ? 0 : 4);
    });
    return app.exec();
}
