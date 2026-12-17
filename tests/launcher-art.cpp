// Source-derived static fixture compositor. Unity IconRenderer.cpp and
// LauncherIcon.cpp define the modulation and average-color rules.
#include <QGuiApplication>
#include <QIcon>
#include <QImage>
#include <QImageReader>
#include <QPainter>
#include <QDir>
#include <QDebug>
#include <QColor>
#include <QStandardPaths>
#include <QtMath>
#include <algorithm>

static QImage load(const QDir &dir, const QString &base, QSize size) {
    for (const QString &ext : {QStringLiteral(".svg"), QStringLiteral(".png")}) {
        const auto path=dir.filePath(base+ext);
        if(!QFileInfo::exists(path)) continue;
        QImageReader reader(path);
        reader.setScaledSize(size);
        auto im=reader.read();
        if(!im.isNull()) return im.convertToFormat(QImage::Format_ARGB32);
    }
    return {};
}
static QImage modulate(QImage im, QColor tint, double opacity) {
    for(int y=0;y<im.height();++y)
        for(int x=0;x<im.width();++x) {
            QColor p=im.pixelColor(x,y);
            im.setPixelColor(x,y,QColor(qRound(p.red()*tint.redF()),
                qRound(p.green()*tint.greenF()),qRound(p.blue()*tint.blueF()),qRound(p.alpha()*opacity)));
        }
    return im;
}
static QColor averageColor(const QImage &im) {
    double r=0,g=0,b=0,total=0;
    for(int y=0;y<im.height();++y)
        for(int x=0;x<im.width();++x) {
            const QColor p=im.pixelColor(x,y);
            const double sat=(std::max({p.red(),p.green(),p.blue()})-std::min({p.red(),p.green(),p.blue()}))/255.0;
            const double relevance=.1+.9*p.alphaF()*sat;
            r+=int(p.red()*relevance); g+=int(p.green()*relevance); b+=int(p.blue()*relevance);
            total+=relevance*255;
        }
    QColor c=QColor::fromRgbF(r/total,g/total,b/total);
    return QColor::fromHsvF(c.hsvHueF(),c.hsvSaturationF()>.15 ? .65 : c.hsvSaturationF(),.90);
}
static QColor mix(QColor a,QColor b,double t) {
    return QColor::fromRgbF(a.redF()*(1-t)+b.redF()*t,a.greenF()*(1-t)+b.greenF()*t,a.blueF()*(1-t)+b.blueF()*t);
}
static QColor multiply(QColor a,double k) {
    return QColor::fromRgbF(a.redF()*k,a.greenF()*k,a.blueF()*k);
}
int main(int argc,char **argv) {
    QGuiApplication app(argc,argv);
    if(app.arguments().size()!=3) return 2;
    const QDir dir(app.arguments().at(1));
    QIcon::setThemeName(app.arguments().at(2));
    QIcon::setFallbackThemeName("breeze");
    QStringList search=QIcon::themeSearchPaths();
    for(const auto &p:QStandardPaths::standardLocations(QStandardPaths::GenericDataLocation))
        if(!search.contains(p+"/icons")) search.append(p+"/icons");
    if(!search.contains("/usr/share/pixmaps")) search.append("/usr/share/pixmaps");
    QIcon::setThemeSearchPaths(search);
    qInfo()<<"fixture icon theme"<<QIcon::themeName()<<"fallback"<<QIcon::fallbackThemeName();
    const auto back=load(dir,"launcher_icon_back_54",{108,108});
    const auto edge=load(dir,"launcher_icon_edge_54",{108,108});
    const auto shine=load(dir,"launcher_icon_shine_54",{108,108});
    const auto shadow=load(dir,"launcher_icon_shadow_62",{124,124});
    if(back.isNull()||edge.isNull()||shine.isNull()||shadow.isNull()) {qCritical()<<"Missing tile layer";return 3;}
    struct Entry {const char *id;const char *name;bool running;bool system;bool neutral;};
    const Entry entries[]={
        {"dash","",false,true,true},{"files","system-file-manager",true,false,false},
        {"firefox","firefox",true,false,false},{"terminal","utilities-terminal",false,false,false},
        {"settings","preferences-system",false,false,false},{"trash","user-trash",false,false,true}
    };
    // Fixed provisional background from preceding fixture. Color normalization
    // follows Launcher::FullySaturateColor; wallpaper tracking is not implemented.
    const QColor launcher=QColor::fromRgbF(1.0,48.0/59.0,55.0/59.0);
    const QColor white=Qt::white;
    for(const auto &e:entries) {
        QImage icon;
        if(e.system) icon=load(dir,"launcher_bfb",{96,96});
        else {
            QIcon qi=QIcon::fromTheme(QString::fromLatin1(e.name));
            if(qi.isNull() && QString::fromLatin1(e.id)=="firefox") qi=QIcon("/usr/share/pixmaps/firefox.png");
            icon=qi.pixmap(96,96).toImage().convertToFormat(QImage::Format_ARGB32);
        }
        if(icon.isNull()) {qCritical()<<"Missing fixture icon"<<e.name;return 4;}
        bool visible=false;
        for(int y=0;y<icon.height()&&!visible;++y) for(int x=0;x<icon.width();++x)
            if(icon.pixelColor(x,y).alpha()>32){visible=true;break;}
        if(!visible) {qCritical()<<"Empty fixture icon"<<e.id;return 5;}
        // Generate both states for each application pin, retaining old fixture name.
        for (bool running : {false,true}) {
        const bool colored=e.neutral||!running;
        const QColor bg=colored?white:averageColor(icon);
        const QColor bgTint=colored?multiply(launcher,.7):white;
        const double intensity=(e.system||running)?.9:0;
        QColor edgeTint=mix(white,bg,intensity);
        if(colored) {
            const QColor m=mix(launcher,white,e.system?.2:.16);
            edgeTint=QColor::fromRgbF(edgeTint.redF()*m.redF(),edgeTint.greenF()*m.greenF(),edgeTint.blueF()*m.blueF());
        }
        QImage tile(124,124,QImage::Format_ARGB32_Premultiplied);
        tile.fill(Qt::transparent);
        QPainter p(&tile);
        p.drawImage(0,0,modulate(shadow,multiply(bgTint,.3),.6));
        if(intensity>0) {
            const QColor t=QColor::fromRgbF(bg.redF()*bgTint.redF(),bg.greenF()*bgTint.greenF(),bg.blueF()*bgTint.blueF());
            p.drawImage(8,8,modulate(back,t,intensity));
        }
        p.drawImage(8,8,modulate(edge,edgeTint,1));
        // Live Trash: the same tile without its icon; the shell draws the
        // theme's user-trash / user-trash-full icon and the shine on top.
        if(QString::fromLatin1(e.id)=="trash" && running==e.running && !tile.save(dir.filePath("tile-trash-shell.png"))) return 6;
        p.drawImage(14,14,icon.scaled(96,96,Qt::KeepAspectRatio,Qt::SmoothTransformation));
        p.drawImage(8,8,shine);
        p.end();
        const QString id=QString::fromLatin1(e.id);
        const QString state=running?"-running":"-stopped";
        if(!tile.save(dir.filePath("tile-"+id+state+".png"))) return 6;
        if(running==e.running && (!tile.save(dir.filePath("tile-"+id+".png"))||!icon.save(dir.filePath("icon-"+id+".png")))) return 6;
        qInfo()<<id<<state<<"background"<<bg.name()<<"intensity"<<intensity<<"icon"<<icon.size();
        }
    }
    // Neutral running shell for arbitrary live tasks; icon is provided by TaskManager.
    QImage shell(124,124,QImage::Format_ARGB32_Premultiplied);
    shell.fill(Qt::transparent);
    QPainter p(&shell);
    p.drawImage(0,0,modulate(shadow,Qt::black,.6));
    p.drawImage(8,8,modulate(back,multiply(launcher,.7),.9));
    p.drawImage(8,8,modulate(edge,mix(launcher,white,.2),1));
    p.end();
    if (!shell.save(dir.filePath("tile-live-shell.png"))) return 6;
    return 0;
}
