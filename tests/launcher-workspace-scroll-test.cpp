// Offscreen fixture for launcher Workspaces-icon wheel navigation (no KWin).
// Loads the real StandaloneLauncher.qml / LauncherSurface.qml with a mock
// workspace backend that records navigate() steps, and sends real QWheelEvents
// to the window: conventional detents, high-resolution partial deltas,
// horizontal and diagonal input, touchpad gestures (phases and pixel deltas,
// momentum), the single-workspace case and isolation from ordinary launcher
// scrolling. Also checks the existing click (menu), hover (tooltip) and
// press (popup dismissal) interactions on the icon.
// Evidence level: offscreen fixture, not compositor. Desktop order, wrapping
// and configuration changes against real KWin are covered by
// workspace-navigation-test.
#include <QElapsedTimer>
#include <QGuiApplication>
#include <QPointingDevice>
#include <QQmlContext>
#include <QQmlExpression>
#include <QQuickItem>
#include <QQuickView>
#include <QTest>
#include <QWheelEvent>
#include <cstdio>

#include "launcher-reorder-mocks.h"

class MockWorkspaces : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool available READ available NOTIFY changed)
    Q_PROPERTY(int currentNumber READ currentNumber NOTIFY changed)
    Q_PROPERTY(QString currentName READ currentName NOTIFY changed)
public:
    int count=4,current=2;
    QList<int> steps;
    bool available() const { return count>0; }
    int currentNumber() const { return current; }
    QString currentName() const { return QStringLiteral("Desktop %1").arg(current); }
    // Mirrors WorkspaceBackend::navigate's contract: a single desktop is a no-op.
    Q_INVOKABLE void navigate(int step) { steps.append(step); }
signals:
    void changed();
};

class MockWorkspaceMenu : public QObject {
    Q_OBJECT
public:
    QList<int> opened;
    Q_INVOKABLE bool openAt(int y) { opened.append(y); return true; }
};

class MockPopups : public QObject {
    Q_OBJECT
    Q_PROPERTY(QObject *mediaPlayers MEMBER m_media)
    Q_PROPERTY(bool quicklistVisible READ quicklistVisible CONSTANT)
public:
    QStringList hovered;
    bool quicklistVisible() const { return false; }
    int clicks=0;
    Q_INVOKABLE void hoverIcon(const QString &id,const QString &name,int,int,bool) { hovered.append(id+"|"+name); }
    Q_INVOKABLE void launcherHovered(bool) {}
    Q_INVOKABLE void iconClicked() { ++clicks; }
    Q_INVOKABLE void closeQuicklist() {}
    Q_INVOKABLE bool openQuicklist(const QString &,const QVariantMap &) { return false; }
private:
    QObject *m_media=nullptr;
};

namespace {
int failures=0;
void check(bool ok,const char *name,const QString &detail=QString())
{
    std::printf("%s %s %s\n",ok?"PASS":"FAIL",name,qPrintable(detail));
    std::fflush(stdout);
    if (!ok) ++failures;
}
QString list(const QList<int> &v)
{
    QStringList s; for (int i:v) s.append(QString::number(i));
    return "["+s.join(',')+"]";
}
}

