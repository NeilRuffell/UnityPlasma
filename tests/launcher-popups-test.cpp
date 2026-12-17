// Offscreen qualification of the Unity launcher tooltip/quicklist popups.
//
// Sections (evidence level: offscreen fixture + private session bus; KWin
// placement is covered separately by tools/cloud-verify/nested-launcher-popups.sh):
//   geometry   Tooltip/QuicklistView layout and screen-edge displacement against
//              Unity 7.4.5 values; procedural chrome rendered at 1, 1.25, 1.5,
//              1.75 and 2 DPR (PNG evidence written to OUT).
//   content    ApplicationLauncherIcon::GetMenus order, toggles, quit
//              replacement and separator rules.
//   actions    Desktop-entry actions discovered through KService and executed
//              through KIO::ApplicationLauncherJob (a marker file proves it).
//   pins       Persistent pin management through the real ApplicationCatalog.
//   exporter   com.canonical.Unity.LauncherEntry + D-BusMenu lifecycle with a
//              second bus connection acting as the application.
//   launcher   The real StandaloneLauncher.qml/LauncherSurface.qml with the
//              real LauncherPopupHost: hover tooltips, right-click quicklists,
//              window selection, pin and quit routing, per-desktop filtering,
//              keyboard and pointer interaction, dismissal.
// Usage: launcher-popups-test LAUNCHER_UI_DIR OUT_DIR FIXTURE_DESKTOP_ID MARKER
#include <QApplication>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QDBusMetaType>
#include <QDBusObjectPath>
#include <QDBusVariant>
#include <QDBusVirtualObject>
#include <QCursor>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMouseEvent>
#include <QPainter>
#include <QQmlContext>
#include <QQmlEngine>
#include <QQmlExpression>
#include <QQuickItem>
#include <QQuickView>
#include <QIcon>
#include <QScreen>
#include <QSettings>
#include <QStandardPaths>
#include <QTest>
#include <QVariantMap>
#include <cmath>
#include <cstdio>
#include <functional>
#include "application-catalog.h"
#include "launcher-popups.h"
#include "unity-popup.h"

using UnityPopup::Item;

namespace {
int failures=0;
void check(bool ok,const char *name,const QString &detail=QString())
{
    std::printf("%s %s %s\n",ok?"PASS":"FAIL",name,qPrintable(detail));
    std::fflush(stdout);
    if (!ok) ++failures;
}
bool waitFor(const std::function<bool()> &condition,int ms=3000)
{
    QElapsedTimer t; t.start();
    while (!condition() && t.elapsed()<ms) QTest::qWait(20);
    return condition();
}
QString keys(const QList<Item> &items)
{
    QStringList out;
    for (const auto &i:items) out.append(i.kind==Item::Separator ? QStringLiteral("-") : i.key);
    return out.join(' ');
}
int indexOfKey(const QList<Item> &items,const QString &key)
{
    for (int i=0;i<items.size();++i) if (items[i].key==key) return i;
    return -1;
}
QString str(const QRect &r) { return QStringLiteral("%1,%2 %3x%4").arg(r.x()).arg(r.y()).arg(r.width()).arg(r.height()); }
QString str(const QPoint &p) { return QStringLiteral("%1,%2").arg(p.x()).arg(p.y()); }
}

// --- D-BusMenu exporter used as the "application" ---------------------------
struct MenuNode {
    int id=0;
    QVariantMap properties;
    QList<QDBusVariant> children;
};
Q_DECLARE_METATYPE(MenuNode)
QDBusArgument &operator<<(QDBusArgument &arg,const MenuNode &node)
{
    arg.beginStructure();
    arg<<node.id<<node.properties;
    arg.beginArray(qMetaTypeId<QDBusVariant>());
    for (const auto &c:node.children) arg<<c;
    arg.endArray();
    arg.endStructure();
    return arg;
}
const QDBusArgument &operator>>(const QDBusArgument &arg,MenuNode &node)
{
    arg.beginStructure();
    arg>>node.id>>node.properties;
    arg.beginArray();
    while (!arg.atEnd()) {QDBusVariant v;arg>>v;node.children.append(v);}
    arg.endArray();
    arg.endStructure();
    return arg;
}

class MenuExporter final : public QDBusVirtualObject {
public:
    QList<QVariantMap> rows;   // each: id + dbusmenu properties
    QList<int> events;
    uint revision=1;
    QString introspect(const QString &) const override { return {}; }
    bool handleMessage(const QDBusMessage &message,const QDBusConnection &connection) override
    {
        if (message.interface()!=QStringLiteral("com.canonical.dbusmenu")) return false;
        if (message.member()==QStringLiteral("GetLayout")) {
            MenuNode root;
            root.properties.insert("children-display","submenu");
            for (const auto &row:rows) {
                MenuNode child;
                child.id=row.value("id").toInt();
                child.properties=row;
                child.properties.remove("id");
                root.children.append(QDBusVariant(QVariant::fromValue(child)));
            }
            connection.send(message.createReply({QVariant::fromValue(revision),QVariant::fromValue(root)}));
            return true;
        }
        if (message.member()==QStringLiteral("Event")) {
            const auto args=message.arguments();
            if (args.size()==4 && args.at(1).toString()==QStringLiteral("clicked")) events.append(args.at(0).toInt());
            connection.send(message.createReply());
            return true;
        }
        if (message.member()==QStringLiteral("AboutToShow")) {
            connection.send(message.createReply(QVariantList{false}));
            return true;
        }
        return false;
    }
};

