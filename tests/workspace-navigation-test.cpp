// Workspace wheel navigation against a real KWin (run by
// tools/run-workspace-navigation-test.sh: nested virtual kwin_wayland, private
// D-Bus session and fresh XDG paths, so the operator's desktops and kwinrc are
// never touched). Drives the production WorkspaceBackend::navigate and checks
// KWin's own current desktop: numerical order independent of the grid rows,
// first/last boundaries with KWin's navigationWrappingAround off and on, a
// single desktop, rapid steps, externally initiated switches and desktop
// additions/removals without restarting the backend.
// Evidence level: nested compositor, not physical.
#include <QApplication>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusVariant>
#include <QDBusArgument>
#include <QElapsedTimer>
#include <QTest>
#include <cstdio>
#include <functional>
#include "workspace-backend.h"

namespace {
int failures=0;
void check(bool ok,const char *name,const QString &detail=QString())
{
    std::printf("%s %s %s\n",ok?"PASS":"FAIL",name,qPrintable(detail));
    std::fflush(stdout);
    if (!ok) ++failures;
}
const QString svc=QStringLiteral("org.kde.KWin"),path=QStringLiteral("/VirtualDesktopManager"),
    iface=QStringLiteral("org.kde.KWin.VirtualDesktopManager"),props=QStringLiteral("org.freedesktop.DBus.Properties");
QDBusMessage call(const QString &interface,const QString &method,const QVariantList &args)
{
    auto m=QDBusMessage::createMethodCall(svc,path,interface,method);
    m.setArguments(args);
    return QDBusConnection::sessionBus().call(m,QDBus::Block,3000);
}
QVariant property(const QString &name)
{
    const auto r=call(props,"Get",{iface,name});
    return r.arguments().isEmpty()?QVariant():r.arguments().first().value<QDBusVariant>().variant();
}
void setProperty(const QString &name,const QVariant &value)
{
    const auto r=call(props,"Set",{iface,name,QVariant::fromValue(QDBusVariant(value))});
    if (r.type()!=QDBusMessage::ReplyMessage) std::printf("INFO set %s failed %s\n",qPrintable(name),qPrintable(r.errorMessage()));
}
// KWin's desktop IDs in numerical order.
QStringList ids()
{
    QStringList out;
    const auto arg=property("desktops").value<QDBusArgument>();
    arg.beginArray();
    while (!arg.atEnd()) {
        int position=0; QString id,name;
        arg.beginStructure(); arg>>position>>id>>name; arg.endStructure();
        while (out.size()<=position) out.append(QString());
        out[position]=id;
    }
    arg.endArray();
    return out;
}
int kwinIndex() { return ids().indexOf(property("current").toString()); }
bool waitFor(const std::function<bool()> &condition,int ms=3000)
{
    QElapsedTimer t; t.start();
    while (!condition()) {
        if (t.elapsed()>ms) return false;
        QTest::qWait(20);
    }
    return true;
}
}

