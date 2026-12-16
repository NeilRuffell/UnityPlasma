// Offscreen fixture for launcher virtual-desktop isolation.
// Loads the real StandaloneLauncher.qml/LauncherSurface.qml with a mock window
// backend that publishes KWin-shaped entries ("desktops", "onAllDesktops") and
// desktop state ("outputDesktops", "activeDesktop"), and a mock application
// catalog with custom pins. Reads the rendered tiles' markers and drives real
// pointer clicks. Evidence level: offscreen fixture; it does not exercise KWin.
#include <QGuiApplication>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QMimeData>
#include <QQmlContext>
#include <QQmlEngine>
#include <QQmlExpression>
#include <QQuickItem>
#include <QQuickView>
#include <QScreen>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTest>
#include <QVariantMap>
#include <cstdio>
#include <functional>

class MockWindows : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList entries READ entries NOTIFY entriesChanged)
    Q_PROPERTY(QVariantMap outputDesktops READ outputDesktops NOTIFY desktopStateChanged)
    Q_PROPERTY(QString activeDesktop READ activeDesktop NOTIFY desktopStateChanged)
public:
    QVariantList rows;
    QVariantMap outputs;
    QString active;
    QStringList requests;
    QList<QVariantList> spreads;
    QVariantList entries() const { return rows; }
    QVariantMap outputDesktops() const { return outputs; }
    QString activeDesktop() const { return active; }
    Q_INVOKABLE bool request(int key,const QString &action) { requests.append(QString::number(key)+":"+action); return true; }
    Q_INVOKABLE int spread(const QVariantList &keys) { spreads.append(keys); return 0; }
    void set(const QVariantList &r) { rows=r; emit entriesChanged(); }
    void desktop(const QVariantMap &o,const QString &a) { outputs=o; active=a; emit desktopStateChanged(); }
signals:
    void entriesChanged();
    void desktopStateChanged();
    void spreadFinished(int requestId,bool accepted);
};

class MockApplications : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList catalog READ catalog CONSTANT)
    Q_PROPERTY(QStringList pinIds READ pinIds NOTIFY pinsChanged)
public:
    QStringList pins{"org.kde.dolphin","firefox","org.kde.konsole"};
    QStringList launched;
    QVariantList catalog() const {
        QVariantList c;
        for (const auto &[id,name]:{std::pair{"org.kde.dolphin","Dolphin"},{"firefox","Firefox"},
                                     {"org.kde.konsole","Konsole"},{"org.kde.kate","Kate"},{"vlc","VLC"},{"gimp","GIMP"}})
            c.append(QVariantMap{{"identity",id},{"name",name},{"icon","application-x-executable"}});
        return c;
    }
    QStringList pinIds() const { return pins; }
    Q_INVOKABLE void launch(const QString &id) { launched.append(id); }
    Q_INVOKABLE void setPinned(const QString &,bool) {}
    Q_INVOKABLE void movePinTo(const QString &,int) {}
    Q_INVOKABLE void movePin(const QString &,int) {}
    Q_INVOKABLE void openTrash() {}
signals:
    void pinsChanged();
};

class MockDesktopFiles : public QObject {
    Q_OBJECT
public:
    QList<QUrl> trashed;
    Q_INVOKABLE void trashUrls(const QList<QUrl> &urls) { trashed=urls; }
};
namespace {
int failures=0;
void check(bool ok,const char *name,const QString &detail=QString())
{
    std::printf("%s %s %s\n",ok?"PASS":"FAIL",name,qPrintable(detail));
    if (!ok) ++failures;
}
QVariantMap win(int key,const QString &appId,const QStringList &desktops,bool all=false,bool active=false)
{
    return {{"key",key},{"uuid",QString("{00000000-0000-0000-0000-%1}").arg(key,12,10,QChar('0'))},
        {"caption",appId+" "+QString::number(key)},{"appId",appId},{"icon","application-x-executable"},
        {"geometry",QRect(200,100,400,300)},{"pid",1000+key},{"pin",QString()},{"menuService",""},{"menuPath",""},
        {"active",active},{"minimized",false},{"maximized",false},{"closable",true},
        {"minimizable",true},{"maximizable",true},{"fullscreen",false},{"movable",true},
        {"desktops",desktops},{"onAllDesktops",all || desktops.isEmpty()}};
}
void collect(QQuickItem *item,QList<QQuickItem*> &out)
{
    for (auto *child:item->childItems()) {
        if (child->property("markerCount").isValid() && child->property("tileId").isValid()) out.append(child);
        collect(child,out);
    }
}
}

