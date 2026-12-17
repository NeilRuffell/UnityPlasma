// Offscreen fixture for animated launcher pin reordering (Unity 7.4.5
// Launcher.cpp ACTION_DRAG_ICON). Loads the real StandaloneLauncher.qml /
// LauncherSurface.qml with a mock catalog whose movePinTo persists like the
// real one (one write, pinsChanged). Drives real pointer events for the drag
// thresholds and the pointer-grab fallback, and real window-level drag events
// (QDragEnter/Move/Leave/Drop with the launcher pin MIME type) for the
// platform drag path. The platform drag source (QDrag::exec, the compositor's
// drag icon) is not available offscreen; nested KWin covers it.
// Evidence level: offscreen fixture, not compositor.
#include <QGuiApplication>
#include <QDragEnterEvent>
#include <QDragLeaveEvent>
#include <QDragMoveEvent>
#include <QDropEvent>
#include <QElapsedTimer>
#include <QMimeData>
#include <QQmlComponent>
#include <QQmlContext>
#include <QQmlEngine>
#include <QQmlExpression>
#include <QQmlListReference>
#include <QQuickItem>
#include <QQuickView>
#include <QSignalSpy>
#include <QTest>
#include <QVariantMap>
#include <cmath>
#include <cstdio>

class MockWindows : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList entries READ entries NOTIFY entriesChanged)
    Q_PROPERTY(QVariantMap outputDesktops READ outputDesktops NOTIFY desktopStateChanged)
    Q_PROPERTY(QString activeDesktop READ activeDesktop NOTIFY desktopStateChanged)
public:
    QVariantList rows;
    QVariantList entries() const { return rows; }
    QVariantMap outputDesktops() const { return {}; }
    QString activeDesktop() const { return {}; }
    Q_INVOKABLE bool request(int,const QString &) { return true; }
    Q_INVOKABLE int spread(const QVariantList &) { return 0; }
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
    // "missing" is pinned but absent from the catalog (no tile): the visible
    // slot must map to the right persistent index around it.
    QStringList pins;
    int writes=0;
    QStringList launched;
    QVariantList catalog() const {
        QVariantList c;
        for (const auto &id:{"a","b","c","d","e","f","g","h","i","j","k","l","vlc"})
            c.append(QVariantMap{{"identity",id},{"name",QString(id).toUpper()},{"icon","application-x-executable"}});
        return c;
    }
    QStringList pinIds() const { return pins; }
    Q_INVOKABLE void launch(const QString &id) { launched.append(id); }
    Q_INVOKABLE void setPinned(const QString &,bool) {}
    Q_INVOKABLE void movePin(const QString &,int) {}
    Q_INVOKABLE void openTrash() {}
    Q_INVOKABLE bool movePinTo(const QString &id,int index) {
        const auto from=pins.indexOf(id);
        if (from<0 || index<0 || index>=pins.size()) return false;
        if (from==index) return true;
        pins.move(from,index); ++writes; emit pinsChanged();
        return true;
    }
    void set(const QStringList &p) { pins=p; emit pinsChanged(); }
signals:
    void pinsChanged();
};

namespace {
int failures=0;
void check(bool ok,const char *name,const QString &detail=QString())
{
    std::printf("%s %s %s\n",ok?"PASS":"FAIL",name,qPrintable(detail));
    std::fflush(stdout);
    if (!ok) ++failures;
}
void collect(QQuickItem *item,QList<QQuickItem*> &out)
{
    for (auto *child:item->childItems()) {
        if (!child->property("customPinIdentity").toString().isEmpty() || child->property("liveTask").toBool()) out.append(child);
        collect(child,out);
    }
}
}