// --- launcher mocks (same shapes as tests/launcher-desktop-test.cpp) --------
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
    QVariantList entries() const { return rows; }
    QVariantMap outputDesktops() const { return outputs; }
    QString activeDesktop() const { return active; }
    Q_INVOKABLE bool request(int key,const QString &action) { requests.append(QString::number(key)+":"+action); return true; }
    Q_INVOKABLE int spread(const QVariantList &) { return 0; }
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
    QStringList pins{"org.kde.dolphin","org.kde.konsole"};
    QStringList pinCalls,launched;
    QVariantList catalog() const {
        QVariantList c;
        for (const auto &[id,name]:{std::pair{"org.kde.dolphin","Dolphin"},{"org.kde.konsole","Konsole"},{"org.kde.kate","Kate"}})
            c.append(QVariantMap{{"identity",id},{"name",name},{"icon","application-x-executable"}});
        return c;
    }
    QStringList pinIds() const { return pins; }
    Q_INVOKABLE void launch(const QString &id) { launched.append(id); }
    Q_INVOKABLE void setPinned(const QString &id,bool pinned) { pinCalls.append(id+":"+(pinned?"true":"false")); }
    Q_INVOKABLE void movePinTo(const QString &,int) {}
    Q_INVOKABLE void movePin(const QString &,int) {}
    int trashOpened=0;
    Q_INVOKABLE void openTrash() { ++trashOpened; }
signals:
    void pinsChanged();
};

// TrashState stand-in (the real backend is qualified by trash-state-test).
class MockTrash : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool ready MEMBER ready NOTIFY changed)
    Q_PROPERTY(bool empty MEMBER empty NOTIFY changed)
    Q_PROPERTY(bool emptying MEMBER emptying NOTIFY changed)
    Q_PROPERTY(QString iconName READ iconName NOTIFY changed)
public:
    bool ready=true,empty=true,emptying=false;
    int emptyCalls=0;
    QString iconName() const { return empty ? "user-trash" : "user-trash-full"; }
    void set(bool e,bool busy=false) { empty=e; emptying=busy; emit changed(); }
    Q_INVOKABLE bool emptyTrash() { ++emptyCalls; return true; }
signals:
    void changed();
};

class MockDesktopFiles : public QObject {
    Q_OBJECT
public:
    Q_INVOKABLE void trashUrls(const QList<QUrl> &) {}
};

