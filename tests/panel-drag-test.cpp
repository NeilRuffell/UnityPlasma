// Offscreen fixture for the maximized-window panel drag gesture.
// Loads the real StandalonePanel.qml/PanelSurface.qml with mock native
// backends and drives synthetic pointer events through QQuickWindow.
// Evidence level: offscreen fixture. It verifies eligibility, exclusions,
// thresholds, dispatch and QML grab cleanup; it does not exercise KWin.
#include <QGuiApplication>
#include <QQmlContext>
#include <QQmlExpression>
#include <QQuickItem>
#include <QQuickView>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTest>
#include <QVariantMap>
#include <cstdio>

class MockWindows : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList entries READ entries NOTIFY entriesChanged)
    Q_PROPERTY(bool panelDragAvailable READ panelDragAvailable NOTIFY panelDragAvailableChanged)
public:
    QVariantList rows;
    bool available=true;
    QList<int> moves;
    QStringList requests;
    QVariantList entries() const { return rows; }
    bool panelDragAvailable() const { return available; }
    Q_INVOKABLE bool beginPanelMove(int key) { moves.append(key); return true; }
    Q_INVOKABLE bool request(int key,const QString &action) { requests.append(QString::number(key)+":"+action); return true; }
    void set(const QVariantList &r) { rows=r; emit entriesChanged(); }
    void setAvailable(bool a) { available=a; emit panelDragAvailableChanged(); }
signals:
    void entriesChanged();
    void panelDragAvailableChanged();
};

class MockMenus : public QObject {
    Q_OBJECT
    Q_PROPERTY(int windowKey READ windowKey NOTIFY changed)
    Q_PROPERTY(QVariantList menus READ menus NOTIFY changed)
public:
    int key=-1;
    QVariantList list;
    int windowKey() const { return key; }
    QVariantList menus() const { return list; }
    void set(int k,const QVariantList &m) { key=k; list=m; emit changed(); }
signals:
    void changed();
};

class MockPopup : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool popupVisible READ popupVisible CONSTANT)
    Q_PROPERTY(int openMenuId READ openMenuId CONSTANT)
public:
    QStringList opened;
    bool popupVisible() const { return false; }
    int openMenuId() const { return -1; }
    Q_INVOKABLE bool openAt(const QVariant &a,const QVariant &b=QVariant(),const QVariant &c=QVariant()) {
        opened.append(a.toString()+"/"+b.toString()+"/"+c.toString()); return true;
    }
};

class MockIndicators : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList items READ items CONSTANT)
public:
    QVariantList items() const {
        return {QVariantMap{{"id","network"},{"icon","network-wired"},{"tip","Network"}}};
    }
};

class MockTray : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList items READ items CONSTANT)
public:
    QStringList activated;
    QVariantList items() const {
        return {QVariantMap{{"key","tray-1"},{"pid",4242},{"iconName","audio-volume-high"},{"source",""},
            {"title","Tray"},{"tooltipTitle","Tray"},{"tooltipText",""},{"menuOnly",false},{"status","Active"}}};
    }
    Q_INVOKABLE bool activate(const QString &k,int,int) { activated.append(k); return true; }
    Q_INVOKABLE bool secondary(const QString &,int,int) { return true; }
    Q_INVOKABLE bool scroll(const QString &,int,const QString &) { return true; }
};

namespace {
int failures=0;
void check(bool ok,const char *name,const QString &detail=QString())
{
    std::printf("%s %s %s\n",ok?"PASS":"FAIL",name,qPrintable(detail));
    if (!ok) ++failures;
}
QVariantMap row(int key,bool maximized=true,bool fullscreen=false,bool movable=true,bool active=true)
{
    return {{"key",key},{"uuid","{00000000-0000-0000-0000-00000000000"+QString::number(key)+"}"},
        {"caption","Fixture "+QString::number(key)},{"appId","fixture"},{"icon","application-x-executable"},
        {"geometry",QRect(64,24,200,150)},{"pid",1000+key},{"menuService",""},{"menuPath",""},
        {"active",active},{"minimized",false},{"maximized",maximized},{"closable",true},
        {"minimizable",true},{"maximizable",true},{"fullscreen",fullscreen},{"movable",movable}};
}
}

