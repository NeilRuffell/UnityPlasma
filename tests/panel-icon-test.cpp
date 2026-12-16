// Offscreen fixture for the shared top-panel icon size.
// Loads the real StandalonePanel.qml/PanelSurface.qml with mock indicator and
// tray backends. Every indicator, tray and session icon must take its size from
// PanelSurface.panelIconSize (default 22 DIP, Unity 7.4.5
// PanelIndicatorEntryView.cpp), keep its aspect ratio and DPI scaling, and
// changing the size must not move hit areas, spacing or the panel height.
// Also checks clock, title and global-menu typography (docs/clock-typography.md).
// Evidence level: offscreen fixture, not a compositor or physical capture.
// Usage: panel-icon-test PANEL_UI_DIR [OUTPUT.png]
#include <QGuiApplication>
#include <QIcon>
#include <QImage>
#include <QQmlContext>
#include <QQuickItem>
#include <QQuickView>
#include <QTemporaryDir>
#include <QTest>
#include <QVariantMap>
#include <cmath>
#include <cstdio>

class MockMenu : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool popupVisible READ popupVisible CONSTANT)
    Q_PROPERTY(int openMenuId READ openMenuId CONSTANT)
public:
    bool popupVisible() const { return false; }
    int openMenuId() const { return -1; }
    Q_INVOKABLE bool openAt(const QVariant &,const QVariant & =QVariant(),const QVariant & =QVariant()) { return true; }
};

class MockList : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList items READ items CONSTANT)
    Q_PROPERTY(QVariantList entries READ items CONSTANT)
    Q_PROPERTY(bool panelDragAvailable READ no CONSTANT)
public:
    QVariantList rows;
    QVariantList items() const { return rows; }
    bool no() const { return false; }
    Q_INVOKABLE bool activate(const QString &,int,int) { return true; }
    Q_INVOKABLE bool secondary(const QString &,int,int) { return true; }
    Q_INVOKABLE bool scroll(const QString &,int,const QString &) { return true; }
};

class MockMenus : public QObject {
    Q_OBJECT
    Q_PROPERTY(int windowKey READ windowKey CONSTANT)
    Q_PROPERTY(QVariantList menus READ menus CONSTANT)
public:
    int windowKey() const { return 1; }
    QVariantList menus() const {
        return {QVariantMap{{"id",1},{"label","_File"},{"enabled",true}},
                QVariantMap{{"id",2},{"label","Edit"},{"enabled",true}},
                QVariantMap{{"id",3},{"label","Help"},{"enabled",false}}};
    }
};

namespace {
int failures=0;
void check(bool ok,const char *name,const QString &detail=QString())
{
    std::printf("%s %s %s\n",ok?"PASS":"FAIL",name,qPrintable(detail));
    if (!ok) ++failures;
}
QVariantMap trayRow(const QString &key,int pid,const QString &icon,const QString &source)
{
    return {{"key",key},{"pid",pid},{"iconName",icon},{"source",source},{"title",key},
        {"tooltipTitle",key},{"tooltipText",""},{"menuOnly",false},{"status","Active"}};
}
}