namespace {
QVariantMap win(int key,const QString &appId,const QString &desktop,bool active=false)
{
    return {{"key",key},{"uuid",QString("{00000000-0000-0000-0000-%1}").arg(key,12,10,QChar('0'))},
        {"caption",appId.section('.',-1)+" window "+QString::number(key)},{"appId",appId},{"icon","application-x-executable"},
        {"geometry",QRect(200,100,400,300)},{"pid",1000+key},{"pin",QString()},{"menuService",""},{"menuPath",""},
        {"active",active},{"minimized",false},{"maximized",false},{"closable",true},
        {"minimizable",true},{"maximizable",true},{"fullscreen",false},{"movable",true},
        {"desktops",QStringList{desktop}},{"onAllDesktops",false}};
}

// --- geometry ---------------------------------------------------------------
void geometry(const QString &out)
{
    using namespace UnityPopup;
    // Tooltip.cpp: anchor 14x18, padding 8, text padding 8, minimum text width 100,
    // window at tip - (shadow 8, anchor/2 + radius + shadow = 21).
    auto t=tooltipLayout(QSizeF(60,15),QPoint(57,327));
    check(t.size==QSize(134,42) && t.position==QPoint(49,306),"geometry-tooltip-min-width",QStringLiteral("%1x%2 at %3")
          .arg(t.size.width()).arg(t.size.height()).arg(str(t.position)));
    t=tooltipLayout(QSizeF(150,15),QPoint(57,100));
    check(t.size==QSize(200,42) && t.position==QPoint(49,79) && t.textRect.left()==22,"geometry-tooltip-text-width",
          QStringLiteral("%1x%2 text x %3").arg(t.size.width()).arg(t.size.height()).arg(t.textRect.left()));
    t=tooltipLayout(QSizeF(80,30),QPoint(57,100));
    check(t.size.height()==12+30+12+1,"geometry-tooltip-tall-text",QString::number(t.size.height()));

    // QuicklistView.cpp: items at x 21 (shadow + anchor + radius - 1), width >= 140,
    // top 11 / bottom 12 (OFFSET_CORRECTION), _top_size 4, arrow centred on the tip.
    const QList<QSizeF> rows{{100,23},{64,7},{120,23},{90,23}};
    auto q=quicklistLayout(rows,QPoint(57,327),768);
    check(q.size==QSize(173,99) && q.position==QPoint(49,302) && q.upperSize==4,"geometry-quicklist-free",
          QStringLiteral("%1x%2 at %3 upper %4").arg(q.size.width()).arg(q.size.height()).arg(str(q.position)).arg(q.upperSize));
    check(q.items.size()==4 && q.items[0]==QRectF(21,11,140,23) && q.items[1]==QRectF(21,34,140,7) && q.items[3].bottom()==87,
          "geometry-quicklist-items");
    const double tipY=q.position.y()+q.upperSize+CornerRadius+ShadowRadius+9;
    check(tipY==327,"geometry-quicklist-arrow-on-tip",QString::number(tipY));
    // SetQuicklistPosition: displaced so the window ends at the monitor bottom,
    // the arrow moves down inside the chrome and stays on the icon.
    q=quicklistLayout(rows,QPoint(57,327),360);
    check(q.position.y()+q.size.height()==360 && q.upperSize==45,"geometry-quicklist-bottom-displacement",
          QStringLiteral("y %1 h %2 upper %3").arg(q.position.y()).arg(q.size.height()).arg(q.upperSize));
    check(q.position.y()+q.upperSize+CornerRadius+ShadowRadius+9==327,"geometry-quicklist-displaced-arrow-on-tip");
    q=quicklistLayout({{300,23}},QPoint(57,40),768);
    check(q.size.width()==21+300+12 && q.size.height()==11+23+12,"geometry-quicklist-wide-short",
          QStringLiteral("%1x%2").arg(q.size.width()).arg(q.size.height()));

    // Procedural chrome at every qualification DPR: sizes follow the DPR,
    // the body is opaque dark, outside the path is transparent.
    for (const qreal dpr:{1.0,1.25,1.5,1.75,2.0}) {
        for (const bool ql:{false,true}) {
            const auto spec=ql ? quicklistSpec(false,4) : tooltipSpec(false);
            const QSize size=ql ? QSize(173,99) : QSize(134,42);
            const QImage img=renderChrome(spec,size,dpr);
            const QString name=QStringLiteral("%1-%2").arg(ql?"quicklist":"tooltip").arg(dpr,0,'f',2);
            img.save(QDir(out).filePath("chrome-"+name+".png"));
            const QSize expected(qCeil(size.width()*dpr),qCeil(size.height()*dpr));
            auto at=[&](double x,double y){return img.pixelColor(int(x*dpr),int(y*dpr));};
            const QColor body=at(size.width()*0.6,size.height()/2.0);
            const QColor outside=at(1,1);
            // Upper-left corner beside the arrow: outside the chrome path.
            const QColor besideArrow=at(ShadowRadius+2,ShadowRadius+1);
            const QColor arrowTip=at(ShadowRadius+1.5,ql?ShadowRadius+4+CornerRadius+9:size.height()/2.0);
            const bool ok=img.size()==expected && qFuzzyCompare(img.devicePixelRatio(),dpr)
                && body.alphaF()>0.75 && body.lightnessF()<0.35 && outside.alphaF()<0.2
                && besideArrow.alphaF()<0.5 && arrowTip.alphaF()>0.5;
            check(ok,qPrintable("geometry-chrome-"+name),QStringLiteral("img %1x%2 body a%3 l%4 outside a%5 beside-arrow a%6 tip a%7")
                  .arg(img.width()).arg(img.height()).arg(body.alphaF(),0,'f',2).arg(body.lightnessF(),0,'f',2)
                  .arg(outside.alphaF(),0,'f',2).arg(besideArrow.alphaF(),0,'f',2).arg(arrowTip.alphaF(),0,'f',2));
        }
    }
}

// --- content ----------------------------------------------------------------
QVariantMap remote(int id,const QString &label,const QVariantMap &extra={})
{
    QVariantMap row{{"id",id},{"label",label},{"visible",true},{"enabled",true},{"type",""},
                    {"toggleType",""},{"toggleState",-1},{"quit",false}};
    for (auto it=extra.cbegin();it!=extra.cend();++it) row.insert(it.key(),it.value());
    return row;
}

void content()
{
    QuicklistInput in;
    in.name="Fixture";
    in.desktopId="fixture.desktop";
    in.running=true;
    in.remoteRows={remote(1,"Compose"),remote(2,"",{{"type","separator"}}),remote(3,"Disabled",{{"enabled",false}}),
        remote(4,"Check",{{"toggleType","checkmark"},{"toggleState",1}}),remote(5,"Radio",{{"toggleType","radio"},{"toggleState",0}}),
        remote(6,"Hidden",{{"visible",false}}),remote(7,"Quit")};
    in.desktopActions={QVariantMap{{"name","new-window"},{"text","Open a New Window"}}};
    in.windows={QVariantMap{{"key",11},{"caption","One"},{"active",false}},QVariantMap{{"key",12},{"caption","Two"},{"active",true}}};
    auto items=buildQuicklist(in);
    const QString expected="remote:1 - remote:3 remote:4 remote:5 action:new-window - app - window:11 window:12 - pin remote:7";
    check(keys(items)==expected,"content-unity-order",keys(items));
    auto item=[&](const QString &key){int i=indexOfKey(items,key);return i<0 ? Item() : items[i];};
    check(item("app").bold && !item("app").accel && item("app").text=="Fixture","content-bold-identity");
    check(!item("remote:3").enabled,"content-exporter-disabled-preserved");
    check(item("remote:4").kind==Item::Check && item("remote:4").active,"content-exporter-checkmark-on");
    check(item("remote:5").kind==Item::Radio && !item("remote:5").active,"content-exporter-radio-off");
    check(indexOfKey(items,"remote:6")<0,"content-exporter-hidden-dropped");
    check(item("window:12").kind==Item::Radio && item("window:12").active && item("window:11").kind==Item::Label,
          "content-active-window-radio");
    check(item("window:11").maxWidth==300 && !item("window:11").accel,"content-window-label-limits");
    check(item("pin").text=="Lock to Launcher","content-lock-label");
    check(item("remote:7").text=="Quit" && indexOfKey(items,"quit")<0,"content-exporter-quit-replaces-shell-quit");
    in.pinned=true;
    check(buildQuicklist(in).at(indexOfKey(buildQuicklist(in),"pin")).text=="Unlock from Launcher","content-unlock-label");

    // Single window: no window list (WindowedLauncherIcon); not running: no Quit.
    QuicklistInput one;
    one.name="Solo";one.desktopId="solo.desktop";one.running=true;
    one.windows={QVariantMap{{"key",1},{"caption","Only"},{"active",true}}};
    check(keys(buildQuicklist(one))=="app - pin quit","content-single-window",keys(buildQuicklist(one)));
    one.running=false;one.windows={};
    check(keys(buildQuicklist(one))=="app - pin","content-not-running",keys(buildQuicklist(one)));
    const auto trashFull=buildTrashQuicklist(false,false),trashEmpty=buildTrashQuicklist(true,false),trashBusy=buildTrashQuicklist(false,true);
    check(trashFull.size()==1 && trashFull[0].key=="empty-trash" && trashFull[0].text==QStringLiteral("Empty Trash\u2026")
          && trashFull[0].kind==Item::Label && trashFull[0].enabled,"content-trash-empty-trash-row");
    check(trashEmpty.size()==1 && !trashEmpty[0].enabled && trashBusy.size()==1 && !trashBusy[0].enabled,"content-trash-row-disabled");

    // Separators only between non-empty groups, never leading, trailing or doubled,
    // for every combination of groups and exporter separator noise.
    bool ok=true;QString bad;
    for (int mask=0;mask<64;++mask) {
        QuicklistInput c;
        c.name=(mask&1) ? "App" : "";
        c.desktopId=(mask&2) ? "a.desktop" : "";
        c.running=mask&4;
        if (mask&8) c.remoteRows={remote(9,"",{{"type","separator"}}),remote(1,"A"),remote(2,"",{{"type","separator"}}),
                                  remote(3,"",{{"type","separator"}}),remote(4,"B"),remote(5,"",{{"type","separator"}})};
        if (mask&16) c.desktopActions={QVariantMap{{"name","x"},{"text","X"}}};
        if (mask&32) c.windows={QVariantMap{{"key",1},{"caption","W1"}},QVariantMap{{"key",2},{"caption","W2"}}};
        const auto list=buildQuicklist(c);
        for (int i=0;i<list.size();++i) {
            const bool sep=list[i].kind==Item::Separator;
            if (sep && (i==0 || i==list.size()-1 || list[i-1].kind==Item::Separator)) {ok=false;bad=QString::number(mask)+": "+keys(list);}
        }
    }
    check(ok,"content-separators-only-where-required",bad);
}

// --- actions and pins (real ApplicationCatalog, KService, KIO) --------------
void actionsAndPins(QWindow *surface,ApplicationCatalog &catalog,const QString &fixtureId,const QString &marker)
{
    const auto actions=catalog.desktopActions(fixtureId);
    QStringList names;
    for (const auto &a:actions) names.append(a.toMap().value("name").toString()+"="+a.toMap().value("text").toString());
    check(names==QStringList{"new-window=Open a New Window","private=New Private Window"},"actions-discovered-from-desktop-entry",names.join(", "));
    check(catalog.desktopActions("does-not-exist.desktop").isEmpty(),"actions-unknown-application-empty");

    LauncherPopupHost host(surface,&catalog,nullptr);
    host.openQuicklist("pin:"+fixtureId,{{"name","Popup Fixture"},{"desktopId",fixtureId},{"pinned",false},{"running",false},{"windows",QVariantList{}}},57,200);
    auto *ql=host.quicklist();
    const auto items=ql->items();
    check(keys(items)=="action:new-window action:private - app - pin","actions-first-in-quicklist",keys(items));
    QFile::remove(marker);
    check(ql->activateIndex(indexOfKey(items,"action:private")),"actions-activate-row");
    const bool ran=waitFor([&]{return QFile::exists(marker);},8000);
    QFile f(marker);
    QString text;
    if (f.open(QIODevice::ReadOnly)) text=QString::fromUtf8(f.readAll()).trimmed();
    check(ran && text=="private","actions-executed-through-kio",text);
    check(!host.quicklistVisible(),"actions-quicklist-closed-after-activation");

    // Persistent pin management (the same calls the launcher's pin row makes).
    const QString ini=QDir(QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation)).filePath("unityqt-launcher.ini");
    check(catalog.setPinned(fixtureId,true) && catalog.pinIds().contains(fixtureId),"pins-lock");
    check(QSettings(ini,QSettings::IniFormat).value("Launcher/Pins").toStringList().contains(fixtureId),"pins-lock-persisted");
    ApplicationCatalog reloaded(nullptr,true);
    check(reloaded.pinIds().contains(fixtureId),"pins-lock-survives-restart");
    check(catalog.setPinned(fixtureId,false) && !catalog.pinIds().contains(fixtureId),"pins-unlock");
    check(!QSettings(ini,QSettings::IniFormat).value("Launcher/Pins").toStringList().contains(fixtureId),"pins-unlock-persisted");
}

