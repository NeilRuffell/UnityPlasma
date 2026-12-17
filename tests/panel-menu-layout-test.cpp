// Offscreen fixture for the persistent global menu layout.
// Loads the real StandalonePanel.qml/PanelSurface.qml with mock native
// backends. Evidence level: offscreen fixture. It verifies application-name
// resolution, persistent (hover-free) menu visibility, the title-width-derived
// menu position, maximized controls placement, focus changes, missing menus,
// long names and constrained widths; it does not exercise KWin or D-BusMenu.
#include <QFile>
#include <QHash>
#include <QGuiApplication>
#include <QQmlContext>
#include <QQmlExpression>
#include <QQuickItem>
#include <QQuickView>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTest>
#include <QVariantMap>
#include <cmath>
#include <cstdio>

class MockWindows : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList entries READ entries NOTIFY entriesChanged)
    Q_PROPERTY(bool panelDragAvailable READ panelDragAvailable CONSTANT)
public:
    QVariantList rows;
    QStringList requests;
    QVariantList entries() const { return rows; }
    bool panelDragAvailable() const { return true; }
    Q_INVOKABLE bool beginPanelMove(int) { return true; }
    Q_INVOKABLE bool request(int key,const QString &action) { requests.append(QString::number(key)+":"+action); return true; }
    void set(const QVariantList &r) { rows=r; emit entriesChanged(); }
signals:
    void entriesChanged();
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

// Stands in for ApplicationIdentity (tested separately in
// application-identity-test): a fixed app_id -> desktop entry Name table, as
// the resolver would return it, including a desktop ID that differs from the
// app_id (resolved by the libtaskmanager port in the real resolver).
class MockIdentity : public QObject {
    Q_OBJECT
public:
    QStringList calls;
    Q_INVOKABLE QVariantMap resolve(const QString &appId,int pid) {
        calls.append(appId+"/"+QString::number(pid));
        static const QHash<QString,QString> names={{"org.example.Short","Ed"},
            {"org.example.Writer","Example Document Writer Professional Edition"},
            {"mismatched-app-id","Class Matched"}};
        if (!names.contains(appId)) return {};
        return {{"desktopId",appId+".desktop"},{"name",names.value(appId)},{"method","mock"}};
    }
};

namespace {
int failures=0;
void check(bool ok,const char *name,const QString &detail=QString())
{
    std::printf("%s %s %s\n",ok?"PASS":"FAIL",name,qPrintable(detail));
    if (!ok) ++failures;
}
QVariantMap row(int key,const QString &appId,bool maximized=false,bool active=true)
{
    return {{"key",key},{"uuid","{00000000-0000-0000-0000-00000000000"+QString::number(key)+"}"},
        {"caption","Document "+QString::number(key)+" - Caption"},{"appId",appId},{"icon","application-x-executable"},
        {"geometry",QRect(64,24,200,150)},{"pid",1000+key},{"menuService",""},{"menuPath",""},
        {"active",active},{"minimized",false},{"maximized",maximized},{"closable",true},
        {"minimizable",true},{"maximizable",true},{"fullscreen",false},{"movable",true}};
}
QVariantList menuList(int n)
{
    static const char *labels[]={"_File","_Edit","_View","_Insert","F_ormat","_Tools","_Window","_Help"};
    QVariantList r;
    for (int i=0;i<n;++i) r.append(QVariantMap{{"id",10+i},{"label",labels[i%8]},{"enabled",i!=1}});
    return r;
}
}

