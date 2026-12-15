// Unity-owned Qt Quick windows; no Plasma containment or applet host.
#include <QApplication>
#include <QQuickView>
#include <QQuickItem>
#include <QScreen>
#include <QTimer>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>
#include <QSettings>
#include <QStandardPaths>
#include <QImage>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QDebug>
#include <QVariant>
#include <QQmlContext>
#include "window-backend.h"
#include "application-catalog.h"
#include "menu-backend.h"
#include "tray-backend.h"
#include <QSet>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusReply>
#include <QQmlEngine>
#include <LayerShellQt/Window>
#include <memory>
#include <vector>

struct Surface {
    QString kind;
    QScreen *screen;
    std::unique_ptr<QQuickView> view;
};

static bool marker(const QString &file)
{
    QFile f(file);
    return f.open(QIODevice::WriteOnly | QIODevice::NewOnly) && f.write("ok\n") == 3;
}

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    app.setApplicationName("unityqt-shell-probe");
    app.setDesktopFileName("org.unityqt.shellprobe");
    app.setQuitOnLastWindowClosed(false);
    const auto args = app.arguments();
    if (args.size() != 4 || !QGuiApplication::platformName().startsWith("wayland")) return 2;
    const QDir panel(args[1]), launcher(args[2]), evidence(args[3]);
    if (!evidence.exists()) return 2;
    const bool live = qEnvironmentVariable("UNITYQT_TASK_GATE") == "1";
    const auto screens = app.screens();
    qInfo() << "UNITYQT_START" << QGuiApplication::platformName()
            << "screens" << screens.size() << "QT_SCALE_FACTOR" << qgetenv("QT_SCALE_FACTOR");
    for (auto *s : screens)
        qInfo() << "UNITYQT_SCREEN" << s->name() << s->geometry()
                << "screen DPR" << s->devicePixelRatio();
    if (screens.size() != 2) return 3;
    std::unique_ptr<WindowBackend> backend;
    if (live) {
        backend=std::make_unique<WindowBackend>();
        if (!backend->start()) return 11;
        QObject::connect(backend.get(),&WindowBackend::connectionFailed,&app,[&]{app.exit(11);});
    }
    const bool appGate=qEnvironmentVariable("UNITYQT_APP_GATE")=="1";
    std::unique_ptr<ApplicationCatalog> applications;
    if (appGate) applications=std::make_unique<ApplicationCatalog>();
    const bool menuGate=qEnvironmentVariable("UNITYQT_MENU_GATE")=="1";
    std::unique_ptr<MenuBackend> menus;
    if (menuGate) {
        if (!backend) return 14;
        // Qt 6.11.2 caches registrar presence when creating native menu bars.
        // For this Wayland-only qualification, own the discovery name before
        // starting the exporter. Wayland publishes its address through KWin;
        // X11 RegisterWindow/GetMenuForWindow are NOT implemented by this probe.
        const auto address=qgetenv("DBUS_SESSION_BUS_ADDRESS");
        if (address.isEmpty() || !qEnvironmentVariableIsSet("UNITY_HOST_BUS")
            || address==qgetenv("UNITY_HOST_BUS")) return 14;
        auto bus=QDBusConnection::sessionBus();
        const QString registrar=QStringLiteral("com.canonical.AppMenu.Registrar");
        auto *iface=bus.interface();
        if (!iface) return 14;
        const QDBusReply<bool> owned=iface->isServiceRegistered(registrar);
        if (!owned.isValid() || owned.value() || !bus.registerService(registrar)) {
            qCritical()<<"UNITYQT_MENU_REGISTRAR_UNAVAILABLE";
            return 14;
        }
        qInfo()<<"UNITYQT_MENU_REGISTRAR_OWNED"<<bus.baseService();
        // The bus releases the name when this process exits.
        menus=std::make_unique<MenuBackend>(backend.get());
    }
    const bool trayGate=qEnvironmentVariable("UNITYQT_TRAY_GATE")=="1";
    std::unique_ptr<TrayBackend> tray;
    std::unique_ptr<TrayModel> trayModel;
    if (trayGate) {
        tray=std::make_unique<TrayBackend>();
        if (!tray->start()) {qCritical()<<"UNITYQT_TRAY_WATCHER_FAILED";return 15;}
        trayModel=std::make_unique<TrayModel>(tray.get());
    }
    std::vector<std::unique_ptr<QQuickView>> dashes;
    std::vector<std::unique_ptr<QQuickView>> menuPopups;
    std::vector<Surface> surfaces;
    std::vector<Surface> desktops;
    const bool desktopGate=qEnvironmentVariable("UNITYQT_DESKTOP_GATE")=="1";
    QString wallpaper;
    if (desktopGate) {
        const QString config=QDir(QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation))
            .filePath("unityqt-desktop.ini");
        QSettings settings(config,QSettings::IniFormat);
        wallpaper=settings.value("Desktop/Wallpaper").toString();
        if (!QFileInfo(wallpaper).isFile() || !QDir::isAbsolutePath(wallpaper)) {
            qCritical()<<"UNITYQT_WALLPAPER_INVALID"; return 13;
        }
    }
    using L = LayerShellQt::Window;
    for (auto *screen : screens) {
        if (desktopGate) {
            auto desktop=std::make_unique<QQuickView>();
            desktop->setScreen(screen);
            desktop->setFlags(Qt::FramelessWindowHint);
            desktop->setTitle("UnityQt desktop "+screen->name());
            desktop->setResizeMode(QQuickView::SizeRootObjectToView);
            auto *layer=L::get(desktop.get());
            layer->setScope(QStringLiteral("desktop"));
            layer->setScreen(screen);
            layer->setLayer(L::LayerBackground);
            layer->setAnchors(L::Anchors(L::AnchorTop|L::AnchorBottom|L::AnchorLeft|L::AnchorRight));
            // Negative zone covers the entire output, ignoring dock reservations,
            // without consuming work area itself.
            layer->setExclusiveZone(-1);
            layer->setDesiredSize(QSize(0,0));
            layer->setKeyboardInteractivity(L::KeyboardInteractivityNone);
            layer->setActivateOnShow(false);
            desktop->resize(screen->geometry().size());
            desktop->rootContext()->setContextProperty("unityWallpaper",QUrl::fromLocalFile(wallpaper));
            desktop->setSource(QUrl::fromLocalFile(launcher.filePath("StandaloneDesktop.qml")));
            if (desktop->status()!=QQuickView::Ready || !desktop->rootObject()) {
                qCritical()<<"UNITYQT_DESKTOP_QML_FAILED"<<desktop->errors(); return 13;
            }
            desktop->show();
            desktops.push_back({"desktop",screen,std::move(desktop)});
        }
        QQuickView *dashWindow=nullptr;
        if (appGate) {
            auto dash=std::make_unique<QQuickView>();
            dash->setScreen(screen);
            dash->setFlags(Qt::FramelessWindowHint);
            dash->setColor(Qt::transparent);
            dash->setTitle("UnityQt Dash "+screen->name());
            dash->setResizeMode(QQuickView::SizeRootObjectToView);
            auto *layer=L::get(dash.get());
            layer->setScreen(screen);
            layer->setScope(QStringLiteral("dialog"));
            layer->setLayer(L::LayerOverlay);
            layer->setAnchors(L::Anchors(L::AnchorTop|L::AnchorLeft));
            layer->setExclusiveZone(0);
            layer->setKeyboardInteractivity(L::KeyboardInteractivityExclusive);
            layer->setActivateOnShow(true);
            const QSize size(qMin(900,screen->geometry().width()-64),
                             qMin(570,screen->geometry().height()-24));
            layer->setDesiredSize(size);
            dash->resize(size);
            dash->rootContext()->setContextProperty("unityApplications",applications.get());
            dash->rootContext()->setContextProperty("unityDashWindow",dash.get());
            dash->setSource(QUrl::fromLocalFile(launcher.filePath("StandaloneDash.qml")));
            if (dash->status()!=QQuickView::Ready || !dash->rootObject()) return 12;
            // QML owns the rendering; native window owns visibility/focus.
            dashWindow=dash.get();
            dashes.push_back(std::move(dash));
        }
        QQuickItem *popupRoot=nullptr;
        if (menuGate) {
            auto popup=std::make_unique<QQuickView>();
            popup->setScreen(screen);
            popup->setFlags(Qt::FramelessWindowHint);
            popup->setTitle("UnityQt menu dropdown "+screen->name());
            popup->setColor(Qt::transparent);
            popup->setResizeMode(QQuickView::SizeRootObjectToView);
            auto *layer=L::get(popup.get());
            layer->setScreen(screen);
            layer->setScope(QStringLiteral("dialog"));
            layer->setLayer(L::LayerOverlay);
            layer->setAnchors(L::Anchors(L::AnchorTop|L::AnchorLeft));
            layer->setExclusiveZone(-1);
            layer->setKeyboardInteractivity(L::KeyboardInteractivityNone);
            layer->setActivateOnShow(false);
            popup->resize(240,28);
            auto *positioner=new MenuPopupPositioner(popup.get());
            popup->rootContext()->setContextProperty("unityMenuBackend",menus.get());
            popup->rootContext()->setContextProperty("unityPopupPositioner",positioner);
            popup->rootContext()->setContextProperty("unityPopupWindow",popup.get());
            popup->setSource(QUrl::fromLocalFile(panel.filePath("StandaloneMenuPopup.qml")));
            if (popup->status()!=QQuickView::Ready || !popup->rootObject()) {
                qCritical()<<"UNITYQT_MENU_POPUP_QML_FAILED"<<popup->errors();return 14;
            }
            popupRoot=popup->rootObject();
            menuPopups.push_back(std::move(popup));
        }
        for (const bool top : {true, false}) {
            auto view = std::make_unique<QQuickView>();
            const QString kind = top ? "panel" : "launcher";
            view->setScreen(screen);
            view->setFlags(Qt::FramelessWindowHint);
            view->setTitle("UnityQt standalone " + kind + " " + screen->name());
            view->setResizeMode(QQuickView::SizeRootObjectToView);
            auto *layer = L::get(view.get());
            if (!layer) return 3;
            layer->setScope(QStringLiteral("dock"));
            layer->setScreen(screen);
            layer->setLayer(L::LayerTop);
            layer->setAnchors(top ? L::Anchors(L::AnchorTop | L::AnchorLeft | L::AnchorRight)
                                  : L::Anchors(L::AnchorLeft | L::AnchorTop | L::AnchorBottom));
            layer->setExclusiveEdge(top ? L::AnchorTop : L::AnchorLeft);
            layer->setExclusiveZone(top ? 24 : 64);
            layer->setDesiredSize(top ? QSize(0,24) : QSize(64,0));
            layer->setKeyboardInteractivity(L::KeyboardInteractivityNone);
            layer->setActivateOnShow(false);
            layer->setMargins(QMargins());
            // KWin 6.7.5 processes horizontally anchored exclusive surfaces
            // first within a layer; launcher uses the remaining work area.
            view->resize(top ? QSize(screen->geometry().width(),24)
                             : QSize(64,screen->geometry().height()-24));
            if (live) view->rootContext()->setContextProperty("unityWindowBackend",backend.get());
            view->rootContext()->setContextProperty("unityDashWindow",dashWindow);
            view->rootContext()->setContextProperty("unityMenuBackend",menus.get());
            view->rootContext()->setContextProperty("unityMenuPopup",popupRoot);
            view->rootContext()->setContextProperty("unityTrayModel",trayModel.get());
            view->rootContext()->setContextProperty("unityTrayPrimary",screen==app.primaryScreen());
            view->setSource(QUrl::fromLocalFile(top ? panel.filePath(live ? "StandalonePanel.qml" : "PanelSurface.qml")
                                                   : launcher.filePath(live ? "StandaloneLauncher.qml" : "LauncherSurface.qml")));
            if (view->status() != QQuickView::Ready || !view->rootObject()) {
                qCritical() << "UNITYQT_QML_FAILED" << kind << screen->name()
                            << view->status() << view->errors();
                return 4;
            }
            auto *item = view->rootObject();
            if (live) {
                // Standalone wrappers own their bindings; do not overwrite them.
            } else if (top) {
                if (!item->setProperty("useSystemFonts",true)
                    || !item->setProperty("titleText","Ubuntu Desktop")
                    || !item->setProperty("liveIndicators",true)
                    || !item->setProperty("sessionEnabled",false)) return 4;
            } else if (!item->setProperty("liveMode",false)) return 4;
            view->show();
            surfaces.push_back({kind, screen, std::move(view)});
        }
    }
    // First gate tests fixed initial topology only. Never touch a stale QScreen.
    QObject::connect(&app,&QGuiApplication::screenRemoved,&app,[&](QScreen*){app.exit(7);});
    QObject::connect(&app,&QGuiApplication::screenAdded,&app,[&](QScreen*){app.exit(7);});
    bool captured = false;
    QString lastTaskCommand, lastDashCommand;
    int dashCommandNumber=0;
    int commandNumber=0;
    QSet<QString> capturedMenus;
    const bool menuSignalGate=qEnvironmentVariable("UNITYQT_MENU_SIGNAL_GATE")=="1";
    const bool menuPopupGate=qEnvironmentVariable("UNITYQT_MENU_POPUP_GATE")=="1";
    bool popupRequested=false;
    const bool menuInteractionGate=qEnvironmentVariable("UNITYQT_MENU_INTERACTION_GATE")=="1";
    int interactionStep=0;
    const bool cascadeGate=qEnvironmentVariable("UNITYQT_MENU_CASCADE_GATE")=="1";
    int cascadeStep=0,cascadeKey=-1,cascadeMenu=-1,cascadeSub=-1,cascadeLeaf=-1;
    QJsonObject cascadeProof;
    QJsonObject interactionBefore,interactionAfter;
    bool toggleRequested=false,toggleDismissed=false,toggleReopened=false;
    bool traySeen=false,trayRemoved=false;
    const bool trayActionGate=qEnvironmentVariable("UNITYQT_TRAY_ACTION_GATE")=="1";
    const bool traySignalGate=qEnvironmentVariable("UNITYQT_TRAY_SIGNAL_GATE")=="1";
    bool trayUpdated=false;
    QString fixtureTrayKey;
    QTimer timer;
    QObject::connect(&timer,&QTimer::timeout,&app,[&]{
        if (QFileInfo::exists(evidence.filePath("stop"))) {
            app.quit();
            return;
        }
        if (captured && trayGate && QFileInfo::exists(evidence.filePath("tray-fixture-pid.txt")) && !trayRemoved) {
            QFile pidFile(evidence.filePath("tray-fixture-pid.txt"));
            if (!pidFile.open(QIODevice::ReadOnly)) {app.exit(15);return;}
            const uint fixturePid=pidFile.readAll().trimmed().toUInt();
            QJsonArray panels;
            QQuickView *target=nullptr;
            QString iconCenter;
            for (const auto &s:surfaces) {
                if (s.kind!="panel") continue;
                QVariant result;
                if (!QMetaObject::invokeMethod(s.view->rootObject(),"trayEvidence",Q_RETURN_ARG(QVariant,result))) {app.exit(15);return;}
                auto row=QJsonDocument::fromJson(result.toString().toUtf8()).object();
                row.insert("screen",s.screen->name());
                panels.append(row);
                for (const auto &v:row.value("rows").toArray()) {
                    const auto r=v.toObject();
                    if (fixturePid>0 && r.value("pid").toInt()==int(fixturePid)
                        && r.value("ready").toBool() && r.value("pixmap").toBool()
                        && row.value("primary").toBool()) {
                        target=s.view.get();
                        iconCenter=r.value("iconCenter").toString();
                    }
                }
            }
            QString phase;
            if (!traySeen && target) phase="registered";
            if (traySignalGate && traySeen && !trayUpdated && target && iconCenter=="#26a69a") phase="updated";
            if (traySeen && tray->registeredItems().isEmpty() && !target) phase="removed";
            if (!phase.isEmpty()) {
                if (target) {
                    const auto img=target->grabWindow();
                    if (img.isNull() || !img.save(evidence.filePath("tray-"+phase+".png"))) {app.exit(15);return;}
                }
                QJsonObject record{{"panels",panels},{"registered",QJsonArray::fromStringList(tray->registeredItems())}};
                if (trayActionGate && phase=="registered") {
                    const auto keys=tray->registeredItems();
                    // No arbitrary or host item can be exercised by this test.
                    if (keys.size()!=1 || !target || fixturePid==0) {app.exit(15);return;}
                    fixtureTrayKey=keys.constFirst();
                    QVariant accepted;
                    const bool invoked=QMetaObject::invokeMethod(target->rootObject(),"fixtureTrayActivate",
                        Q_RETURN_ARG(QVariant,accepted),Q_ARG(QVariant,QVariant(fixturePid)));
                    record.insert("activationRequested",invoked && accepted.toBool());
                } else if (trayActionGate && phase=="removed") {
                    record.insert("staleActivationRejected",!fixtureTrayKey.isEmpty() &&
                        !tray->activate(fixtureTrayKey,0,0));
                }
                QSaveFile out(evidence.filePath("tray-"+phase+".json"));
                if (!out.open(QIODevice::WriteOnly) || out.write(QJsonDocument(record).toJson())<0 || !out.commit()) {app.exit(15);return;}
                if (phase=="registered") traySeen=true;
                else if (phase=="updated") trayUpdated=true;
                else trayRemoved=true;
            }
        }
        if (captured && menuGate && QFileInfo::exists(evidence.filePath("menu-fixture-pid.txt"))) {
            const auto model=menus->evidence();
            QFile pidFile(evidence.filePath("menu-fixture-pid.txt"));
            if (!pidFile.open(QIODevice::ReadOnly)) {app.exit(14);return;}
            const uint fixturePid=pidFile.readAll().trimmed().toUInt();
            const QString caption=model.value("caption").toString();
            QString phase;
            QStringList expected;
            if (model.value("pid").toUInt()==fixturePid && fixturePid>0) {
                if (caption=="UnityPlasma Menu Fixture A") {phase="A";expected={"ProbeFile","ProbeEdit"};}
                if (caption=="UnityPlasma Menu Fixture B") {
                    phase="B";expected={"ProbeFile","ProbeView"};
                    if (menuSignalGate && capturedMenus.contains("B")) {
                        phase="Bsilent";expected={"ProbeFile","ProbeNavigate"};
                    }
                }
                if (caption=="UnityPlasma Menu Fixture C") {phase="C";expected={"ProbeFile","ProbeTools"};}
            }
            const bool closed=QFileInfo::exists(evidence.filePath("menu-closed"));
            if (closed && model.value("pid").toUInt()!=fixturePid && model.value("menus").toList().isEmpty()) phase="closed";
            QJsonArray panels;
            QQuickView *target=nullptr;
            for (const auto &s:surfaces) {
                if (s.kind!="panel") continue;
                QVariant value;
                if (!QMetaObject::invokeMethod(s.view->rootObject(),"menuEvidence",Q_RETURN_ARG(QVariant,value))) {app.exit(14);return;}
                auto row=QJsonDocument::fromJson(value.toString().toUtf8()).object();
                row.insert("screen",s.screen->name());
                panels.append(row);
                QStringList labels;
                for (const auto &l:row.value("labels").toArray()) labels.append(l.toString());
                if (!expected.isEmpty() && labels==expected && row.value("visible").toBool()) target=s.view.get();
            }
            QJsonObject record=QJsonObject::fromVariantMap(model);
            record.insert("panels",panels);
            qInfo().noquote()<<"UNITYQT_MENU_STATE"<<QJsonDocument(record).toJson(QJsonDocument::Compact);
            bool noLabels=true;
            for (const auto &v:panels) if (!v.toObject().value("labels").toArray().isEmpty()) noLabels=false;
            if (!phase.isEmpty() && !capturedMenus.contains(phase) && (target || (phase=="closed" && noLabels))) {
                if (target) {
                    const auto img=target->grabWindow();
                    if (img.isNull() || !img.save(evidence.filePath("menu-"+phase+".png"))) {app.exit(14);return;}
                }
                if (phase=="A" && menuPopupGate) {
                    QQuickView *popup=nullptr;
                    for (const auto &p:menuPopups)
                        if (target && p->screen()==target->screen()) popup=p.get();
                    if (!popup || !target) {app.exit(14);return;}
                    if (!popupRequested) {
                        QVariant accepted;
                        if (!QMetaObject::invokeMethod(target->rootObject(),"fixtureOpenMenu",
                            Q_RETURN_ARG(QVariant,accepted),Q_ARG(QVariant,QVariant(fixturePid)))
                            || !accepted.toBool()) {app.exit(14);return;}
                        popupRequested=true;
                        return;
                    }
                    if (!popup->isVisible() || !popup->isExposed()) return;
                    QVariant value;
                    if (!QMetaObject::invokeMethod(popup->rootObject(),"evidence",Q_RETURN_ARG(QVariant,value))) {app.exit(14);return;}
                    auto proof=QJsonDocument::fromJson(value.toString().toUtf8()).object();
                    proof.insert("screen",popup->screen()->name());
                    proof.insert("dpr",popup->devicePixelRatio());
                    // Require independent actual window geometry and all rows.
                    if (proof.value("height").toInt()!=proof.value("desiredHeight").toInt() ||
                        proof.value("height").toInt()!=proof.value("contentHeight").toInt()+2 ||
                        popup->height()!=proof.value("height").toInt() ||
                        popup->width()!=proof.value("width").toInt()) return;
                    auto img=popup->grabWindow();
                    if (img.isNull() || !img.save(evidence.filePath("menu-dropdown.png"))) {app.exit(14);return;}
                    QVariant disabled,accepted;
                    const bool disabledInvoked=QMetaObject::invokeMethod(popup->rootObject(),"fixtureSelect",
                        Q_RETURN_ARG(QVariant,disabled),Q_ARG(QVariant,QVariant(QStringLiteral("ProbeDisabled"))));
                    const bool clicked=QMetaObject::invokeMethod(popup->rootObject(),"fixtureSelect",
                        Q_RETURN_ARG(QVariant,accepted),Q_ARG(QVariant,QVariant(QStringLiteral("ProbeOpen"))))
                        && accepted.toBool();
                    proof.insert("disabledRejected",disabledInvoked && !disabled.toBool());
                    proof.insert("dismissed",!popup->isVisible());
                    record.insert("popup",proof);
                    record.insert("dispatched",clicked);
                } else if (phase=="A") record.insert("dispatched",menus->fixtureClick(fixturePid));
                if (cascadeGate && phase=="Bsilent") {
                    QQuickView *popup=nullptr;
                    for (const auto &p:menuPopups)
                        if (target && p->screen()==target->screen()) popup=p.get();
                    if (!popup || !target) {app.exit(14);return;}
                    auto select=[&](const char *method,const QString &label){
                        QVariant accepted;
                        return QMetaObject::invokeMethod(popup->rootObject(),method,Q_RETURN_ARG(QVariant,accepted),
                            Q_ARG(QVariant,QVariant(label))) && accepted.toBool();
                    };
                    if (cascadeStep==0) {
                        QVariant accepted;
                        if (!QMetaObject::invokeMethod(target->rootObject(),"fixtureOpenNamedMenu",
                            Q_RETURN_ARG(QVariant,accepted),Q_ARG(QVariant,QVariant(fixturePid)),
                            Q_ARG(QVariant,QVariant(QStringLiteral("ProbeNavigate")))) ||
                            !accepted.toBool()) {app.exit(14);return;}
                        cascadeStep=1;return;
                    }
                    if (!popup->isVisible() || !popup->isExposed()) return;
                    if (cascadeStep==1 || cascadeStep==3) {
                        if (popup->width()!=240) return;
                        if (!select("fixtureSelect",QStringLiteral("ProbeMore"))) {app.exit(14);return;}
                        ++cascadeStep;return;
                    }
                    QVariant value;
                    if (!QMetaObject::invokeMethod(popup->rootObject(),"submenuEvidence",
                        Q_RETURN_ARG(QVariant,value))) {app.exit(14);return;}
                    auto proof=QJsonDocument::fromJson(value.toString().toUtf8()).object();
                    proof.insert("screen",popup->screen()->name());
                    proof.insert("dpr",popup->devicePixelRatio());
                    if (!proof.value("visible").toBool() || popup->width()!=480 ||
                        popup->height()!=proof.value("height").toInt() ||
                        proof.value("subWidth").toInt()!=240 ||
                        proof.value("contentHeight").toInt()!=proof.value("viewportHeight").toInt()) return;
                    if (cascadeStep==2) {
                        if (!select("fixtureSelect",QStringLiteral("ProbeMore"))) {app.exit(14);return;}
                        cascadeStep=3;return;
                    }
                    if (cascadeStep==4) {
                        const auto rows=proof.value("rows").toArray();
                        if (rows.size()!=2) return;
                        cascadeKey=proof.value("key").toInt();
                        cascadeMenu=proof.value("menu").toInt();
                        cascadeSub=proof.value("sub").toInt();
                        cascadeLeaf=rows.at(0).toObject().value("id").toInt();
                        const int disabled=rows.at(1).toObject().value("id").toInt();
                        if (rows.at(0).toObject().value("label").toString()!="ProbeNested" ||
                            rows.at(1).toObject().value("label").toString()!="ProbeNestedDisabled") {app.exit(14);return;}
                        auto img=popup->grabWindow();
                        if (img.isNull() || !img.save(evidence.filePath("menu-cascade.png"))) {app.exit(14);return;}
                        proof.insert("disabledRejected",!select("fixtureSelectSub",QStringLiteral("ProbeNestedDisabled"))
                            && !menus->clickSubItem(cascadeKey,cascadeMenu,cascadeSub,disabled));
                        proof.insert("wrongParentRejected",!menus->clickItem(cascadeKey,cascadeMenu,cascadeLeaf));
                        proof.insert("reopened",true);
                        proof.insert("dispatched",select("fixtureSelectSub",QStringLiteral("ProbeNested")));
                        proof.insert("dismissed",!popup->isVisible());
                        cascadeProof=proof;
                        record.insert("cascade",cascadeProof);
                    }
                }
                if (menuInteractionGate && phase=="C") {
                    QQuickView *popup=nullptr;
                    for (const auto &p:menuPopups)
                        if (target && p->screen()==target->screen()) popup=p.get();
                    if (!popup || !target) {app.exit(14);return;}
                    auto open=[&]{
                        QVariant accepted;
                        return QMetaObject::invokeMethod(target->rootObject(),"fixtureOpenNamedMenu",
                            Q_RETURN_ARG(QVariant,accepted),Q_ARG(QVariant,QVariant(fixturePid)),
                            Q_ARG(QVariant,QVariant(QStringLiteral("ProbeTools")))) && accepted.toBool();
                    };
                    if (interactionStep==0) {
                        if (!open()) {app.exit(14);return;}
                        interactionStep=1;return;
                    }
                    if (interactionStep==2 || interactionStep==4) {
                        if (!open()) {app.exit(14);return;}
                        if (interactionStep==2) {interactionStep=3;return;}
                        interactionStep=5;return;
                    }
                    if (!popup->isVisible() || !popup->isExposed()) return;
                    QVariant value;
                    if (!QMetaObject::invokeMethod(popup->rootObject(),"evidence",Q_RETURN_ARG(QVariant,value))) {app.exit(14);return;}
                    auto proof=QJsonDocument::fromJson(value.toString().toUtf8()).object();
                    proof.insert("screen",popup->screen()->name());
                    proof.insert("dpr",popup->devicePixelRatio());
                    if (proof.value("height").toInt()!=proof.value("desiredHeight").toInt() ||
                        proof.value("height").toInt()!=proof.value("contentHeight").toInt()+2 ||
                        popup->height()!=proof.value("height").toInt() ||
                        popup->width()!=proof.value("width").toInt()) return;
                    int state=-99;
                    for (const auto &v:proof.value("rows").toArray()) {
                        const auto row=v.toObject();
                        if (row.value("label").toString()=="ProbeToggle" &&
                            row.value("toggleType").toString()=="checkmark") state=row.value("toggleState").toInt();
                    }
                    if (interactionStep==1) {
                        if (state!=1) return;
                        auto img=popup->grabWindow();
                        if (img.isNull() || !img.save(evidence.filePath("menu-checked.png"))) {app.exit(14);return;}
                        interactionBefore=proof;
                        QVariant accepted;
                        toggleRequested=QMetaObject::invokeMethod(popup->rootObject(),"fixtureSelect",
                            Q_RETURN_ARG(QVariant,accepted),Q_ARG(QVariant,QVariant(QStringLiteral("ProbeToggle"))))
                            && accepted.toBool();
                        toggleDismissed=!popup->isVisible();
                        if (!toggleRequested || !toggleDismissed) {app.exit(14);return;}
                        // Reopen on next tick, after the layer has been unmapped.
                        interactionStep=2;return;
                    }
                    if (interactionStep==3) {
                        if (state!=0) return;
                        auto img=popup->grabWindow();
                        if (img.isNull() || !img.save(evidence.filePath("menu-unchecked.png"))) {app.exit(14);return;}
                        interactionAfter=proof;
                        // Toggle the same top label to dismiss, then reopen for
                        // the fixture-close test on a later tick.
                        if (!open() || popup->isVisible()) {app.exit(14);return;}
                        interactionStep=4;return;
                    }
                    if (interactionStep==5) {
                        toggleReopened=popup->isVisible() && state==0;
                        record.insert("interaction",QJsonObject{{"checked",interactionBefore},
                            {"unchecked",interactionAfter},{"toggleRequested",toggleRequested},
                            {"toggleDismissed",toggleDismissed},{"reopenedAfterLabelDismiss",toggleReopened}});
                    }
                }
                if (menuInteractionGate && phase=="closed") {
                    bool hidden=true;
                    for (const auto &p:menuPopups) if (p->isVisible()) hidden=false;
                    record.insert("popupsHidden",hidden);
                    if (cascadeGate) record.insert("staleNestedRejected",cascadeKey>=0 &&
                        !menus->clickSubItem(cascadeKey,cascadeMenu,cascadeSub,cascadeLeaf));
                }
                QSaveFile out(evidence.filePath("menu-"+phase+".json"));
                if (!out.open(QIODevice::WriteOnly) || out.write(QJsonDocument(record).toJson())<0 || !out.commit()) {app.exit(14);return;}
                capturedMenus.insert(phase);
            }
        }
        if (captured && appGate) {
            QFile cmd(evidence.filePath("dash-command.txt"));
            if (cmd.open(QIODevice::ReadOnly)) {
                const QString request=QString::fromUtf8(cmd.readAll()).trimmed();
                if (!request.isEmpty() && request!=lastDashCommand) {
                    lastDashCommand=request;
                    const auto parts=request.split(' ');
                    if (parts.size()!=2 || parts[0].toInt()!=++dashCommandNumber) {app.exit(12);return;}
                    auto *dash=dashes.front().get();
                    auto *item=dash->rootObject();
                    const auto action=parts[1];
                    bool accepted=true;
                    if (action=="open") {
                        dash->show();
                        accepted=QMetaObject::invokeMethod(item,"openDash");
                    } else if (action=="filter") {
                        accepted=item->setProperty("query","UnityQt Qualification Launch");
                    } else if (action=="empty") {
                        accepted=item->setProperty("query","unityqt-no-match-9fb671");
                    } else if (action=="launch") {
                        QVariant value;
                        accepted=QMetaObject::invokeMethod(item,"activate",Q_RETURN_ARG(QVariant,value),
                            Q_ARG(QVariant,QVariant(QStringLiteral("org.unityqt.dashfixture.desktop")))) && value.toBool();
                    } else if (action!="observe") {app.exit(12);return;}
                    QVariant response;
                    if (!accepted || !QMetaObject::invokeMethod(item,"evidence",Q_RETURN_ARG(QVariant,response))) {app.exit(12);return;}
                    auto doc=QJsonDocument::fromJson(response.toString().toUtf8());
                    if (!doc.isObject()) {app.exit(12);return;}
                    auto result=doc.object();
                    result.insert("action",action);
                    result.insert("visible",dash->isVisible());
                    result.insert("exposed",dash->isExposed());
                    result.insert("launchStatus",applications->launchStatus());
                    if (action=="observe" && dash->isExposed()) {
                        auto img=dash->grabWindow();
                        if (img.isNull() || !img.save(evidence.filePath("dash-"+parts[0]+".png"))) {app.exit(12);return;}
                        result.insert("dpr",dash->devicePixelRatio());
                    }
                    QSaveFile out(evidence.filePath("dash-"+parts[0]+".json"));
                    if (!out.open(QIODevice::WriteOnly) || out.write(QJsonDocument(result).toJson())<0 || !out.commit()) {app.exit(12);return;}
                    return;
                }
            }
        }
        if (captured && live) {
            // Test-only protocol, limited to the disposable named fixture.
            QFile command(evidence.filePath("task-command.txt"));
            if (!command.open(QIODevice::ReadOnly)) return;
            const QString request=QString::fromUtf8(command.readAll()).trimmed();
            if (request.isEmpty() || request==lastTaskCommand) return;
            lastTaskCommand=request;
            const auto parts=request.split(' ');
            if (parts.size()!=2 || parts[0].toInt()!=++commandNumber) {app.exit(10); return;}
            QJsonArray states;
            bool dispatched=false;
            for (const auto &s:surfaces) {
                QVariant response;
                auto *item=s.view->rootObject();
                if (!QMetaObject::invokeMethod(item,"taskEvidence",Q_RETURN_ARG(QVariant,response))) {app.exit(10);return;}
                const auto parsed=QJsonDocument::fromJson(response.toString().toUtf8());
                if (!parsed.isObject()) {app.exit(10);return;}
                auto row=parsed.object();
                row.insert("kind",s.kind);
                row.insert("screen",s.screen->name());
                states.append(row);
                const bool panelAction=parts[1]=="minimize" || parts[1]=="restore";
                if (!dispatched && row.value("present").toBool()
                    && parts[1]!="observe" && (panelAction==(s.kind=="panel"))) {
                    QVariant accepted;
                    if (!QMetaObject::invokeMethod(item,"fixtureAction",Q_RETURN_ARG(QVariant,accepted),
                                                   Q_ARG(QVariant,QVariant(parts[1])))) {app.exit(10);return;}
                    dispatched=accepted.toBool();
                }
            }
            QJsonObject result{{"states",states},{"action",parts[1]},{"dispatched",dispatched}};
            QFile out(evidence.filePath(QStringLiteral("task-%1.json").arg(commandNumber)));
            if (!out.open(QIODevice::WriteOnly|QIODevice::NewOnly)) {app.exit(10);return;}
            out.write(QJsonDocument(result).toJson());
            out.close();
            return;
        }
        if (captured) return;
        bool ready = true;
        for (const auto &s : surfaces) {
            const auto g=s.screen->geometry();
            const QSize expected=s.kind=="panel" ? QSize(g.width(),24) : QSize(64,g.height()-24);
            const bool artwork=s.kind!="launcher" || s.view->rootObject()->property("allTilesReady").toBool();
            const bool valid=s.view->isExposed() && s.view->size()==expected && artwork;
            qInfo() << "UNITYQT_READINESS" << s.kind << s.screen->name()
                    << "screen" << g << "expected" << expected << "actual" << s.view->size()
                    << "exposed" << s.view->isExposed() << "artwork" << artwork
                    << "window DPR" << s.view->devicePixelRatio() << "ready" << valid;
            ready = ready && valid;
        }
        for (const auto &s:desktops) {
            const bool loaded=s.view->rootObject()->property("wallpaperReady").toBool();
            const bool valid=loaded && s.view->isExposed() && s.view->size()==s.screen->geometry().size();
            qInfo()<<"UNITYQT_DESKTOP_READY"<<s.screen->name()<<s.view->size()<<loaded<<valid;
            ready=ready && valid;
        }
        if (!ready) return;
        for (size_t i=0;i<desktops.size();++i) {
            const auto &s=desktops[i];
            const auto img=s.view->grabWindow();
            const auto g=s.screen->geometry();
            const auto dpr=s.view->devicePixelRatio();
            const QString file=QStringLiteral("desktop-%1.png").arg(int(i));
            if (img.isNull() || img.width()!=qRound(g.width()*dpr) ||
                img.height()!=qRound(g.height()*dpr) || !img.save(evidence.filePath(file))) {
                qCritical()<<"UNITYQT_DESKTOP_CAPTURE_FAILED"<<s.screen->name()<<img.size();app.exit(13);return;
            }
            QJsonObject row{{"screen",s.screen->name()},{"w",g.width()},{"h",g.height()},
                {"dpr",dpr},{"file",file}};
            qInfo().noquote()<<"UNITYQT_DESKTOP"<<QJsonDocument(row).toJson(QJsonDocument::Compact);
        }
        for (size_t i=0;i<surfaces.size();++i) {
            const auto &s=surfaces[i];
            const auto g=s.screen->geometry();
            const auto img=s.view->grabWindow();
            const auto dpr=s.view->devicePixelRatio();
            const QString name=QStringLiteral("surface-%1.png").arg(int(i));
            if (img.isNull() || img.width()!=qRound(s.view->width()*dpr)
                || img.height()!=qRound(s.view->height()*dpr)
                || !img.save(evidence.filePath(name))) {
                qCritical() << "UNITYQT_CAPTURE_FAILED" << s.kind << s.screen->name()
                            << "image" << img.size() << "window" << s.view->size() << "DPR" << dpr;
                app.exit(5); return;
            }
            QJsonObject row{{"kind",s.kind},{"screen",s.screen->name()},
                {"sx",g.x()},{"sy",g.y()},{"sw",g.width()},{"sh",g.height()},
                {"w",s.view->width()},{"h",s.view->height()},{"dpr",dpr},
                {"file",name}};
            qInfo().noquote()<<"UNITYQT_SURFACE"<<QJsonDocument(row).toJson(QJsonDocument::Compact);
        }
        captured=true;
        if (!marker(evidence.filePath("ready"))) app.exit(6);
    });
    timer.start(500);
    QTimer::singleShot(trayGate ? 190000 : menuGate ? 150000 : appGate ? 100000 : 60000,&app,[&]{qCritical()<<"UNITYQT_PROBE_TIMEOUT";app.exit(8);});
    return app.exec();
}