// --- LauncherEntry / D-BusMenu exporter lifecycle ---------------------------
void exporter(QWindow *surface,ApplicationCatalog &catalog,const QString &fixtureId)
{
    qDBusRegisterMetaType<MenuNode>();
    auto bus=QDBusConnection::sessionBus();
    if (!bus.isConnected()) {check(false,"exporter-session-bus");return;}
    LauncherEntryModel model(bus);
    LauncherPopupHost host(surface,&catalog,&model);
    QStringList changes;
    QObject::connect(&model,&LauncherEntryModel::changed,[&](const QString &id){changes.append(id);});

    auto app=QDBusConnection::connectToBus(QDBusConnection::SessionBus,"unityqt-test-exporter");
    MenuExporter menu;
    menu.rows={{{"id",1},{"label","Compose"}},{{"id",2},{"type","separator"}},{{"id",3},{"label","Disabled"},{"enabled",false}},
               {{"id",4},{"label","Check"},{"toggle-type","checkmark"},{"toggle-state",1}},
               {{"id",5},{"label","Hidden"},{"visible",false}},{{"id",6},{"label","Quit"},{"unity-quit-action",true}}};
    check(app.registerVirtualObject("/menu",&menu),"exporter-register");
    const QString uri="application://"+fixtureId;
    auto update=[&](const QVariantMap &props){
        auto s=QDBusMessage::createSignal("/com/canonical/unity/launcherentry/1","com.canonical.Unity.LauncherEntry","Update");
        s<<uri<<props;
        return app.send(s);
    };
    // A malformed signal is ignored.
    auto bad=QDBusMessage::createSignal("/x","com.canonical.Unity.LauncherEntry","Update");
    bad<<uri;
    app.send(bad);
    check(update({{"count",QVariant::fromValue<qint64>(3)},{"count-visible",true},{"quicklist",QVariant::fromValue(QDBusObjectPath("/menu"))}}),
          "exporter-update-sent");
    check(waitFor([&]{return model.quicklist(fixtureId).size()==6;}),"exporter-layout-fetched",QString::number(model.quicklist(fixtureId).size()));
    check(model.properties(fixtureId).value("count").toLongLong()==3,"exporter-properties-kept");
    check(model.desktopIds()==QStringList{fixtureId},"exporter-bad-signature-ignored",model.desktopIds().join(','));

    host.openQuicklist("pin:"+fixtureId,{{"name","Popup Fixture"},{"desktopId",fixtureId},{"pinned",true},{"running",true},{"windows",QVariantList{}}},57,200);
    auto *ql=host.quicklist();
    check(keys(ql->items())=="remote:1 - remote:3 remote:4 action:new-window action:private - app - pin remote:6",
          "exporter-rows-before-actions",keys(ql->items()));
    check(!ql->activateIndex(indexOfKey(ql->items(),"remote:3")) && ql->isVisible(),"exporter-disabled-not-activatable");

    // Dynamic change while open: LayoutUpdated -> refetch -> quicklist updated in place.
    menu.rows.insert(1,{{"id",7},{"label","Late"}});
    ++menu.revision;
    auto layoutUpdated=QDBusMessage::createSignal("/menu","com.canonical.dbusmenu","LayoutUpdated");
    layoutUpdated<<menu.revision<<0;
    app.send(layoutUpdated);
    check(waitFor([&]{return indexOfKey(ql->items(),"remote:7")==1;}) && ql->isVisible(),"exporter-layout-updated-live",keys(ql->items()));

    check(ql->activateIndex(indexOfKey(ql->items(),"remote:1")),"exporter-activate");
    check(waitFor([&]{return menu.events==QList<int>{1};}),"exporter-event-clicked",QString::number(menu.events.size()));
    menu.events.clear();
    host.openQuicklist("pin:"+fixtureId,{{"name","Popup Fixture"},{"desktopId",fixtureId},{"pinned",true},{"running",true},{"windows",QVariantList{}}},57,200);
    check(ql->activateIndex(indexOfKey(ql->items(),"remote:6")) && waitFor([&]{return menu.events==QList<int>{6};}),
          "exporter-quit-item-routed-to-exporter");

    // Exporter disappears: the entry is removed with its unique name.
    host.openQuicklist("pin:"+fixtureId,{{"name","Popup Fixture"},{"desktopId",fixtureId},{"pinned",true},{"running",true},{"windows",QVariantList{}}},57,200);
    app.unregisterObject("/menu");
    app=QDBusConnection(QString());   // drop the last reference so the connection closes
    QDBusConnection::disconnectFromBus("unityqt-test-exporter");
    check(waitFor([&]{return model.desktopIds().isEmpty();}),"exporter-removed-on-disconnect");
    check(waitFor([&]{return keys(ql->items())=="action:new-window action:private - app - pin quit";}),"exporter-rows-dropped-from-open-quicklist",keys(ql->items()));
    host.closeQuicklist();
    check(!changes.isEmpty(),"exporter-change-signals",QString::number(changes.size()));
}