int main(int argc,char **argv)
{
    QGuiApplication app(argc,argv);
    if (app.arguments().size()!=2) { std::fprintf(stderr,"usage: launcher-reorder-test LAUNCHER_UI_DIR\n"); return 2; }
    MockWindows windows; MockApplications applications;
    applications.pins={"a","b","missing","c","d","e"};
    windows.rows={QVariantMap{{"key",1},{"uuid","{1}"},{"caption","VLC"},{"appId","vlc"},{"icon","vlc"},
        {"geometry",QRect(200,100,400,300)},{"pid",1},{"pin",QString()},{"active",false},{"minimized",false},
        {"desktops",QStringList()},{"onAllDesktops",true}}};
    QQuickView view;
    auto *ctx=view.rootContext();
    ctx->setContextProperty("unityWindowBackend",&windows);
    ctx->setContextProperty("unityApplications",&applications);
    ctx->setContextProperty("unityDesktopFiles",nullptr);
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
    QQuickItem *root=view.rootObject();
    root->setProperty("systemDrag",false);
    auto eval=[&](const QString &js){ QQmlExpression e(qmlContext(root),root,js); auto v=e.evaluate();
        if (e.hasError()) { std::printf("INFO eval error %s: %s\n",qPrintable(js),qPrintable(e.error().toString())); }
        return v; };
    std::printf("INFO dpr %.2f\n",view.devicePixelRatio());
    const int pitch=59;

    // Kirigami's duration facility drives every animation.
    {
        QQmlComponent units(view.engine());
        units.setData("import QtQuick\nimport org.kde.kirigami as Kirigami\nQtObject { property int d: Kirigami.Units.longDuration }",QUrl());
        std::unique_ptr<QObject> o(units.create());
        const int kd=o ? o->property("d").toInt() : -1;
        check(kd>0 && eval("animationDuration").toInt()==kd && eval("reorderDuration").toInt()==kd
              && eval("dragOutDuration").toInt()==qRound(kd*5/8.0) && eval("reorderAnimated").toBool(),
              "durations-from-kirigami-units",QString("longDuration %1 reorder %2 dragOut %3").arg(kd)
              .arg(eval("reorderDuration").toInt()).arg(eval("dragOutDuration").toInt()));
    }
    QSignalSpy rowsRebuilt(root,SIGNAL(customPinRowsChanged()));
    QSignalSpy evidence(root,SIGNAL(pinDragEvidence(QVariant)));
    auto tiles=[&]{
        QList<QQuickItem*> items; collect(view.contentItem(),items);
        QList<QQuickItem*> pins; QQuickItem *live=nullptr;
        for (auto *t:items) { if (t->property("liveTask").toBool()) live=t; else pins.append(t); }
        std::sort(pins.begin(),pins.end(),[](QQuickItem *a,QQuickItem *b){ return a->property("index").toInt()<b->property("index").toInt(); });
        return std::pair{pins,live};
    };
    // Rendered offset: the sum of the tile's Translate transforms (current animated value).
    auto shift=[&](QQuickItem *t){
        QQmlListReference list(t,"transform");
        double y=0; for (qsizetype i=0;i<list.count();++i) y+=list.at(i)->property("y").toDouble();
        return y;
    };
    auto order=[&]{ QStringList o; for (auto *t:tiles().first) o<<t->property("customPinIdentity").toString(); return o; };
    auto center=[&](int index){ return eval(QString("slotCenter(%1)").arg(index)).toDouble(); };
    auto pinPoint=[&](int index){ return QPoint(32,qRound(center(index))); };
    auto shifts=[&]{ QStringList s; auto [p,l]=tiles(); for (auto *t:p) s<<QString::number(shift(t)); if (l) s<<"live:"+QString::number(shift(l)); return s.join(' '); };
    auto settled=[&](const QList<double> &want,double live){
        auto [p,l]=tiles();
        if (p.size()!=want.size() || !l) return false;
        for (int i=0;i<p.size();++i) if (std::abs(shift(p[i])-want[i])>0.01) return false;
        return std::abs(shift(l)-live)<0.01;
    };
    const auto initial=tiles();
    check(order()==QStringList({"a","b","c","d","e"}) && initial.second,"initial-rows",order().join(','));
    const double firstCenter=center(0);
    const int dur=eval("reorderDuration").toInt(), outDur=eval("dragOutDuration").toInt();

    // 1. Thresholds: 14 px is inside Unity's 15 px deadzone, 15 px starts the drag.
    const QPoint b=pinPoint(1);
    QTest::mousePress(&view,Qt::LeftButton,Qt::NoModifier,b);
    QTest::mouseMove(&view,b+QPoint(0,14),20);
    check(eval("draggedPin").toString().isEmpty(),"deadzone-14px-no-drag");
    QTest::mouseMove(&view,b+QPoint(0,15),20);
    check(eval("draggedPin").toString()=="b" && eval("dragSource").toInt()==1 && eval("dragIconShown").toBool(),
          "deadzone-15px-starts-drag",eval("draggedPin").toString());
    check(tiles().first.value(1) && tiles().first[1]->opacity()==0,"dragged-tile-hidden");
    QTest::mouseRelease(&view,Qt::LeftButton,Qt::NoModifier,b+QPoint(0,15),20);
    QTest::qWait(dur+100);
    check(applications.writes==0 && order()==QStringList({"a","b","c","d","e"}) && eval("draggedPin").toString().isEmpty()
          && tiles().first[1]->opacity()==1,"small-drag-drops-unchanged");
    // Hold: no movement for 250 ms starts the drag (START_DRAGICON_DURATION).
    QTest::mousePress(&view,Qt::LeftButton,Qt::NoModifier,b);
    QTest::qWait(150);
    const bool early=!eval("draggedPin").toString().isEmpty();
    QTest::qWait(200);
    check(!early && eval("draggedPin").toString()=="b","hold-250ms-starts-drag");
    QTest::mouseRelease(&view,Qt::LeftButton,Qt::NoModifier,b,20);
    QTest::qWait(dur+100);
    check(applications.writes==0 && eval("draggedPin").toString().isEmpty(),"hold-release-unchanged");
    // A short click still activates (launch, not drag).
    QTest::mouseClick(&view,Qt::LeftButton,Qt::NoModifier,b);
    QTest::qWait(50);
    check(applications.launched==QStringList({"b"}) && eval("draggedPin").toString().isEmpty(),"click-still-launches",applications.launched.join(','));

    // 2. Gap animation through real pointer movement (pointer-grab fallback).
    const auto before=tiles();
    const int rebuildsBefore=rowsRebuilt.count();
    QTest::mousePress(&view,Qt::LeftButton,Qt::NoModifier,b);
    QTest::mouseMove(&view,b+QPoint(0,20),10);
    QTest::mouseMove(&view,pinPoint(3),10);   // over d: insertion slot 3
    check(eval("dragTarget").toInt()==3,"target-slot-3",QString::number(eval("dragTarget").toInt()));
    QTest::qWait(dur/2);
    {
        auto [p,l]=tiles();
        const double mid=shift(p[2]);
        check(mid<-1 && mid>-pitch+1,"gap-animates-not-jumps",QString("c at %1 ms: %2").arg(dur/2).arg(mid));
    }
    QTest::qWait(dur+60);
    check(settled({0,0,-pitch,-pitch,0},0),"gap-at-slot-3",shifts());
    // Logical coordinates: unaffected by delegate transforms.
    check(std::abs(center(0)-firstCenter)<0.01,"slot-centres-ignore-transforms");
    // Pointer moves within one slot: no state change, no evidence, no rebuild, no write.
    const int ev=evidence.count();
    for (int i=0;i<20;++i) QTest::mouseMove(&view,pinPoint(3)+QPoint(0,(i%5)-2),2);
    check(evidence.count()==ev && rowsRebuilt.count()==rebuildsBefore && applications.writes==0,"motion-within-slot-quiet",
          QString("evidence +%1 rebuilds +%2").arg(evidence.count()-ev).arg(rowsRebuilt.count()-rebuildsBefore));

    // 3. Rapid direction changes: continuous (no jumps), correct final gap.
    {
        QElapsedTimer t; t.start();
        double last=shift(tiles().first[2]); double worst=0; qint64 lastT=0;
        const QList<int> path{0,4,1,4,2,0};
        for (int k=0;k<path.size();++k) {
            QTest::mouseMove(&view,pinPoint(path[k]),1);
            for (int s=0;s<4;++s) {
                QTest::qWait(10);
                const double now=shift(tiles().first[2]); const qint64 tt=t.elapsed();
                // Animation clock and test clock tick independently: one frame of slack.
                const double allowed=pitch*double(tt-lastT+20)/dur+1;
                worst=std::max(worst,std::abs(now-last)-allowed);
                last=now; lastT=tt;
            }
        }
        check(worst<=0,"direction-changes-continuous",QString("worst excess %1 px").arg(worst));
        QTest::qWait(dur+60);
        check(eval("dragTarget").toInt()==0 && settled({pitch,0,0,0,0},0),"gap-at-first-slot",shifts());
        // Row 0 is now drawn one pitch lower; the slot under the pointer is
        // still found from the logical layout.
        QTest::mouseMove(&view,QPoint(32,qRound(firstCenter+2*pitch)),1);
        check(eval("dragTarget").toInt()==2,"target-from-logical-not-animated",QString::number(eval("dragTarget").toInt()));
        QTest::mouseMove(&view,pinPoint(0),1);
        QTest::qWait(dur+60);
    }
    check(tiles().first==before.first && tiles().second==before.second,"delegates-reused-during-drag");

    // 4. Leaving the launcher closes the gap; returning opens it at the pointer.
    QTest::mouseMove(&view,QPoint(200,qRound(center(2))),5);
    check(!eval("dragInside").toBool(),"left-launcher");
    QTest::qWait(outDur/2);
    {
        const double mid=shift(tiles().first[0]);
        check(mid>1 && mid<pitch-1,"gap-closing-animates",QString::number(mid));
    }
    QTest::qWait(dur+60);
    check(settled({0,0,-pitch,-pitch,-pitch},-pitch),"gap-closed-outside",shifts());
    QTest::mouseMove(&view,pinPoint(4),5);
    QTest::qWait(dur+60);
    check(eval("dragInside").toBool() && eval("dragTarget").toInt()==4 && settled({0,0,-pitch,-pitch,-pitch},0),
          "gap-reopens-at-last-slot",shifts());
    // 5. Drop at the last slot: one write, persisted order, no jump.
    QTest::mouseRelease(&view,Qt::LeftButton,Qt::NoModifier,pinPoint(4),5);
    check(eval("dropPending").toBool() || applications.writes==1,"drop-pending-holds-gap");
    QTest::qWait(30);
    check(applications.writes==1 && applications.pins==QStringList({"a","missing","c","d","e","b"}),
          "drop-last-persisted",applications.pins.join(','));
    check(order()==QStringList({"a","c","d","e","b"}) && settled({0,0,0,0,0},0) && eval("draggedPin").toString().isEmpty(),
          "after-drop-no-offsets",order().join(',')+" "+shifts());
    QTest::qWait(outDur+60);
    check(tiles().first[4]->opacity()==1 && settled({0,0,0,0,0},0),"landed",shifts());

    // 6. Platform drag path: window drag events with the pin MIME type.
    auto mime=[&](const QString &id){ auto *m=new QMimeData; m->setData("application/x-unityqt-launcher-pin",id.toUtf8()); return m; };
    auto dragEnter=[&](QMimeData *m,QPoint p){ QDragEnterEvent e(p,Qt::MoveAction,m,Qt::LeftButton,Qt::NoModifier); QCoreApplication::sendEvent(&view,&e); return e.isAccepted(); };
    auto dragMove=[&](QMimeData *m,QPoint p){ QDragMoveEvent e(p,Qt::MoveAction,m,Qt::LeftButton,Qt::NoModifier); QCoreApplication::sendEvent(&view,&e); };
    auto dragLeave=[&]{ QDragLeaveEvent e; QCoreApplication::sendEvent(&view,&e); };
    auto drop=[&](QMimeData *m,QPoint p){ QDropEvent e(QPointF(p),Qt::MoveAction,m,Qt::LeftButton,Qt::NoModifier); QCoreApplication::sendEvent(&view,&e); return e.isAccepted(); };
    {
        // A foreign drag with the type but no launcher drag in progress is refused.
        std::unique_ptr<QMimeData> stray(mime("e"));
        check(!dragEnter(stray.get(),pinPoint(1)) && eval("draggedPin").toString().isEmpty(),"foreign-drag-refused");
        dragLeave();
        // Begin as the pointer handler does (the platform drag itself needs a compositor).
        eval(QString("beginPinDrag('e',%1)").arg(center(3)));
        root->setProperty("dragIconShown",true);
        std::unique_ptr<QMimeData> m(mime("e"));
        dragEnter(m.get(),pinPoint(3));   // the platform drag starts over the tile
        dragLeave();                      // and leaves to the desktop at once
        QTest::qWait(dur+60);
        check(!eval("dragInside").toBool() && settled({0,0,0,0,-pitch},-pitch),"platform-leave-closes-gap",shifts());
        check(dragEnter(m.get(),pinPoint(0)) && eval("dragInside").toBool() && eval("dragTarget").toInt()==0,"platform-enter-first-slot");
        dragMove(m.get(),pinPoint(2));
        QTest::qWait(dur+60);
        check(eval("dragTarget").toInt()==2 && settled({0,0,pitch,0,0},0),"platform-move-gap",shifts());
        // Escape / drop elsewhere: the platform drag finishes without a drop.
        dragLeave();
        eval("finishPinDrag(false)");
        QTest::qWait(dur+60);
        check(applications.writes==1 && order()==QStringList({"a","c","d","e","b"}) && settled({0,0,0,0,0},0)
              && tiles().first[3]->opacity()==1,"cancel-restores-order",order().join(',')+" "+shifts());
        // Cancel while inside, after reordering: tiles slide back, no write.
        eval(QString("beginPinDrag('a',%1)").arg(center(0)));
        dragEnter(m.get(),pinPoint(3));
        QTest::qWait(dur+60);
        eval("finishPinDrag(false)");
        dragLeave();
        QTest::qWait(dur/2);
        const double mid=shift(tiles().first[1]);
        QTest::qWait(dur+60);
        check(applications.writes==1 && mid<-1 && settled({0,0,0,0,0},0),"cancel-inside-slides-back",QString("mid %1; %2").arg(mid).arg(shifts()));
        // Drop at the first slot through the drop event.
        eval(QString("beginPinDrag('d',%1)").arg(center(2)));
        dragEnter(m.get(),pinPoint(1));
        dragMove(m.get(),pinPoint(0));
        check(drop(m.get(),pinPoint(0)),"platform-drop-accepted");
        QTest::qWait(30);
        check(applications.writes==2 && applications.pins==QStringList({"d","a","missing","c","e","b"}) && order()==QStringList({"d","a","c","e","b"}),
              "platform-drop-first-persisted",applications.pins.join(','));
        QTest::qWait(dur+100);
        // Slot after a pin that has no tile: persistent index skips it correctly.
        eval(QString("beginPinDrag('b',%1)").arg(center(4)));
        dragEnter(m.get(),pinPoint(2));
        drop(m.get(),pinPoint(2));
        QTest::qWait(30);
        check(applications.pins==QStringList({"d","a","missing","b","c","e"}) && order()==QStringList({"d","a","b","c","e"}),
              "drop-around-hidden-pin",applications.pins.join(','));
        QTest::qWait(dur+100);
        applications.set({"d","a","missing","c","e","b"});
        QTest::qWait(50);
    }
    QTest::qWait(dur+100);

    // 7. Settled means idle: no frames at all once animations have finished.
    {
        QSignalSpy frames(&view,&QQuickWindow::frameSwapped);
        QTest::qWait(1000);
        check(frames.count()==0,"idle-after-settle-no-frames",QString::number(frames.count()));
    }

    // 8. Animation speed: disabled (Kirigami 1 ms) is instantaneous; 2x is slower.
    root->setProperty("animationDuration",1);
    check(!eval("reorderAnimated").toBool(),"animations-disabled-flag");
    eval(QString("beginPinDrag('c',%1)").arg(center(2)));
    root->setProperty("dragIconShown",true);
    {
        std::unique_ptr<QMimeData> m(mime("c"));
        dragEnter(m.get(),pinPoint(4));
        check(settled({0,0,0,-pitch,-pitch},0),"disabled-gap-immediate",shifts());
        dragLeave();
        check(settled({0,0,0,-pitch,-pitch},-pitch),"disabled-close-immediate",shifts());
        eval("finishPinDrag(false)");
        check(settled({0,0,0,0,0},0),"disabled-restore-immediate",shifts());
        root->setProperty("animationDuration",400);
        eval(QString("beginPinDrag('c',%1)").arg(center(2)));
        root->setProperty("dragIconShown",true);
        dragEnter(m.get(),pinPoint(4));
        QTest::qWait(250);
        const double mid=shift(tiles().first[3]);
        QTest::qWait(300);
        check(mid<-1 && mid>-pitch+1 && settled({0,0,0,-pitch,-pitch},0),"slow-speed-400ms",QString("at 250 ms %1").arg(mid));
        eval("finishPinDrag(false)"); dragLeave();
        root->setProperty("animationDuration",200);
        QTest::qWait(500);
    }

    // 9. Automatic scrolling with an overflowing launcher (12 pins, short view).
    applications.set({"a","b","c","d","e","f","g","h","i","j","k","l"});
    view.resize(64,520);
    QTest::qWait(200);
    {
        QObject *flick=root->findChild<QObject*>("launcherPinFlick");
        const double h=flick ? flick->property("height").toDouble() : 0;
        check(flick && flick->property("contentHeight").toDouble()>h,"overflow-setup");
        std::unique_ptr<QMimeData> m(mime("a"));
        eval(QString("beginPinDrag('a',%1)").arg(center(0)));
        root->setProperty("dragIconShown",true);
        auto *flickItem=qobject_cast<QQuickItem*>(flick);
        const int bottomEdge=qRound(flickItem->mapToItem(root,QPointF(0,flickItem->height())).y())-8;
        dragEnter(m.get(),QPoint(32,bottomEdge));
        dragMove(m.get(),QPoint(32,bottomEdge));
        check(eval("scrollEdge").toBool(),"scroll-edge-active");
        QTest::qWait(600);
        const double scrolled=flick->property("contentY").toDouble();
        const int target=eval("dragTarget").toInt();
        check(scrolled>0 && target>5,"auto-scroll-advances-target",QString("contentY %1 target %2").arg(scrolled).arg(target));
        dragMove(m.get(),QPoint(32,bottomEdge-120));
        check(!eval("scrollEdge").toBool(),"scroll-stops-outside-band");
        const double stopped=flick->property("contentY").toDouble();
        QTest::qWait(300);
        QObject *scrollTimer=root->findChild<QObject*>("launcherScrollTimer");
        check(flick->property("contentY").toDouble()==stopped && scrollTimer && !scrollTimer->property("running").toBool(),
              "no-scroll-timer-when-idle");
        const int finalTarget=eval("dragTarget").toInt();
        check(drop(m.get(),QPoint(32,bottomEdge-120)),"scroll-drop-accepted");
        QTest::qWait(30);
        check(applications.pins.indexOf("a")==finalTarget,"scroll-drop-persisted",applications.pins.join(','));
    }

    // 10. Evidence: one line per state change, never per motion.
    {
        QStringList kinds; for (const auto &a:evidence) kinds<<a.at(0).toMap().value("event").toString();
        check(kinds.contains("start") && kinds.contains("target") && kinds.contains("leave") && kinds.contains("enter")
              && kinds.contains("drop") && kinds.contains("cancel") && evidence.count()<200,"evidence-state-changes",
              QString("%1 events").arg(evidence.count()));
    }
    std::printf("RESULT %s failures=%d\n",failures?"FAIL":"PASS",failures);
    return failures?1:0;
}
#include "launcher-reorder-test.moc"