int main(int argc,char **argv)
{
    QApplication app(argc,argv);
    if (!waitFor([]{ return property("count").toUInt()>0; },10000)) { std::printf("RESULT FAIL kwin-unavailable\n"); return 3; }
    std::printf("INFO kwin count %u rows %u wrap %d\n",property("count").toUInt(),property("rows").toUInt(),property("navigationWrappingAround").toBool());
    // Single desktop.
    while (ids().size()>1) call(iface,"removeDesktop",{ids().last()});
    setProperty("navigationWrappingAround",false);
    WorkspaceBackend backend;
    auto synced=[&]{ return backend.desktops().size()==ids().size() && backend.current()==property("current").toString()
        && backend.navigationWrapping()==property("navigationWrappingAround").toBool(); };
    check(waitFor(synced),"backend-initial-state",QString("desktops %1").arg(backend.desktops().size()));
    const auto only=property("current").toString();
    for (bool wrap:{false,true}) {
        setProperty("navigationWrappingAround",wrap);
        waitFor(synced);
        backend.navigate(1); backend.navigate(-1); QTest::qWait(300);
        check(property("current").toString()==only && ids().size()==1,wrap?"single-desktop-no-effect-wrap":"single-desktop-no-effect");
    }

    // Four desktops in one row, starting on the first; wrapping off.
    setProperty("navigationWrappingAround",false);
    for (uint i=1;i<4;++i) call(iface,"createDesktop",{i,QStringLiteral("Desktop %1").arg(i+1)});
    check(waitFor([&]{ return ids().size()==4 && synced(); }),"added-desktops-seen-without-restart",QString::number(backend.desktops().size()));
    setProperty("current",ids().first());
    check(waitFor([&]{ return synced() && backend.currentNumber()==1; }),"external-switch-to-first-seen");
    backend.navigate(-1); QTest::qWait(300);
    check(kwinIndex()==0,"first-previous-no-wrap-stays");
    for (int i=1;i<4;++i) {
        backend.navigate(1);
        check(waitFor([&]{ return kwinIndex()==i && synced(); }),"next-in-order",QString("index %1").arg(kwinIndex()));
    }
    backend.navigate(1); QTest::qWait(300);
    check(kwinIndex()==3,"last-next-no-wrap-stays");
    backend.navigate(-1);
    check(waitFor([&]{ return kwinIndex()==2 && synced(); }),"previous-in-order");

    // Wrapping on (KWin's own setting).
    setProperty("navigationWrappingAround",true);
    check(waitFor([&]{ return synced() && backend.navigationWrapping(); }),"wrap-setting-change-seen");
    backend.navigate(1);
    check(waitFor([&]{ return kwinIndex()==3 && synced(); }),"next-to-last");
    backend.navigate(1);
    check(waitFor([&]{ return kwinIndex()==0 && synced(); }),"last-next-wraps-to-first");
    backend.navigate(-1);
    check(waitFor([&]{ return kwinIndex()==3 && synced(); }),"first-previous-wraps-to-last");

    // Grid of two rows: navigation stays numerical (4 -> 3, not 4 -> 2).
    setProperty("rows",2u);
    check(waitFor([]{ return property("rows").toUInt()==2; }),"grid-two-rows");
    backend.navigate(-1);
    check(waitFor([&]{ return kwinIndex()==2 && synced(); }),"grid-previous-numerical",QString("index %1").arg(kwinIndex()));
    backend.navigate(1);
    check(waitFor([&]{ return kwinIndex()==3 && synced(); }),"grid-next-numerical",QString("index %1").arg(kwinIndex()));
    setProperty("rows",1u);

    // Rapid detents issued before KWin confirms: none lost or repeated.
    setProperty("current",ids().first());
    waitFor([&]{ return synced() && backend.currentNumber()==1; });
    backend.navigate(1); backend.navigate(1); backend.navigate(1);
    check(waitFor([&]{ return kwinIndex()==3 && synced(); }),"rapid-three-steps",QString("index %1").arg(kwinIndex()));
    QTest::qWait(300);
    check(kwinIndex()==3,"rapid-steps-settled");

    // Externally initiated switch, then navigation from there.
    setProperty("current",ids().at(1));
    check(waitFor([&]{ return synced() && backend.currentNumber()==2; }),"external-switch-seen");
    backend.navigate(1);
    check(waitFor([&]{ return kwinIndex()==2 && synced(); }),"next-after-external-switch");

    // Removal and addition without restart (wrap on).
    call(iface,"removeDesktop",{ids().last()});
    check(waitFor([&]{ return ids().size()==3 && synced(); }),"removal-seen");
    backend.navigate(1);
    check(waitFor([&]{ return kwinIndex()==0 && synced(); }),"after-removal-last-wraps");
    call(iface,"createDesktop",{3u,QStringLiteral("Added")});
    check(waitFor([&]{ return ids().size()==4 && synced(); }),"addition-seen");
    backend.navigate(-1);
    check(waitFor([&]{ return kwinIndex()==3 && synced(); }),"after-addition-previous-wraps-to-new");

    // Removing the current desktop: KWin moves current; navigation follows.
    call(iface,"removeDesktop",{property("current").toString()});
    check(waitFor([&]{ return ids().size()==3 && synced(); }),"current-removal-seen",QString("index %1").arg(kwinIndex()));
    const int before=kwinIndex();
    backend.navigate(-1);
    check(waitFor([&]{ return kwinIndex()==(before+2)%3 && synced(); }),"navigate-after-current-removal",QString("%1 -> %2").arg(before).arg(kwinIndex()));

    std::printf("RESULT %s %d\n",failures?"FAIL":"PASS",failures);
    return failures?1:0;
}