int main(int argc,char **argv)
{
    QGuiApplication app(argc,argv);
    if (app.arguments().size()!=2) { std::fprintf(stderr,"usage: panel-drag-test PANEL_UI_DIR\n"); return 2; }
    MockWindows windows; MockMenus menus; MockPopup popup,indicatorMenu,trayMenu,sessionMenu;
    MockIndicators indicators; MockTray tray;
    QQuickView view;
    auto *ctx=view.rootContext();
    ctx->setContextProperty("unityWindowBackend",&windows);
    ctx->setContextProperty("unityMenuBackend",&menus);
    ctx->setContextProperty("unityMenuPopup",&popup);
    ctx->setContextProperty("unityIndicators",&indicators);
    ctx->setContextProperty("unityIndicatorMenu",&indicatorMenu);
    ctx->setContextProperty("unityTrayModel",&tray);
    ctx->setContextProperty("unityTrayMenu",&trayMenu);
    ctx->setContextProperty("unitySessionMenu",&sessionMenu);
    ctx->setContextProperty("unityTrayPrimary",true);
    ctx->setContextProperty("unityNativeActions",false); // deterministic menu visibility
    view.setResizeMode(QQuickView::SizeRootObjectToView);
    view.setSource(QUrl::fromLocalFile(app.arguments().at(1)+"/StandalonePanel.qml"));
    if (view.status()!=QQuickView::Ready || !view.rootObject()) return 3;
    view.resize(1366,24);
    view.show();
    if (!QTest::qWaitForWindowExposed(&view)) return 4;
    QObject *root=view.rootObject();
    auto eval=[&](const QString &js){ QQmlExpression e(ctx,root,js); return e.evaluate(); };
    auto point=[&](const QString &js){
        const auto o=QJsonDocument::fromJson(eval(js).toString().toUtf8()).object();
        return o.isEmpty()?QPoint(-1,-1):QPoint(o.value("x").toInt(),o.value("y").toInt());
    };
    auto settle=[&]{ QTest::qWait(30); };
    // Press, move inside the panel past the threshold, then leave it downwards.
    auto drag=[&](QPoint from,Qt::MouseButton b=Qt::LeftButton,bool leave=true){
        QTest::mouseMove(&view,from); settle();
        QTest::mousePress(&view,b,{},from); settle();
        QTest::mouseMove(&view,from+QPoint(30,4)); settle();
        if (leave) { QTest::mouseMove(&view,from+QPoint(40,60)); settle(); QTest::mouseMove(&view,from+QPoint(60,140)); settle(); }
        QTest::mouseRelease(&view,b,{},leave?from+QPoint(60,140):from+QPoint(30,4)); settle();
    };
    auto evidence=[&]{ return QJsonDocument::fromJson(eval("panelDragEvidence()").toString().toUtf8()).object(); };
    auto reset=[&]{ windows.moves.clear(); windows.requests.clear(); popup.opened.clear();
        indicatorMenu.opened.clear(); tray.activated.clear(); sessionMenu.opened.clear(); };

    windows.set({row(1)});
    settle();
    const QPoint title=point("fixturePanelDragPoint()");
    check(title.x()>0,"eligible-point-without-menus",eval("fixturePanelDragPoint()").toString());

    reset(); drag(title);
    check(windows.moves==QList<int>{1},"eligible-maximized-drag-dispatches-once",QString::number(windows.moves.size()));
    const auto e1=evidence();
    check(!e1.value("pressed").toBool() && !e1.value("armed").toBool(),"pressed-state-cleared-after-dispatch",QJsonDocument(e1).toJson(QJsonDocument::Compact));

    reset(); drag(title);
    check(windows.moves==QList<int>{1},"repeated-gesture-dispatches-again");

    // Real compositor behaviour: once KWin's move starts, the panel gets a
    // pointer leave and never the release. The next gesture must still work.
    auto heldDrag=[&](QPoint from){
        QTest::mouseMove(&view,from); settle();
        QTest::mousePress(&view,Qt::LeftButton,{},from); settle();
        QTest::mouseMove(&view,from+QPoint(30,4)); settle();
        QTest::mouseMove(&view,from+QPoint(40,60)); settle();
        QTest::mouseMove(&view,from+QPoint(60,140)); settle();
    };
    reset(); heldDrag(title);
    const auto held=evidence();
    check(windows.moves==QList<int>{1} && !held.value("pressed").toBool(),"no-release-grab-dropped",QJsonDocument(held).toJson(QJsonDocument::Compact));
    reset(); heldDrag(title);
    check(windows.moves==QList<int>{1},"no-release-next-gesture-dispatches",QString::number(windows.moves.size()));
    QTest::mouseRelease(&view,Qt::LeftButton,{},title+QPoint(60,140)); settle();

    reset(); QTest::mouseClick(&view,Qt::LeftButton,{},title); settle();
    check(windows.moves.isEmpty(),"ordinary-click-no-move");

    reset(); drag(title,Qt::LeftButton,false);
    check(windows.moves.isEmpty(),"drag-inside-panel-no-move","Unity starts the move only after leaving the panel");

    reset(); QTest::mousePress(&view,Qt::LeftButton,{},title); settle();
    QTest::mouseMove(&view,title+QPoint(2,1)); settle();
    QTest::mouseRelease(&view,Qt::LeftButton,{},title+QPoint(2,1)); settle();
    check(windows.moves.isEmpty(),"below-threshold-no-move");

    reset(); drag(title,Qt::RightButton); drag(title,Qt::MiddleButton);
    check(windows.moves.isEmpty(),"non-primary-buttons-no-move");

    for (const auto &[name,r] : {std::pair{"non-maximized-no-move",row(1,false)},std::pair{"fullscreen-no-move",row(1,true,true)},
                                 std::pair{"non-movable-no-move",row(1,true,false,false)},std::pair{"inactive-no-move",row(1,true,false,true,false)}}) {
        windows.set({r}); settle(); reset(); drag(title);
        check(windows.moves.isEmpty(),name);
    }
    windows.set({row(1)}); windows.setAvailable(false); settle(); reset(); drag(title);
    check(windows.moves.isEmpty(),"plugin-unavailable-no-move","no request_move fallback");
    windows.setAvailable(true); settle();

    // Active target changes between press and leaving the panel.
    reset(); QTest::mouseMove(&view,title); QTest::mousePress(&view,Qt::LeftButton,{},title); settle();
    QTest::mouseMove(&view,title+QPoint(30,4)); settle();
    windows.set({row(1,true,false,true,false),row(2)}); settle();
    QTest::mouseMove(&view,title+QPoint(40,80)); settle();
    QTest::mouseRelease(&view,Qt::LeftButton,{},title+QPoint(40,80)); settle();
    check(windows.moves.isEmpty(),"active-target-changed-no-move");
    check(!evidence().value("armed").toBool(),"target-change-cleared");

    // Target disappears mid-gesture.
    windows.set({row(1)}); settle(); reset();
    QTest::mouseMove(&view,title); QTest::mousePress(&view,Qt::LeftButton,{},title); settle();
    QTest::mouseMove(&view,title+QPoint(30,4)); settle();
    windows.set({}); settle();
    QTest::mouseMove(&view,title+QPoint(40,80)); settle();
    QTest::mouseRelease(&view,Qt::LeftButton,{},title+QPoint(40,80)); settle();
    check(windows.moves.isEmpty(),"target-closed-no-move");

    // Menus present: entries (enabled and disabled) are excluded.
    windows.set({row(1)});
    menus.set(1,{QVariantMap{{"id",11},{"label","_File"},{"enabled",true}},QVariantMap{{"id",12},{"label","_Edit"},{"enabled",false}}});
    settle();
    const QPoint file=point("fixtureMenuPoint(1001,'File')"), edit=point("fixtureMenuPoint(1001,'Edit')");
    const QPoint afterMenus=point("fixturePanelDragPoint()");
    check(file.x()>0 && edit.x()>0 && afterMenus.x()>edit.x(),"menu-layout-and-grab-area",
          QString("file %1 edit %2 grab %3").arg(file.x()).arg(edit.x()).arg(afterMenus.x()));
    reset(); drag(file);
    check(windows.moves.isEmpty(),"global-menu-entry-excluded");
    reset(); drag(edit);
    check(windows.moves.isEmpty(),"disabled-menu-entry-excluded");
    reset(); QTest::mouseClick(&view,Qt::LeftButton,{},file); settle();
    check(popup.opened.size()==1 && popup.opened.first().startsWith("1/11"),"global-menu-click-regression",popup.opened.join(","));
    reset(); drag(afterMenus);
    check(windows.moves==QList<int>{1},"grab-area-right-of-menus-dispatches");

    // Window controls (visible with menus) are excluded.
    const QPoint controls=point("JSON.stringify({x:Math.round(controlsItem.x+8),y:12})");
    check(eval("controlsVisible").toBool(),"window-controls-visible");
    reset(); drag(controls);
    check(windows.moves.isEmpty(),"window-controls-excluded");

    // Indicator, tray, clock and session areas are excluded.
    const QPoint indicator=point("JSON.stringify((p=>({x:Math.round(p.x),y:12}))(indicatorSlot.mapToItem(null,12,12)))");
    const QPoint trayIcon=point("fixtureTrayPoint(4242)");
    const QPoint session=point("fixtureSessionPoint()");
    const QPoint clock=point("JSON.stringify((p=>({x:Math.round(p.x),y:12}))(clockSlot.mapToItem(null,4,12)))");
    for (const auto &[name,p] : {std::pair{"indicator-excluded",indicator},std::pair{"tray-excluded",trayIcon},
                                 std::pair{"session-excluded",session},std::pair{"clock-excluded",clock}}) {
        reset(); drag(p);
        check(p.x()>0 && windows.moves.isEmpty(),name,QString::number(p.x()));
    }
    reset(); QTest::mouseClick(&view,Qt::LeftButton,{},indicator); settle();
    check(indicatorMenu.opened.size()==1 && indicatorMenu.opened.first().startsWith("network"),"indicator-click-regression",indicatorMenu.opened.join(","));
    reset(); QTest::mouseClick(&view,Qt::LeftButton,{},trayIcon); settle();
    check(tray.activated==QStringList{"tray-1"},"tray-click-regression",tray.activated.join(","));
    const auto e2=evidence();
    check(!e2.value("pressed").toBool() && !e2.value("suspended").toBool(),"no-stuck-panel-state",QJsonDocument(e2).toJson(QJsonDocument::Compact));
    std::printf("RESULT %s failures=%d dpr=%.2f\n",failures?"FAIL":"PASS",failures,view.devicePixelRatio());
    return failures?1:0;
}

#include "panel-drag-test.moc"