int main(int argc,char **argv)
{
    QGuiApplication app(argc,argv);
    const auto args=app.arguments();
    if (args.size()<2 || args.size()>3) { std::fprintf(stderr,"usage: panel-icon-test PANEL_UI_DIR [OUTPUT.png]\n"); return 2; }
    if (qEnvironmentVariableIsSet("UNITY_TEST_ICON_THEME")) QIcon::setThemeName(qEnvironmentVariable("UNITY_TEST_ICON_THEME"));
    // A 2:1 application pixmap checks aspect preservation independently of any icon theme.
    QTemporaryDir tmp;
    const QString wide=tmp.filePath("wide.png");
    QImage pix(48,24,QImage::Format_ARGB32); pix.fill(QColor(255,0,0));
    if (!tmp.isValid() || !pix.save(wide)) return 3;
    MockList windows, indicators, tray; MockMenu menus; MockMenus menuBackend;
    // One active window so the global menu shows (unityNativeActions false keeps it visible).
    windows.rows={QVariantMap{{"key",1},{"caption","Fixture"},{"pid",1001},{"geometry",QRect(64,24,200,150)},
        {"active",true},{"minimized",false},{"maximized",false},{"closable",true},{"minimizable",true},
        {"maximizable",true},{"fullscreen",false},{"movable",true}}};
    indicators.rows={QVariantMap{{"id","network"},{"icon","network-wired"},{"tip","Network"}},
                     QVariantMap{{"id","sound"},{"icon","audio-volume-high"},{"tip","Sound"}}};
    tray.rows={trayRow("themed",11,"preferences-system",""),
               trayRow("pixmap",12,"",QUrl::fromLocalFile(wide).toString())};
    QQuickView view;
    auto *ctx=view.rootContext();
    ctx->setContextProperty("unityWindowBackend",&windows);
    ctx->setContextProperty("unityMenuBackend",&menuBackend);
    ctx->setContextProperty("unityMenuPopup",&menus);
    ctx->setContextProperty("unityIndicators",&indicators);
    ctx->setContextProperty("unityIndicatorMenu",&menus);
    ctx->setContextProperty("unityTrayModel",&tray);
    ctx->setContextProperty("unityTrayMenu",&menus);
    ctx->setContextProperty("unitySessionMenu",&menus);
    ctx->setContextProperty("unityTrayPrimary",true);
    ctx->setContextProperty("unityNativeActions",false);
    view.setResizeMode(QQuickView::SizeRootObjectToView);
    view.setSource(QUrl::fromLocalFile(args.at(1)+"/StandalonePanel.qml"));
    if (view.status()!=QQuickView::Ready || !view.rootObject()) return 3;
    view.resize(1366,24);
    view.show();
    if (!QTest::qWaitForWindowExposed(&view)) return 4;
    QTest::qWait(300);
    QQuickItem *root=view.rootObject();
    const qreal dpr=view.devicePixelRatio();
    // Walk the visual item tree: Repeater delegates are not QObject children.
    auto icons=[&]{
        QList<QQuickItem*> out, todo{root};
        while (!todo.isEmpty()) {
            auto *i=todo.takeFirst();
            if (i->objectName()=="unityPanelIcon" && i->isVisible()) out.append(i);
            todo.append(i->childItems());
        }
        return out;
    };
    auto layout=[&]{ // geometry that must not depend on the icon size
        QStringList g{QString::number(root->height())};
        for (const char *slot : {"indicatorSlot","traySlot","sessionSlot","clockSlot"}) {
            auto *s=root->property(slot).value<QQuickItem*>();
            if (!s) return QStringList{"missing"};
            const QPointF p=s->mapToItem(root,QPointF());
            g << QStringLiteral("%1:%2,%3 %4x%5").arg(slot).arg(p.x()).arg(p.y()).arg(s->width()).arg(s->height());
        }
        for (auto *i : icons()) {
            auto *cell=i->parentItem();
            const QPointF p=cell->mapToItem(root,QPointF());
            g << QStringLiteral("cell:%1,%2 %3x%4").arg(p.x()).arg(p.y()).arg(cell->width()).arg(cell->height());
        }
        return g;
    };
    auto sizedAll=[&](int size){
        QStringList bad; const auto list=icons();
        for (auto *i : list) {
            const QPointF c=i->mapToItem(root,QPointF(i->width()/2,i->height()/2));
            if (i->width()!=size || i->height()!=size || qAbs(c.y()-root->height()/2)>0.5)
                bad << QStringLiteral("%1 %2x%3@%4").arg(i->metaObject()->className()).arg(i->width()).arg(i->height()).arg(c.y());
        }
        return std::pair<int,QStringList>(list.size(),bad);
    };

    const int def=root->property("panelIconSize").toInt();
    check(def==22,"default-22-dip",QString::number(def));
    // session + 2 indicators + themed tray (Kirigami) + pixmap tray (Image)
    auto [count,bad]=sizedAll(def);
    check(count==5,"all-panel-icons-found",QString::number(count));
    check(bad.isEmpty(),"all-icons-inherit-shared-size",bad.join("; "));
    check(root->height()==24,"panel-height-24",QString::number(root->height()));

    // Aspect ratio and DPI on the real rendered frame: the 2:1 pixmap fits the
    // 22 DIP box as 22x11 DIP, scaled by the device pixel ratio.
    const QImage frame=view.grabWindow();
    if (args.size()==3) frame.save(args.at(2));
    QQuickItem *pixItem=nullptr;
    for (auto *i : icons()) if (qobject_cast<QQuickItem*>(i) && i->property("fillMode").isValid() && !i->property("source").toString().isEmpty()
                                 && i->property("source").toString().endsWith("wide.png")) pixItem=i;
    check(pixItem,"pixmap-tray-icon-present");
    if (pixItem) {
        const QRectF r=pixItem->mapRectToItem(root,QRectF(0,0,pixItem->width(),pixItem->height()));
        const QRect pr(qFloor(r.x()*dpr),qFloor(r.y()*dpr),qCeil(r.width()*dpr)+1,qCeil(r.height()*dpr)+1);
        int x0=INT_MAX,y0=INT_MAX,x1=-1,y1=-1;
        for (int y=qMax(0,pr.top());y<=qMin(frame.height()-1,pr.bottom());++y)
            for (int x=qMax(0,pr.left());x<=qMin(frame.width()-1,pr.right());++x) {
                const QColor c=frame.pixelColor(x,y);
                if (c.red()>200 && c.green()<60 && c.blue()<60) { x0=qMin(x0,x); y0=qMin(y0,y); x1=qMax(x1,x); y1=qMax(y1,y); }
            }
        const int w=x1-x0+1, h=y1-y0+1;
        const QString d=QStringLiteral("%1x%2 px at DPR %3 (expected %4x%5)").arg(w).arg(h).arg(dpr).arg(22*dpr).arg(11*dpr);
        check(x1>=0 && qAbs(w-22*dpr)<=1.5 && qAbs(h-11*dpr)<=1.5,"pixmap-aspect-and-dpi",d);
    }
    // Themed icons: Kirigami renders within the shared box at device resolution.
    for (auto *i : icons()) {
        if (!i->property("paintedWidth").isValid()) continue;
        const qreal pw=i->property("paintedWidth").toReal(), ph=i->property("paintedHeight").toReal();
        const bool valid=i->property("valid").toBool();
        check(!valid || (pw<=def+0.5 && ph<=def+0.5 && pw>0 && ph>0),"themed-icon-within-box",
              QStringLiteral("%1 valid=%2 painted %3x%4").arg(i->property("source").toString()).arg(valid).arg(pw).arg(ph));
    }

    // Clock typography (Unity 7.4.5 indicator label): native family at Unity's
    // 11 pt regular, floor-centred top, four-sided 1 px #333 outline.
    auto *clock=root->property("clockSlot").value<QQuickItem*>();
    check(clock,"clock-present");
    if (clock) {
        const QFont f=clock->property("font").value<QFont>(), app=QGuiApplication::font();
        check(f.family()==app.family() && f.pointSizeF()==11 && f.weight()==QFont::Normal && !f.bold() && !f.italic(),
              "clock-native-family-unity-11pt-regular",QStringLiteral("%1 %2pt w%3 vs %4 %5pt w%6").arg(f.family()).arg(f.pointSizeF()).arg(f.weight())
                  .arg(app.family()).arg(app.pointSizeF()).arg(app.weight()));
        const qreal top=clock->mapToItem(root,QPointF()).y();
        check(top==std::floor((root->height()-clock->height())/2),"clock-top-floor-centred",
              QStringLiteral("y=%1 h=%2").arg(top).arg(clock->height()));
        QStringList outline;
        for (auto *c : clock->childItems())
            if (c->objectName()=="unityLabelOutline" && c->property("color").value<QColor>()==QColor("#333333")
                && c->property("text")==clock->property("text") && c->property("font")==clock->property("font") && c->z()<0)
                outline << QStringLiteral("%1,%2").arg(c->x()).arg(c->y());
        outline.sort();
        check(outline==QStringList({"-1,0","0,-1","0,1","1,0"}),"clock-outline-four-sides",outline.join(" "));
        // Rendered: light glyph pixels and dark outline pixels both present.
        const QRectF r=clock->mapRectToItem(root,QRectF(-1,-1,clock->width()+2,clock->height()+2));
        int light=0,dark=0;
        for (int y=qMax(0,qFloor(r.top()*dpr));y<qMin(frame.height(),qCeil(r.bottom()*dpr));++y)
            for (int x=qMax(0,qFloor(r.left()*dpr));x<qMin(frame.width(),qCeil(r.right()*dpr));++x) {
                const QColor c=frame.pixelColor(x,y);
                if (qAbs(c.red()-0xdf)<12 && qAbs(c.green()-0xdb)<12 && qAbs(c.blue()-0xd2)<12) ++light;
                if (c.red()<0x50 && c.green()<0x50 && c.blue()<0x50) ++dark;
            }
        check(light>0 && dark>0,"clock-rendered-with-outline",QStringLiteral("light=%1 dark=%2").arg(light).arg(dark));
    }

    // Global menu labels: Unity indicator-label font, centring and outline.
    {
        QList<QQuickItem*> labels, todo{root};
        while (!todo.isEmpty()) { auto *i=todo.takeFirst(); if (i->objectName()=="unityMenuLabel" && i->isVisible()) labels.append(i); todo.append(i->childItems()); }
        check(labels.size()==3,"menu-labels-present",QString::number(labels.size()));
        const QFont app=QGuiApplication::font();
        for (auto *l : labels) {
            const QFont f=l->property("font").value<QFont>();
            int outlines=0;
            for (auto *c : l->childItems())
                if (c->objectName()=="unityLabelOutline" && c->property("color").value<QColor>()==QColor("#333333")
                    && c->property("text")==l->property("text") && c->property("font")==l->property("font") && c->z()<0
                    && qAbs(c->x())+qAbs(c->y())==1) ++outlines;
            const qreal top=l->mapToItem(root,QPointF()).y();
            check(f.family()==app.family() && f.pointSizeF()==11 && f.weight()==QFont::Normal && !f.italic()
                  && outlines==4 && top==std::floor((root->height()-l->height())/2) && l->x()==6
                  && l->parentItem()->width()==l->implicitWidth()+12,
                  "menu-label-unity-typography",QStringLiteral("%1 %2pt w%3 outlines=%4 y=%5")
                  .arg(l->property("text").toString()).arg(f.pointSizeF()).arg(f.weight()).arg(outlines).arg(top));
        }
        if (!labels.isEmpty()) {
            const QRectF r=labels.first()->mapRectToItem(root,QRectF(-1,-1,labels.first()->width()+2,labels.first()->height()+2));
            int dark=0;
            for (int y=qMax(0,qFloor(r.top()*dpr));y<qMin(frame.height(),qCeil(r.bottom()*dpr));++y)
                for (int x=qMax(0,qFloor(r.left()*dpr));x<qMin(frame.width(),qCeil(r.right()*dpr));++x) {
                    const QColor c=frame.pixelColor(x,y);
                    if (c.red()<0x50 && c.green()<0x50 && c.blue()<0x50) ++dark;
                }
            check(dark>0,"menu-label-rendered-outline",QStringLiteral("dark=%1").arg(dark));
        }
    }

    // Title (Unity 7.4.5 titlebar-font 'Ubuntu Bold 11'): native family, 11 pt bold.
    QQuickItem *title=nullptr;
    { QList<QQuickItem*> todo{root}; while (!todo.isEmpty()) { auto *i=todo.takeFirst();
        if (i->objectName()=="titleLabel") title=i; todo.append(i->childItems()); } }
    check(title,"title-present");
    if (title) {
        const QFont f=title->property("font").value<QFont>(), app=QGuiApplication::font();
        check(f.family()==app.family() && f.pointSizeF()==11 && f.weight()==QFont::Bold && !f.italic(),
              "title-native-family-unity-11pt-bold",QStringLiteral("%1 %2pt w%3").arg(f.family()).arg(f.pointSizeF()).arg(f.weight()));
    }

    // Changing the single property resizes every icon and nothing else.
    const QStringList before=layout();
    for (int size : {16,24,22}) {
        root->setProperty("panelIconSize",size);
        QTest::qWait(50);
        auto [n,b]=sizedAll(size);
        check(n==5 && b.isEmpty(),"icons-follow-shared-size",QStringLiteral("%1: %2").arg(size).arg(b.join("; ")));
        check(layout()==before,"layout-independent-of-icon-size",QString::number(size));
    }
    std::printf("RESULT %s failures=%d dpr=%.2f\n",failures?"FAIL":"PASS",failures,dpr);
    return failures?1:0;
}

#include "panel-icon-test.moc"
