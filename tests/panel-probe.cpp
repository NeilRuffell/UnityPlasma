#include <QGuiApplication>
#include <QQuickView>
#include <QImage>
#include <QQuickItem>
#include <QTimer>
#include <QDebug>
#include <QtMath>
#include <QFontInfo>
#include <QRect>
#include <QVariant>

int main(int argc, char **argv) {
    QGuiApplication app(argc, argv);
    const auto args = app.arguments();
    if (args.size() != 2 && args.size() != 4 && args.size() != 6) {
        qCritical() << "usage: panel-probe OUTPUT.png [REF_STRIP.png DIFF.png [REF_TITLE.png TITLE_DIFF.png]] | --preview";
        return 2;
    }
    QQuickView view;
    view.setResizeMode(QQuickView::SizeRootObjectToView);
    view.setSource(QUrl::fromLocalFile(QStringLiteral(PANEL_QML)));
    if (view.status() != QQuickView::Ready || !view.rootObject()) return 3;
    const QString mode=qEnvironmentVariable("UNITY_TYPOGRAPHY_MODE", "fractional-x");
    if (mode!="baseline" && mode!="aligned" && mode!="fractional-x" && mode!="fractional-qt" && mode!="fractional-44") {
        qCritical()<<"Unknown typography mode"<<mode; return 2;
    }
    if (!view.rootObject()->setProperty("typographyMode",mode)) return 3;
    const QString title=qEnvironmentVariable("UNITY_TEST_TITLE","Ubuntu Desktop");
    const bool active=qEnvironmentVariable("UNITY_TEST_ACTIVE","1")=="1";
    if (!view.rootObject()->setProperty("titleText",title)
        || !view.rootObject()->setProperty("titleActive",active)) return 3;
    qInfo()<<"typography mode"<<mode<<"title"<<title<<"active"<<active;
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
        if (args.size() >= 4) {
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
        bool titleEvidence = true;
        if (args.size() == 6) {
            const QImage expected(args.at(4));
            auto *label = view.rootObject()->findChild<QQuickItem*>("titleLabel");
            titleEvidence = geometry && label && !expected.isNull()
                && expected.width() == qRound(240*dpr) && expected.height() == image.height()
                && expected.width() <= image.width();
            if (titleEvidence) {
                const QFontInfo font(label->property("font").value<QFont>());
                const QImage crop=image.copy(0,0,expected.width(),expected.height());
                QImage diff(crop.size(), QImage::Format_RGB32);
                QRect a,b;
                qint64 sum=0, count=0, lumaSum=0, maskIntersection=0, maskUnion=0;
                int maxError=0;
                for(int y=0;y<crop.height();++y) {
                    for(int x=0;x<crop.width();++x) {
                        const QColor got=crop.pixelColor(x,y), ref=expected.pixelColor(x,y);
                        // The inactive foreground is only 128 red; use a
                        // separate threshold above the measured background.
                        const int threshold=active ? 120 : 103;
                        const bool ga=got.red()>threshold, gb=ref.red()>threshold;
                        if(ga) a=a.united(QRect(x,y,1,1));
                        if(gb) b=b.united(QRect(x,y,1,1));
                        maskIntersection+=ga && gb; maskUnion+=ga || gb;
                        lumaSum+=qAbs(qGray(got.rgb())-qGray(ref.rgb()));
                        const int r=qAbs(got.red()-ref.red()),g=qAbs(got.green()-ref.green()),bl=qAbs(got.blue()-ref.blue());
                        sum+=r+g+bl; count+=3; maxError=qMax(maxError,qMax(r,qMax(g,bl)));
                        diff.setPixelColor(x,y,QColor(qMin(255,r*4),qMin(255,g*4),qMin(255,bl*4)));
                    }
                }
                const bool fontMatch=font.family().compare("Ubuntu",Qt::CaseInsensitive)==0 && font.bold();
                const bool written=diff.save(args.at(5));
                titleEvidence=fontMatch && !a.isEmpty() && !b.isEmpty() && written;
                qInfo()<<"title font"<<font.family()<<font.pointSizeF()<<font.pixelSize()<<"bold"<<font.bold()
                       <<"geometry"<<label->position()<<label->size();
                qInfo()<<"title glyph bounds Qt"<<a<<"GTK"<<b<<"ROI mean error"<<double(sum)/count
                       <<"max"<<maxError<<"evidence valid"<<titleEvidence;
                qInfo()<<"title luminance MAE"<<double(lumaSum)/(crop.width()*crop.height())
                       <<"glyph mask IoU"<<(maskUnion?double(maskIntersection)/maskUnion:0.0);
                // First typography baseline: record differences, no invented acceptance threshold.
            }
        }
        app.exit(geometry && paint && saved && scale && comparison && titleEvidence ? 0 : 4);
    });
    return app.exec();
}