int main(int argc,char **argv)
{
    QGuiApplication app(argc,argv);
    if (app.arguments().size()<2) { std::fprintf(stderr,"usage: panel-menu-layout-test PANEL_UI_DIR [CAPTURE_PREFIX]\n"); return 2; }
    const QString capturePrefix=app.arguments().value(2);
    MockWindows windows; MockMenus menus; MockPopup popup; MockIdentity identity;
    QQuickView view;
    auto *ctx=view.rootContext();
    ctx->setContextProperty("unityWindowBackend",&windows);
    ctx->setContextProperty("unityMenuBackend",&menus);
    ctx->setContextProperty("unityMenuPopup",&popup);
    ctx->setContextProperty("unityApplicationIdentity",&identity);
    ctx->setContextProperty("unityIndicators",nullptr);
    ctx->setContextProperty("unityIndicatorMenu",nullptr);
    ctx->setContextProperty("unityTrayModel",nullptr);
    ctx->setContextProperty("unityTrayMenu",nullptr);
    ctx->setContextProperty("unitySessionMenu",nullptr);
    ctx->setContextProperty("unityTrayPrimary",true);
    // Production visibility rules: nothing is forced for determinism.
    ctx->setContextProperty("unityNativeActions",true);
    view.setResizeMode(QQuickView::SizeRootObjectToView);
    view.setSource(QUrl::fromLocalFile(app.arguments().at(1)+"/StandalonePanel.qml"));
    if (view.status()!=QQuickView::Ready || !view.rootObject()) return 3;
    view.resize(1366,24);
    view.show();
    if (!QTest::qWaitForWindowExposed(&view)) return 4;
    QObject *root=view.rootObject();
    auto *titleLabel=root->findChild<QQuickItem*>("titleLabel");
    if (!titleLabel) return 5;
    auto eval=[&](const QString &js){ QQmlExpression e(ctx,root,js); return e.evaluate(); };
    auto num=[&](const QString &js){ return eval(js).toDouble(); };
    auto settle=[&]{ QTest::qWait(30); };
    // Optional review captures of each layout state (not compared to references).
    auto capture=[&](const char *name){
        if (!capturePrefix.isEmpty()) view.grabWindow().save(capturePrefix+"-"+name+".png");
    };
    auto state=[&]{
        return QString("title=%1 titleVisible=%2 titleW=%3 implicit=%4 menuX=%5 menus=%6 controls=%7 hover=%8")
            .arg(eval("titleText").toString()).arg(eval("titleItem.visible").toBool())
            .arg(num("titleItem.width")).arg(titleLabel->implicitWidth()).arg(num("menuSlot.x"))
            .arg(eval("menuVisible").toBool()).arg(eval("controlsVisible").toBool()).arg(eval("pointerOverPanel").toBool());
    };
    // Expected menu start from the rendered title width.
    auto expectedMenuX=[&]{ return std::ceil(num("titleItem.x")+num("titleItem.width"))+num("menuTitleGap"); };
    auto labelX=[&](const QString &label){
        const auto o=QJsonDocument::fromJson(eval(QString("fixtureMenuPoint(%1,'%2')").arg(num("activeRow ? activeRow.pid : 0")).arg(label)).toString().toUtf8()).object();
        return o.isEmpty()?-1:o.value("x").toInt();
    };

    // 1. Non-maximized, menus exported, no hover.
    windows.set({row(1,"org.example.Short")}); menus.set(1,menuList(4)); settle();
    check(eval("titleText").toString()=="Ed","application-name-not-caption",state());
    check(eval("titleItem.visible").toBool() && eval("menuVisible").toBool() && eval("menuSlot.visible").toBool(),"title-and-menus-visible-without-hover",state());
    check(!eval("controlsVisible").toBool(),"restored-window-no-controls",state());
    check(std::abs(num("menuSlot.x")-expectedMenuX())<0.01,"menu-starts-at-rendered-title-width",state());
    check(std::abs(num("titleItem.width")-titleLabel->implicitWidth())<0.01 && !eval("titleTruncated").toBool(),"short-title-full-rendered-width",state());
    check(std::abs(num("titleItem.x")-std::round(6*view.devicePixelRatio())/view.devicePixelRatio())<0.001,"title-keeps-existing-position",state());
    const int fileShort=labelX("File");
    check(fileShort>num("titleItem.x")+num("titleItem.width"),"first-menu-right-of-title",QString::number(fileShort));
    capture("restored-short");
    const double shortMenuX=num("menuSlot.x"), shortTitleWidth=titleLabel->implicitWidth(), titleX=num("titleItem.x");

    // 2. Focus change to another application: name and position follow.
    windows.set({row(1,"org.example.Short",false,false),row(2,"org.example.Writer")}); menus.set(2,menuList(4)); settle();
    check(eval("titleText").toString()=="Example Document Writer Professional Edition","focus-change-updates-name",state());
    check(std::abs(num("menuSlot.x")-expectedMenuX())<0.01 && num("menuSlot.x")>shortMenuX,"menu-position-follows-new-title-width",state());
    // Same rounding as the runtime: the title starts at its DPR-aligned x,
    // not at 6, so ceil() of the right edge must use that x.
    check(std::abs((num("menuSlot.x")-shortMenuX)-(std::ceil(titleX+titleLabel->implicitWidth())-std::ceil(titleX+shortTitleWidth)))<0.01,
          "menu-offset-equals-rendered-width-difference",state());
    capture("restored-long");
    // Click dispatch with the new layout.
    popup.opened.clear();
    {
        const auto o=QJsonDocument::fromJson(eval("fixtureMenuPoint(1002,'File')").toString().toUtf8()).object();
        const QPoint p(o.value("x").toInt(),o.value("y").toInt());
        QTest::mouseClick(&view,Qt::LeftButton,{},p); settle();
        check(popup.opened.size()==1 && popup.opened.first().startsWith("2/10/"),"menu-click-opens-native-dropdown",popup.opened.join(","));
        // Leave the panel: visibility must not depend on hover.
        QHoverEvent leave(QEvent::HoverLeave,QPointF(-1,-1),QPointF(-1,-1),QPointF(p));
        QCoreApplication::sendEvent(&view,&leave); settle();
        check(eval("menuVisible").toBool() && eval("titleItem.visible").toBool(),"menus-stay-after-pointer-leaves",state());
    }

    // 3. Maximize: controls replace the name; menus at their existing position.
    windows.set({row(2,"org.example.Writer",true)}); settle();
    check(eval("controlsVisible").toBool() && !eval("titleItem.visible").toBool(),"maximized-controls-replace-name",state());
    check(num("menuSlot.x")==4+3*19+4 && eval("menuVisible").toBool(),"maximized-menu-existing-position",state());
    check(num("controlsItem.x")==4,"controls-existing-position",QString::number(num("controlsItem.x")));
    // With the staged original window artwork (stage-window-art.py), the
    // existing controls must actually load. Unstaged cloud runs skip this.
    if (QFile::exists(app.arguments().at(1)+"/generated/buttons/assets.js")) {
        (void)QTest::qWaitFor([&]{ return eval("controlsReady").toBool(); },2000);
        check(eval("controlsReady").toBool(),"controls-artwork-loaded",state());
    }
    capture("maximized");

    // 4. Restore: back to name + following menus.
    windows.set({row(2,"org.example.Writer",false)}); settle();
    check(!eval("controlsVisible").toBool() && eval("titleItem.visible").toBool() &&
          std::abs(num("menuSlot.x")-expectedMenuX())<0.01,"restore-returns-to-name-layout",state());

    // 5. No exported menus.
    menus.set(-1,{}); settle();
    check(eval("titleItem.visible").toBool() && !eval("menuVisible").toBool() && eval("titleText").toString().startsWith("Example"),"no-menus-name-only",state());
    windows.set({row(2,"org.example.Writer",true)}); settle();
    check(eval("controlsVisible").toBool() && !eval("titleItem.visible").toBool() && !eval("menuVisible").toBool(),"no-menus-maximized-controls-only",state());

    // 6. Name resolution fallbacks.
    windows.set({row(3,"mismatched-app-id")}); settle();
    check(eval("titleText").toString()=="Class Matched" && identity.calls.contains("mismatched-app-id/1003"),
          "resolver-name-for-mismatched-app-id",identity.calls.join(","));
    windows.set({row(4,"org.example.unknown")}); settle();
    check(eval("titleText").toString()=="org.example.unknown","no-desktop-entry-app-id",state());
    windows.set({row(5,"")}); settle();
    check(eval("titleText").toString()=="Document 5 - Caption","no-app-id-caption",state());
    windows.set({}); settle();
    check(eval("titleText").toString()=="Ubuntu Desktop" && !eval("menuVisible").toBool(),"no-active-window",state());

    // 7. Constrained width with a long name and many menus.
    view.resize(560,24); settle();
    windows.set({row(2,"org.example.Writer")}); menus.set(2,menuList(8)); settle();
    const double avail=num("titleAvailable");
    check(eval("titleTruncated").toBool() && num("titleItem.width")>=avail/3-0.01 && num("titleItem.width")<titleLabel->implicitWidth(),
          "long-name-elided-keeps-third",state()+QString(" avail=%1").arg(avail));
    check(std::abs(num("menuSlot.x")-expectedMenuX())<0.01 && num("menuSlot.x")+num("menuSlot.width")<=num("indicatorArea.x")-8+0.01,
          "constrained-menus-within-panel",state());
    capture("constrained");
    // Enough room: the full name and menus fit without elision.
    view.resize(1366,24); settle();
    check(!eval("titleTruncated").toBool() && std::abs(num("titleItem.width")-titleLabel->implicitWidth())<0.01,"wide-panel-no-elision",state());

    // 8. Fonts unchanged.
    const QFont tf=eval("renderedTitleFont").value<QFont>(), nf=eval("nativeTitleFont").value<QFont>();
    check(tf.family()==nf.family() && tf.pointSizeF()==11 && tf.weight()==QFont::Bold,"title-font-unchanged",tf.toString());
    QStringList fonts; bool menuFontOk=true;
    QList<QQuickItem*> stack{qobject_cast<QQuickItem*>(root)}, labels;
    while (!stack.isEmpty()) {
        auto *i=stack.takeLast();
        if (i->objectName()=="unityMenuLabel" && i->isVisible()) labels.append(i);
        stack.append(i->childItems());
    }
    for (auto *t : labels) {
        const QFont mf=t->property("font").value<QFont>();
        fonts.append(mf.toString());
        menuFontOk=menuFontOk && mf.pointSizeF()==11 && mf.weight()==QFont::Normal && mf.family()==nf.family();
    }
    check(!fonts.isEmpty() && menuFontOk,"menu-font-unchanged",fonts.join(" | "));

    std::printf("RESULT %s failures=%d dpr=%.2f\n",failures?"FAIL":"PASS",failures,view.devicePixelRatio());
    return failures?1:0;
}

#include "panel-menu-layout-test.moc"