// --- real launcher QML with the real popup host -----------------------------
void collect(QQuickItem *item,QList<QQuickItem*> &out)
{
    for (auto *child:item->childItems()) {
        if (child->property("markerCount").isValid() && child->property("tileId").isValid()) out.append(child);
        collect(child,out);
    }
}

// Unity 7.4.5 TrashLauncherIcon: tooltip "Trash", left click opens Trash,
// right click shows only "Empty Trash…", enabled when the Trash has contents.
void trashSection(QQuickView &view,LauncherPopupHost &host,MockApplications &applications,MockTrash &trash,
                  const QList<QQuickItem*> &tiles,const QString &out)
{
    QQuickItem *tile=nullptr;
    for (auto *t:tiles) if (t->property("tileId").toString()=="trash") tile=t;
    if (!tile) {check(false,"trash-tile-found");return;}
    auto *ql=host.quicklist();
    const QPoint c=tile->mapToScene(QPointF(tile->width()/2,tile->height()/2)).toPoint();
    auto iconOf=[&]{
        for (auto *child:tile->childItems())
            if (QString(child->metaObject()->className()).contains("Icon") && child->isVisible()) return child->property("source").toString();
        return QString();
    };
    auto iconValid=[&]{
        for (auto *child:tile->childItems())
            if (QString(child->metaObject()->className()).contains("Icon") && child->isVisible()) return child->property("valid").toBool();
        return false;
    };
    auto tileSource=[&]{
        for (auto *child:tile->childItems())
            if (child->property("source").toString().contains("generated/tile-")) return child->property("source").toString();
        return QString();
    };
    check(tile->property("tooltipName").toString()=="Trash","trash-tooltip-text",tile->property("tooltipName").toString());
    check(iconOf()=="user-trash" && tileSource().endsWith("tile-trash-shell.png"),"trash-empty-theme-icon",iconOf()+" "+tileSource());
    trash.set(false);
    const bool emptyValid=iconValid();
    check(waitFor([&]{return iconOf()=="user-trash-full";},1000),"trash-full-theme-icon",iconOf());
    check(emptyValid && waitFor([&]{return iconValid();},1000),"trash-icons-resolved-by-theme",
          QIcon::themeName()+" "+QIcon::fallbackThemeName());
    check(qAbs(tile->width()-54)<0.01 && qAbs(tile->height()-54)<0.01,"trash-tile-geometry-unchanged",
          QStringLiteral("%1x%2").arg(tile->width()).arg(tile->height()));

    // Empty Trash with contents: enabled, single row, no identity row.
    QTest::mouseClick(&view,Qt::RightButton,{},c);
    check(waitFor([&]{return host.quicklistVisible();},1000),"trash-quicklist-opened");
    auto items=ql->items();
    check(keys(items)=="empty-trash" && items.value(0).text==QStringLiteral("Empty Trash\u2026") && items.value(0).enabled
          && !items.value(0).bold,"trash-quicklist-unity-content",keys(items)+" "+items.value(0).text);
    QTest::qWait(150);
    ql->grab().save(QDir(out).filePath("trash-quicklist-full.png"));
    check(ql->activateIndex(0),"trash-quicklist-activate");
    check(waitFor([&]{return trash.emptyCalls==1;},1000) && !host.quicklistVisible(),"trash-empty-requested-once",
          QString::number(trash.emptyCalls));
    check(applications.trashOpened==0,"trash-empty-opens-no-file-manager",QString::number(applications.trashOpened));

    // Running Empty Trash job: disabled, not activatable.
    trash.set(false,true);
    QTest::mouseClick(&view,Qt::RightButton,{},c);
    waitFor([&]{return host.quicklistVisible();},1000);
    items=ql->items();
    check(keys(items)=="empty-trash" && !items.value(0).enabled && !ql->activateIndex(0) && trash.emptyCalls==1,
          "trash-quicklist-disabled-while-emptying");
    host.closeQuicklist();

    // Empty Trash: row visible but disabled (Unity !empty_).
    trash.set(true);
    QTest::mouseClick(&view,Qt::RightButton,{},c);
    waitFor([&]{return host.quicklistVisible();},1000);
    items=ql->items();
    check(keys(items)=="empty-trash" && !items.value(0).enabled,"trash-quicklist-disabled-when-empty");
    QTest::qWait(150);
    ql->grab().save(QDir(out).filePath("trash-quicklist-empty.png"));
    QTest::keyClick(ql,Qt::Key_Escape);
    check(!host.quicklistVisible() && trash.emptyCalls==1,"trash-quicklist-escape");

    // Left click: unchanged file-manager opening of trash:/.
    QTest::mouseClick(&view,Qt::LeftButton,{},c);
    check(waitFor([&]{return applications.trashOpened==1;},1000) && !host.quicklistVisible(),"trash-left-click-opens-trash",
          QString::number(applications.trashOpened));
    // Before the first KIO listing completes, the fixture art is kept.
    trash.ready=false; emit trash.changed();
    check(waitFor([&]{return tileSource().endsWith("tile-trash.png");},1000),"trash-fixture-art-until-ready",tileSource());
    trash.ready=true; emit trash.changed();
    view.grabWindow().copy(0,int(view.height()*view.devicePixelRatio())-int(70*view.devicePixelRatio()),int(64*view.devicePixelRatio()),int(70*view.devicePixelRatio())).save(QDir(out).filePath("trash-tile.png"));
}