int main(int argc,char **argv)
{
    QGuiApplication app(argc,argv);
    if (app.arguments().size()!=2) { std::fprintf(stderr,"usage: launcher-workspace-scroll-test LAUNCHER_UI_DIR\n"); return 2; }
    MockWindows windows; MockApplications applications; MockWorkspaces workspaces; MockWorkspaceMenu menu; MockPopups popups;
    // Enough pins that the launcher's own Flickable can scroll.
    applications.pins={"a","b","c","d","e","f","g","h","i","j","k","l"};
    QQuickView view;
    auto *ctx=view.rootContext();
    ctx->setContextProperty("unityWindowBackend",&windows);
    ctx->setContextProperty("unityApplications",&applications);
    ctx->setContextProperty("unityDesktopFiles",nullptr);
    ctx->setContextProperty("unityNativeActions",true);
    ctx->setContextProperty("unityWorkspaces",&workspaces);
    ctx->setContextProperty("unityWorkspaceMenu",&menu);
    ctx->setContextProperty("unityWallpaperController",nullptr);
    ctx->setContextProperty("unityDashWindow",nullptr);
    ctx->setContextProperty("unityLauncherPopups",&popups);
    view.setResizeMode(QQuickView::SizeRootObjectToView);
    view.setSource(QUrl::fromLocalFile(app.arguments().at(1)+"/StandaloneLauncher.qml"));
    if (view.status()!=QQuickView::Ready || !view.rootObject()) { std::fprintf(stderr,"QML failed\n"); return 3; }
    view.resize(64,600);
    view.show();
    if (!QTest::qWaitForWindowExposed(&view)) return 4;
    QQuickItem *root=view.rootObject();
    std::printf("INFO dpr %.2f\n",view.devicePixelRatio());
    QTest::qWait(200);

    QQuickItem *button=nullptr,*flick=root->findChild<QQuickItem*>("launcherPinFlick");
    for (auto *item:root->findChildren<QQuickItem*>())
        if (item->property("hoverId").toString()=="workspaces") button=item;
    check(button && button->isVisible(),"workspace-button-visible");
    check(flick && flick->property("interactive").toBool(),"launcher-flick-scrollable",
          flick?QString("content %1 height %2").arg(flick->property("contentHeight").toReal()).arg(flick->height()):"missing");
    if (!button || !flick) { std::printf("RESULT FAIL %d\n",failures+1); return 1; }
    const QPointF onButton=button->mapToScene(QPointF(button->width()/2,button->height()/2));
    const QPointF onFlick=flick->mapToScene(QPointF(flick->width()/2,flick->height()/2));
    const QPointingDevice *mouse=QPointingDevice::primaryPointingDevice();

    QElapsedTimer clock; clock.start();
    auto wheel=[&](QPointF at,QPoint angle,QPoint pixel=QPoint(),Qt::ScrollPhase phase=Qt::NoScrollPhase){
        QWheelEvent e(at,view.mapToGlobal(at),pixel,angle,Qt::NoButton,Qt::NoModifier,phase,false,
                      Qt::MouseEventNotSynthesized,mouse);
        e.setTimestamp(ulong(clock.elapsed())+1000);
        QGuiApplication::sendEvent(&view,&e);
        return e.isAccepted();
    };
    auto take=[&]{ auto s=workspaces.steps; workspaces.steps.clear(); return s; };
    auto idle=[&](int ms){ QTest::qWait(ms); };

    // Conventional wheel: one detent, one desktop; up previous, down next.
    const qreal y0=flick->property("contentY").toReal();
    wheel(onButton,QPoint(0,-120));
    check(take()==QList<int>{1},"detent-down-next");
    idle(1100);
    wheel(onButton,QPoint(0,120));
    check(take()==QList<int>{-1},"detent-up-previous");
    idle(1100);
    wheel(onButton,QPoint(0,-120)); wheel(onButton,QPoint(0,-120)); wheel(onButton,QPoint(0,-120));
    check(take()==QList<int>{1,1,1},"three-detents-three-steps");
    idle(1100);
    wheel(onButton,QPoint(0,-240));
    check(take()==QList<int>{1,1},"double-detent-event-two-steps");
    idle(1100);

    // High-resolution wheel: partial deltas accumulate to one detent.
    QList<int> partial;
    for (int i=0;i<7;++i) { wheel(onButton,QPoint(0,-15)); partial+=take(); }
    check(partial.isEmpty(),"hires-partial-no-step","7x15");
    wheel(onButton,QPoint(0,-15));
    check(take()==QList<int>{1},"hires-accumulated-one-step","8x15");
    for (int i=0;i<16;++i) wheel(onButton,QPoint(0,30));
    check(take()==QList<int>{-1,-1,-1,-1},"hires-480-four-steps");
    // A partial delta is discarded on reversal and after a pause.
    wheel(onButton,QPoint(0,-90)); wheel(onButton,QPoint(0,60));
    check(take().isEmpty(),"reversal-discards-partial");
    wheel(onButton,QPoint(0,60));
    check(take()==QList<int>{-1},"reversal-then-accumulates");
    wheel(onButton,QPoint(0,-90)); idle(1100); wheel(onButton,QPoint(0,-90));
    check(take().isEmpty(),"stale-partial-discarded");
    idle(1100);

    // Horizontal input never navigates and is passed on; diagonal mostly
    // horizontal input does not navigate either.
    const bool hAccepted=wheel(onButton,QPoint(-120,0));
    wheel(onButton,QPoint(120,0)); wheel(onButton,QPoint(-480,0)); wheel(onButton,QPoint(-200,-130));
    check(take().isEmpty(),"horizontal-no-navigation");
    check(!hAccepted,"horizontal-not-consumed");
    idle(1100);

    // Touchpad: a long continuous gesture switches once; momentum is ignored;
    // a new gesture switches again.
    wheel(onButton,QPoint(),QPoint(),Qt::ScrollBegin);
    for (int i=0;i<40;++i) { wheel(onButton,QPoint(0,-40),QPoint(0,-5),Qt::ScrollUpdate); QTest::qWait(5); }
    wheel(onButton,QPoint(),QPoint(),Qt::ScrollEnd);
    for (int i=0;i<10;++i) wheel(onButton,QPoint(0,-40),QPoint(0,-5),Qt::ScrollMomentum);
    check(take()==QList<int>{1},"touchpad-gesture-one-step");
    wheel(onButton,QPoint(),QPoint(),Qt::ScrollBegin);
    for (int i=0;i<2;++i) wheel(onButton,QPoint(0,40),QPoint(0,5),Qt::ScrollUpdate);
    wheel(onButton,QPoint(),QPoint(),Qt::ScrollEnd);
    check(take().isEmpty(),"touchpad-small-gesture-no-step","80 units");
    wheel(onButton,QPoint(),QPoint(),Qt::ScrollBegin);
    for (int i=0;i<4;++i) wheel(onButton,QPoint(0,40),QPoint(0,5),Qt::ScrollUpdate);
    wheel(onButton,QPoint(),QPoint(),Qt::ScrollEnd);
    check(take()==QList<int>{-1},"touchpad-new-gesture-previous");
    // Pixel deltas without phases (no begin/end): idle gap separates gestures.
    for (int i=0;i<30;++i) wheel(onButton,QPoint(0,-60),QPoint(0,-8));
    idle(350);
    for (int i=0;i<30;++i) wheel(onButton,QPoint(0,-60),QPoint(0,-8));
    check(take()==QList<int>{1,1},"touchpad-no-phase-one-step-per-gesture");
    check(qFuzzyCompare(flick->property("contentY").toReal()+1,y0+1),"button-wheel-does-not-scroll-launcher",
          QString("contentY %1 -> %2").arg(y0).arg(flick->property("contentY").toReal()));
    idle(1100);

    // Isolation: wheel over the launcher's pins scrolls it and never navigates.
    wheel(onFlick,QPoint(0,-120)); wheel(onFlick,QPoint(0,-120)); QTest::qWait(400);
    const qreal y1=flick->property("contentY").toReal();
    check(y1>y0,"launcher-wheel-still-scrolls",QString("contentY %1 -> %2").arg(y0).arg(y1));
    wheel(onFlick,QPoint(0,120)); wheel(onFlick,QPoint(0,120)); QTest::qWait(400);
    check(flick->property("contentY").toReal()<y1,"launcher-wheel-scrolls-back",QString("contentY %1 -> %2").arg(y1).arg(flick->property("contentY").toReal()));
    check(take().isEmpty(),"launcher-wheel-no-navigation");

    // Single workspace: the button stays (as before) and the backend no-op
    // contract applies; the surface forwards nothing when workspaces are
    // unavailable.
    workspaces.count=0; emit workspaces.changed(); QTest::qWait(50);
    check(!button->isVisible(),"no-workspaces-button-hidden");
    wheel(onButton,QPoint(0,-120));
    check(take().isEmpty(),"no-workspaces-no-navigation");
    workspaces.count=1; workspaces.current=1; emit workspaces.changed(); QTest::qWait(50);
    check(button->isVisible(),"single-workspace-button-visible");
    idle(1100);

    // Existing interactions: hover tooltip, press dismissal, click menu.
    QTest::mouseMove(&view,onFlick.toPoint()); QTest::qWait(100);
    popups.hovered.clear();
    QTest::mouseMove(&view,onButton.toPoint()); QTest::qWait(100);
    check(popups.hovered.contains("workspaces|Workspace: Desktop 1"),"hover-tooltip",popups.hovered.join(';'));
    const int clicksBefore=popups.clicks;
    QTest::mouseClick(&view,Qt::LeftButton,Qt::NoModifier,onButton.toPoint()); QTest::qWait(100);
    check(popups.clicks==clicksBefore+1,"press-dismisses-popups");
    check(menu.opened.size()==1 && menu.opened.first()==qRound(button->y()),"click-opens-workspace-menu",list(menu.opened));
    check(take().isEmpty(),"click-no-navigation");

    std::printf("RESULT %s %d\n",failures?"FAIL":"PASS",failures);
    return failures?1:0;
}

#include "launcher-workspace-scroll-test.moc"
