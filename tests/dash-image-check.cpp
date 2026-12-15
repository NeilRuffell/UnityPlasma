#include <QCoreApplication>
#include <QImage>
#include <QDir>
#include <QDebug>
#include <QtMath>
#include <algorithm>
#include <cmath>

int main(int argc,char **argv) {
    QCoreApplication app(argc,argv);
    if(app.arguments().size()!=2) return 2;
    const QDir dir(app.arguments().at(1));
    const QImage panel(dir.filePath("native-panel.png"));
    const QImage launcher(dir.filePath("native-launcher.png"));
    if(panel.isNull()||launcher.isNull()) {
        qCritical()<<"Missing native panel or launcher image";
        return 3;
    }
    // Derive the effective DPR from the independently captured 64-logical-px
    // launcher and use the panel/launcher extents as screen/work-area inputs.
    const double dpr=launcher.width()/64.0;
    const double logicalW=panel.width()/dpr;
    const double logicalH=launcher.height()/dpr;
    const QSize expected(qRound(std::min(900.0,std::max(280.0,logicalW-64))*dpr),
                         qRound(std::min(570.0,std::max(220.0,logicalH))*dpr));
    bool pass=true;
    for(const QString &state:{QStringLiteral("dash-browse"),QStringLiteral("dash-empty"),
                             QStringLiteral("dash-search")}) {
        const QImage image(dir.filePath(state+".png"));
        if(image.isNull()) {qCritical()<<state<<"missing";pass=false;continue;}
        const bool dimensions=std::abs(image.width()-expected.width())<=1 &&
                              std::abs(image.height()-expected.height())<=1;
        // Bottom padding contains backdrop only, well clear of the border.
        // Test nontransparent actual rendered pixels rather than QML properties.
        bool backdrop=true;
        for(double fraction:{.20,.50,.80}) {
            const QColor p=image.pixelColor(qBound(0,qRound(image.width()*fraction),image.width()-1),
                qBound(0,image.height()-qRound(10*dpr),image.height()-1));
            backdrop &= p.alpha()>=210 && std::abs(p.red()-51)<=5 &&
                std::abs(p.green()-40)<=5 && std::abs(p.blue()-48)<=5;
            qInfo()<<state<<"backdrop sample"<<p;
        }
        qInfo()<<state<<"actual"<<image.size()<<"expected"<<expected<<"DPR"<<dpr
               <<"geometry"<<dimensions<<"backdrop"<<backdrop;
        pass &= dimensions && backdrop;
    }
    const QImage a(dir.filePath("dash-browse.png")),b(dir.filePath("dash-empty.png")),c(dir.filePath("dash-search.png"));
    const bool stable=!a.isNull() && a.size()==b.size() && b.size()==c.size();
    qInfo()<<"stable dimensions"<<stable;
    return pass && stable ? 0 : 1;
}