void launcher(const QString &uiDir,const QString &out)
{
    MockWindows windows; MockApplications applications; MockDesktopFiles desktopFiles;
    QQuickView view;
    LauncherPopupHost host(&view,nullptr,nullptr);
    auto *ctx=view.rootContext();
    ctx->setContextProperty("unityWindowBackend",&windows);
    ctx->setContextProperty("unityApplications",&applications);
    ctx->setContextProperty("unityDesktopFiles",&desktopFiles);
    ctx->setContextProperty("unityNativeActions",true);
    ctx->setContextProperty("unityWorkspaces",nullptr);
    ctx->setContextProperty("unityWorkspaceMenu",nullptr);
    ctx->setContextProperty("unityWallpaperController",nullptr);
    ctx->setContextProperty("unityDashWindow",nullptr);
    ctx->setContextProperty("unityLauncherPopups",&host);
    MockTrash trash;
    ctx->setContextProperty("unityTrash",&trash);
    windows.desktop({{"eDP-1","D1"}},"D1");
    windows.set({win(1,"org.kde.kate","D1"),win(2,"org.kde.kate","D1",true),win(3,"org.kde.kate","D2"),win(4,"org.kde.dolphin","D1")});
    view.setResizeMode(QQuickView::SizeRootObjectToView);
    view.setSource(QUrl::fromLocalFile(uiDir+"/StandaloneLauncher.qml"));
    if (view.status()!=QQuickView::Ready || !view.rootObject()) {check(false,"launcher-qml-loaded");return;}
    view.resize(64,744);
    view.show();
    if (!QTest::qWaitForWindowExposed(&view)) {check(false,"launcher-exposed");return;}
    QTest::qWait(100);
    QList<QQuickItem*> tiles;
    collect(view.rootObject(),tiles);
    QQuickItem *kate=nullptr,*dolphin=nullptr;
    for (auto *t:tiles) {
        const QString g=t->property("groupIdentity").toString();
        if (t->isVisible() && g.contains("kate")) kate=t;
        if (t->isVisible() && g.contains("dolphin")) dolphin=t;
    }
    if (!kate || !dolphin) {check(false,"launcher-tiles-found");return;}
    // QTest does not move the platform cursor; Qt re-delivers hover at the
    // cursor whenever a window maps, so keep both in step like a real pointer.
    // The offscreen platform's cursor applies QT_SCALE_FACTOR twice on
    // setPos, so correct by the read-back ratio and verify the result.
    auto pointerTo=[&](const QPoint &p){
        const QPoint g=view.mapToGlobal(p);
        QCursor::setPos(g);
        const QPoint b=QCursor::pos();
        if (b!=g && b.x()>0 && b.y()>0)
            QCursor::setPos(QPoint(qRound(double(g.x())*g.x()/b.x()),qRound(double(g.y())*g.y()/b.y())));
        if (qAbs(QCursor::pos().y()-g.y())>2) std::printf("INFO cursor %s for %s\n",qPrintable(str(QCursor::pos())),qPrintable(str(g)));
        QTest::mouseMove(&view,p);
    };
    auto centre=[&](QQuickItem *t){return t->mapToScene(QPointF(t->width()/2,t->height()/2)).toPoint();};
    const QPoint kc=centre(kate),dc=centre(dolphin);
    std::printf("INFO dpr %.2f kate tile %s dolphin tile %s\n",view.devicePixelRatio(),qPrintable(str(kc)),qPrintable(str(dc)));

    // Hover: TooltipManager 500 ms delay, Unity tip position, input transparent.
    pointerTo(kc);
    QTest::qWait(250);
    check(!host.tooltipVisible(),"launcher-tooltip-delayed");
    check(waitFor([&]{return host.tooltipVisible();},1000),"launcher-tooltip-shown");
    auto *tip=host.tooltip();
    const QPoint anchor(kc.x()+24+1,kc.y());
    check(tip->text()=="Kate" && tip->anchor()==anchor && tip->requestedPosition()==anchor-QPoint(8,21),
          "launcher-tooltip-unity-position",tip->text()+" anchor "+str(tip->anchor())+" at "+str(tip->requestedPosition()));
    check(tip->geometry().topLeft()==view.mapToGlobal(tip->requestedPosition()),"launcher-tooltip-window-geometry",str(tip->geometry()));
    check(bool(tip->windowFlags() & Qt::WindowTransparentForInput) && tip->windowHandle()->transientParent()==&view,
          "launcher-tooltip-input-transparent-child");
    QTest::qWait(150);   // past the 80 ms fade-in
    tip->grab().save(QDir(out).filePath("tooltip-window.png"));
    // A second icon shows its tooltip immediately (no new delay). Recorded at
    // the state change: with QT_SCALE_FACTOR the offscreen platform later
    // re-delivers a mis-scaled synthetic hover when the popup maps, which a
    // real compositor does not (the nested KWin check covers the live case).
    QStringList shown;
    auto conn=QObject::connect(&host,&LauncherPopupHost::stateChanged,[&]{if (host.tooltipVisible()) shown.append(tip->text());});
    QElapsedTimer moved; moved.start();
    pointerTo(dc);
    const qint64 latency=moved.elapsed();
    QTest::qWait(30);
    QObject::disconnect(conn);
    check(shown.value(0)=="Dolphin" && latency<100,"launcher-tooltip-immediate-on-next-icon",
          shown.join(',')+QStringLiteral(" in %1 ms").arg(latency));
    // Leaving the launcher hides it.
    QEvent leave(QEvent::Leave);
    QCoreApplication::sendEvent(&view,&leave);
    check(waitFor([&]{return !host.tooltipVisible();},500),"launcher-tooltip-hidden-on-leave");

    // Right click: quicklist beside the clicked icon with the current desktop's windows.
    QTest::mouseClick(&view,Qt::RightButton,{},kc);
    auto *ql=host.quicklist();
    check(waitFor([&]{return host.quicklistVisible();},1000),"launcher-quicklist-opened");
    auto items=ql->items();
    check(keys(items)=="app - window:1 window:2 - pin quit","launcher-quicklist-content-current-desktop",keys(items));
    check(items.value(0).text=="Kate" && items.value(0).bold,"launcher-quicklist-identity");
    check(items.value(indexOfKey(items,"window:2")).kind==Item::Radio,"launcher-quicklist-active-window-radio");
    check(ql->requestedPosition().x()==anchor.x()-8 && ql->requestedPosition().y()+ql->layout().upperSize+4+8+9==anchor.y(),
          "launcher-quicklist-at-clicked-icon",str(ql->requestedPosition()));
    check(ql->geometry().topLeft()==view.mapToGlobal(ql->requestedPosition()),"launcher-quicklist-window-geometry",str(ql->geometry()));
    check(!host.tooltipVisible(),"launcher-quicklist-hides-tooltip");
    QTest::qWait(150);
    ql->grab().save(QDir(out).filePath("quicklist-window.png"));

    // Keyboard: Down selects the first item, skips separators, Return activates.
    QTest::keyClick(ql,Qt::Key_Down);
    check(ql->currentIndex()==0,"launcher-keyboard-first",QString::number(ql->currentIndex()));
    QTest::keyClick(ql,Qt::Key_Down);
    check(ql->currentIndex()==2,"launcher-keyboard-skips-separator",QString::number(ql->currentIndex()));
    QTest::keyClick(ql,Qt::Key_Up);QTest::keyClick(ql,Qt::Key_Up);
    check(ql->currentIndex()==items.size()-1,"launcher-keyboard-wraps",QString::number(ql->currentIndex()));
    QTest::keyClick(ql,Qt::Key_Home);
    check(ql->currentIndex()==0,"launcher-keyboard-home");
    QTest::keyClick(ql,Qt::Key_Down);
    windows.requests.clear();
    QTest::keyClick(ql,Qt::Key_Return);
    check(waitFor([&]{return windows.requests==QStringList{"1:activate"};},1000) && !host.quicklistVisible(),
          "launcher-window-selection-keyboard",windows.requests.join(','));

    // Pointer: hover selects the row under the pointer, release activates it.
    QTest::mouseClick(&view,Qt::RightButton,{},kc);
    waitFor([&]{return host.quicklistVisible();},1000);
    items=ql->items();
    const QRectF row=ql->layout().items.value(indexOfKey(items,"window:2"));
    QMouseEvent move(QEvent::MouseMove,row.center(),ql->mapToGlobal(row.center()),Qt::NoButton,Qt::NoButton,Qt::NoModifier);
    QApplication::sendEvent(ql,&move);
    check(ql->currentIndex()==indexOfKey(items,"window:2"),"launcher-pointer-hover-selects",QString::number(ql->currentIndex()));
    const QRectF sep=ql->layout().items.value(1);
    QMouseEvent overSep(QEvent::MouseMove,sep.center(),ql->mapToGlobal(sep.center()),Qt::NoButton,Qt::NoButton,Qt::NoModifier);
    QApplication::sendEvent(ql,&overSep);
    check(ql->currentIndex()==-1,"launcher-pointer-separator-not-selectable",QString::number(ql->currentIndex()));
    QApplication::sendEvent(ql,&move);
    windows.requests.clear();
    QTest::mouseRelease(ql,Qt::LeftButton,{},row.center().toPoint());
    check(waitFor([&]{return windows.requests==QStringList{"2:activate"};},1000),"launcher-window-selection-pointer",windows.requests.join(','));

    // Pin row: Lock for an unpinned application, Unlock for a pinned one.
    QTest::mouseClick(&view,Qt::RightButton,{},kc);
    waitFor([&]{return host.quicklistVisible();},1000);
    applications.pinCalls.clear();
    ql->activateIndex(indexOfKey(ql->items(),"pin"));
    check(applications.pinCalls==QStringList{"org.kde.kate:true"},"launcher-pin-lock",applications.pinCalls.join(','));
    QTest::mouseClick(&view,Qt::RightButton,{},dc);
    waitFor([&]{return host.quicklistVisible();},1000);
    items=ql->items();
    check(keys(items)=="app - pin quit" && items.value(indexOfKey(items,"pin")).text=="Unlock from Launcher",
          "launcher-single-window-no-list-unlock",keys(items));
    applications.pinCalls.clear();
    ql->activateIndex(indexOfKey(items,"pin"));
    check(applications.pinCalls==QStringList{"org.kde.dolphin:false"},"launcher-pin-unlock",applications.pinCalls.join(','));

    // Quit closes the group's windows on this desktop only.
    QTest::mouseClick(&view,Qt::RightButton,{},kc);
    waitFor([&]{return host.quicklistVisible();},1000);
    windows.requests.clear();
    ql->activateIndex(indexOfKey(ql->items(),"quit"));
    check(waitFor([&]{return windows.requests.size()==2;},1000) && windows.requests==QStringList{"1:close","2:close"},
          "launcher-quit-current-desktop-windows",windows.requests.join(','));

    // Dismissal: Escape, then a click outside (Qt::Popup), and the application row.
    QTest::mouseClick(&view,Qt::RightButton,{},kc);
    waitFor([&]{return host.quicklistVisible();},1000);
    QTest::keyClick(ql,Qt::Key_Escape);
    check(!host.quicklistVisible(),"launcher-escape-dismisses");
    QTest::mouseClick(&view,Qt::RightButton,{},kc);
    waitFor([&]{return host.quicklistVisible();},1000);
    QTest::keyClick(ql,Qt::Key_Left);
    check(!host.quicklistVisible(),"launcher-left-dismisses");
    QTest::mouseClick(&view,Qt::RightButton,{},kc);
    waitFor([&]{return host.quicklistVisible();},1000);
    host.closeQuicklist();
    check(!host.quicklistVisible(),"launcher-close-dismisses");
    // Dragging a pin hides tooltips; workspace switches close the quicklist through closeQuicklist.
    QTest::mouseClick(&view,Qt::RightButton,{},kc);
    waitFor([&]{return host.quicklistVisible();},1000);
    windows.desktop({{"eDP-1","D2"}},"D2");
    QTest::qWait(50);
    items=ql->items();
    check(!host.quicklistVisible(),"launcher-desktop-switch-closes-quicklist",keys(items));
    host.closeQuicklist();
    trashSection(view,host,applications,trash,tiles,out);
}
}

int main(int argc,char **argv)
{
    QApplication app(argc,argv);
    const auto args=app.arguments();
    if (args.size()!=5) {std::fprintf(stderr,"usage: launcher-popups-test UI_DIR OUT_DIR FIXTURE_DESKTOP_ID MARKER\n");return 2;}
    QDir().mkpath(args.at(2));
    std::printf("INFO platform %s screen dpr %.2f\n",qPrintable(QGuiApplication::platformName()),QGuiApplication::primaryScreen()->devicePixelRatio());
    geometry(args.at(2));
    content();
    QWindow surface;
    surface.setGeometry(0,0,64,744);
    surface.show();
    ApplicationCatalog catalog(nullptr,true);
    actionsAndPins(&surface,catalog,args.at(3),args.at(4));
    exporter(&surface,catalog,args.at(3));
    launcher(args.at(1),args.at(2));
    std::printf("RESULT %s failures=%d\n",failures?"FAIL":"PASS",failures);
    return failures?1:0;
}

#include "launcher-popups-test.moc"