int main(int argc,char **argv)
{
    QGuiApplication app(argc,argv);
    if (app.arguments().size()!=2) { std::fprintf(stderr,"usage: launcher-desktop-test LAUNCHER_UI_DIR\n"); return 2; }
    MockWindows windows; MockApplications applications; MockDesktopFiles desktopFiles;
    QQuickView view;
    auto *ctx=view.rootContext();
    ctx->setContextProperty("unityWindowBackend",&windows);
    ctx->setContextProperty("unityApplications",&applications);
    ctx->setContextProperty("unityDesktopFiles",&desktopFiles);
    ctx->setContextProperty("unityNativeActions",true);
    ctx->setContextProperty("unityWorkspaces",nullptr);
    ctx->setContextProperty("unityWorkspaceMenu",nullptr);
    ctx->setContextProperty("unityWallpaperController",nullptr);
    ctx->setContextProperty("unityDashWindow",nullptr);
    view.setResizeMode(QQuickView::SizeRootObjectToView);
    view.setSource(QUrl::fromLocalFile(app.arguments().at(1)+"/StandaloneLauncher.qml"));
    if (view.status()!=QQuickView::Ready || !view.rootObject()) { std::fprintf(stderr,"QML failed\n"); return 3; }
    view.resize(64,744);
    view.show();
    if (!QTest::qWaitForWindowExposed(&view)) return 4;
    QObject *root=view.rootObject();
    auto eval=[&](const QString &js){ QQmlExpression e(qmlContext(root),root,js); return e.evaluate(); };
    const QString output=eval("surface.Screen.name").toString();
    std::printf("INFO screen '%s' dpr %.2f\n",qPrintable(output),view.devicePixelRatio());
    check(!output.isEmpty(),"screen-named",output);

    const auto trashPos=QPoint(32,view.height()-32);
    auto dropUrls=[&](const QList<QUrl> &urls,Qt::DropActions actions) {
        QMimeData mime;mime.setUrls(urls);
        QDragEnterEvent enter(trashPos,actions,&mime,Qt::LeftButton,Qt::NoModifier);
        QCoreApplication::sendEvent(&view,&enter);
        QDropEvent drop(QPointF(trashPos),actions,&mime,Qt::LeftButton,Qt::NoModifier);
        QCoreApplication::sendEvent(&view,&drop);
        QTest::qWait(30);
        return drop.isAccepted();
    };
    const QList<QUrl> local{QUrl::fromLocalFile("/tmp/unityqt-test-not-real.txt")};
    check(dropUrls(local,Qt::MoveAction|Qt::CopyAction) && desktopFiles.trashed==local,
          "launcher-trash-dispatches-local-move");
    desktopFiles.trashed.clear();
    check(!dropUrls({QUrl("https://example.invalid/test")},Qt::MoveAction) && desktopFiles.trashed.isEmpty(),
          "launcher-trash-rejects-remote");
    check(!dropUrls(local,Qt::CopyAction) && desktopFiles.trashed.isEmpty(),"launcher-trash-rejects-copy-only");

    // Tile state as rendered: identity -> {markers, running, active}; pinned order.
    struct Tile { int markers=0; bool running=false,active=false,pinned=false; QQuickItem *item=nullptr; };
    auto tiles=[&]{
        QList<QQuickItem*> items; collect(view.contentItem(),items);
        QMap<QString,Tile> map; QStringList order;
        for (auto *t:items) {
            if (!t->isVisible()) continue;
            const QString pin=t->property("customPinIdentity").toString();
            const QString group=t->property("groupIdentity").toString();
            const QString id=pin.isEmpty() ? group : "pin:"+pin;
            if (id.isEmpty()) continue;
            map[id]={t->property("markerCount").toInt(),t->property("running").toBool(),t->property("active").toBool(),!pin.isEmpty(),t};
            if (!pin.isEmpty()) order.append(pin);
        }
        return std::pair{map,order};
    };
    auto describe=[&](const QMap<QString,Tile> &m){
        QStringList s; for (auto it=m.cbegin();it!=m.cend();++it) s<<it.key()+"="+QString::number(it.value().markers)+(it.value().active?"*":"");
        return s.join(' ');
    };
    // Expected: every pin present (markers may be 0); live groups exactly as listed.
    auto expect=[&](const char *name,const QMap<QString,int> &want,const QStringList &activeIds={}){
        const auto [m,order]=tiles();
        bool ok=order==applications.pins;
        for (auto it=want.cbegin();it!=want.cend();++it) ok=ok && m.contains(it.key()) && m[it.key()].markers==it.value()
            && m[it.key()].running==(it.value()>0);
        for (auto it=m.cbegin();it!=m.cend();++it) {
            if (!it.value().pinned && !want.contains(it.key())) ok=false; // stray live tile
            if (it.value().pinned && !want.contains(it.key()) && it.value().markers!=0) ok=false;
            if (it.value().active!=activeIds.contains(it.key())) ok=false;
        }
        check(ok,name,describe(m));
    };
    const QString D1="desk-1",D2="desk-2",D3="desk-3";
    QVariantList rows{
        win(1,"firefox",{D1}), win(2,"firefox",{D2},false,true), win(3,"firefox",{D1}),
        win(4,"org.kde.konsole",{D2}), win(5,"org.kde.kate",{D1}), win(6,"vlc",{},true),
        win(7,"gimp",{D1,D2}), win(8,"org.kde.dolphin",{D3})};
    windows.desktop({{output,D1}},D1);
    windows.set(rows);
    QTest::qWait(50);
    // Active window (key 2) is on D2: no active marker while D1 is shown.
    expect("d1-indicators",{{"pin:org.kde.dolphin",0},{"pin:firefox",2},{"pin:org.kde.konsole",0},
        {"app:org.kde.kate",1},{"app:vlc",1},{"app:gimp",1}});
    // Desktop switch: assert synchronously after the state notification, with no
    // event loop turn (no debounce between KWin's state and the indicators).
    windows.desktop({{output,D2}},D2);
    expect("d2-indicators-immediate",{{"pin:org.kde.dolphin",0},{"pin:firefox",1},{"pin:org.kde.konsole",1},
        {"app:vlc",1},{"app:gimp",1}},{"pin:firefox"});
    windows.desktop({{output,D3}},D3);
    expect("d3-indicators",{{"pin:org.kde.dolphin",1},{"app:vlc",1}});
    // Window moves between desktops (kate D1 -> D2) while D2 is shown, then back on D1.
    windows.desktop({{output,D2}},D2);
    rows[4]=win(5,"org.kde.kate",{D2}); windows.set(rows);
    expect("move-arrives",{{"pin:firefox",1},{"pin:org.kde.konsole",1},{"app:org.kde.kate",1},{"app:vlc",1},{"app:gimp",1}},{"pin:firefox"});
    windows.desktop({{output,D1}},D1);
    expect("move-leaves",{{"pin:firefox",2},{"app:vlc",1},{"app:gimp",1}});
    // Konsole set to all desktops (KWin: membership cleared plus on_all_desktops).
    rows[3]=win(4,"org.kde.konsole",{},true); windows.set(rows);
    expect("all-desktops",{{"pin:firefox",2},{"pin:org.kde.konsole",1},{"app:vlc",1},{"app:gimp",1}});
    // on_all_desktops state alone (membership not yet cleared) also counts everywhere.
    rows[3]=win(4,"org.kde.konsole",{D2},true); windows.set(rows);
    expect("all-desktops-state",{{"pin:firefox",2},{"pin:org.kde.konsole",1},{"app:vlc",1},{"app:gimp",1}});
    rows[3]=win(4,"org.kde.konsole",{D2}); windows.set(rows);
    expect("all-desktops-cleared",{{"pin:firefox",2},{"app:vlc",1},{"app:gimp",1}});
    // Per-output desktops: this output's own desktop wins over KWin's active one.
    windows.desktop({{output,D3},{"OTHER-1",D1}},D1);
    expect("per-output",{{"pin:org.kde.dolphin",1},{"app:vlc",1}});
    // No entry for this output: fall back to KWin's active desktop.
    windows.desktop({{"OTHER-1",D3}},D2);
    expect("active-fallback",{{"pin:firefox",1},{"pin:org.kde.konsole",1},{"app:org.kde.kate",1},{"app:vlc",1},{"app:gimp",1}},{"pin:firefox"});
    // No virtual desktop state at all: unfiltered (previous behaviour).
    windows.desktop({},QString());
    expect("no-desktop-state",{{"pin:org.kde.dolphin",1},{"pin:firefox",3},{"pin:org.kde.konsole",1},
        {"app:org.kde.kate",1},{"app:vlc",1},{"app:gimp",1}},{"pin:firefox"});
    // Evidence line content.
    windows.desktop({{output,D1}},D1);
    const auto evidence=QJsonDocument::fromJson(eval("surface.desktopEvidence()").toString().toUtf8()).object();
    check(evidence.value("desktop").toString()==D1 && evidence.value("windows").toInt()==4
          && evidence.value("groups").toObject().value("pin:firefox").toInt()==2,
          "evidence",QJsonDocument(evidence).toJson(QJsonDocument::Compact));
    QTest::qWait(50);

    // Interactions with real clicks. Firefox has two windows on D1 (keys 1,3):
    // a click spreads exactly those, not key 2 on D2.
    auto click=[&](const QString &id){
        const auto [m,order]=tiles();
        if (!m.contains(id)) return false;
        auto *t=m[id].item;
        const QPointF c=t->mapToScene(QPointF(t->width()/2,t->height()/2));
        QTest::mouseClick(&view,Qt::LeftButton,{},c.toPoint());
        QTest::qWait(60);
        return true;
    };
    windows.spreads.clear();
    click("pin:firefox");
    check(windows.spreads.size()==1 && windows.spreads[0]==QVariantList{1,3},"spread-current-desktop",
          windows.spreads.isEmpty()?QString("none"):QVariant(windows.spreads[0]).toStringList().join(','));
    QTest::keyClick(&view,Qt::Key_Escape); QTest::qWait(60);
    // Single window here (gimp, key 7): click activates it.
    windows.requests.clear();
    click("app:gimp");
    check(windows.requests==QStringList{"7:activate"},"single-activate",windows.requests.join(','));
    // Dolphin runs only on D3: the pinned tile stays and a click launches, as
    // for any pinned application with no window on this desktop.
    applications.launched.clear(); windows.requests.clear();
    click("pin:org.kde.dolphin");
    check(applications.launched==QStringList{"org.kde.dolphin"} && windows.requests.isEmpty(),"pinned-launch",
          applications.launched.join(','));
    // Konsole (D2 only) on D1: tile present, no markers, click launches.
    applications.launched.clear();
    click("pin:org.kde.konsole");
    check(applications.launched==QStringList{"org.kde.konsole"},"pinned-other-desktop-launch",applications.launched.join(','));

    std::printf("RESULT %s failures=%d\n",failures?"FAIL":"PASS",failures);
    return failures?1:0;
}

#include "launcher-desktop-test.moc"
