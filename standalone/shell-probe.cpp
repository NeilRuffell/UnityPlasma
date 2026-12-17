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
#include "native-menu.h"
#ifndef UNITYQT_RELEASE_RUNTIME
#include "../tests/nested-input.h"
#endif
#include <QMenu>
#include <QAction>
#include <QStyle>
#include <QHash>
#include "tray-backend.h"
#include "indicator-backend.h"
#include "workspace-backend.h"
#include "wallpaper-controller.h"
#include "desktop-files.h"
#include "trash-state.h"
#include "launcher-popups.h"
#include "application-identity.h"
#include "activity-session.h"
#include <QSet>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusReply>
#include <QQmlEngine>
#include <LayerShellQt/Window>
#include <memory>
#include <vector>
#ifdef UNITYQT_RELEASE_RUNTIME
#include <QSocketNotifier>
#include <QCursor>
#include "shell-actions.h"
#include <signal.h>
#include <fcntl.h>
#include <cerrno>
#include <unistd.h>
#endif

struct Surface {
    QString kind;
    QScreen *screen;
    std::unique_ptr<QQuickView> view;
};

#ifndef UNITYQT_RELEASE_RUNTIME
static bool marker(const QString &file)
{
    QFile f(file);
    return f.open(QIODevice::WriteOnly | QIODevice::NewOnly) && f.write("ok\n") == 3;
}
#endif

#ifdef UNITYQT_RELEASE_RUNTIME
namespace {
volatile sig_atomic_t terminationWriter=-1;
void terminateShell(int) {
    const int saved=errno;
    const char byte=1;
    if (terminationWriter>=0) (void)::write(terminationWriter,&byte,1);
    errno=saved;
}
}
#endif
int main(int argc, char **argv)
{
#ifdef UNITYQT_RELEASE_RUNTIME
    // Self-pipe keeps asynchronous signal handling safe without changing
    // the signal mask inherited by applications launched through KIO.
    int terminationPipe[2];
    if (pipe2(terminationPipe,O_NONBLOCK|O_CLOEXEC)<0) return 2;
    const int signalFd=terminationPipe[0];
    terminationWriter=terminationPipe[1];
    struct sigaction sa{};
    sa.sa_handler=terminateShell;
    sigemptyset(&sa.sa_mask);
    if (sigaction(SIGTERM,&sa,nullptr)<0 || sigaction(SIGINT,&sa,nullptr)<0) return 2;
#endif
    QApplication app(argc, argv);
#ifdef UNITYQT_RELEASE_RUNTIME
    app.setApplicationName("unityqt-shell");
    app.setDesktopFileName("org.unityqt.shell");
    QSocketNotifier termination(signalFd,QSocketNotifier::Read,&app);
    QObject::connect(&termination,&QSocketNotifier::activated,&app,[&]{
        char byte;
        if (::read(signalFd,&byte,1)==1) app.quit();
    });
    QObject::connect(&app,&QCoreApplication::aboutToQuit,&app,[&]{
        termination.setEnabled(false);
        terminationWriter=-1;
        ::close(signalFd);
        ::close(terminationPipe[1]);
    });
#else
    app.setApplicationName("unityqt-shell-probe");
    app.setDesktopFileName("org.unityqt.shellprobe");
#endif
    app.setQuitOnLastWindowClosed(false);
    const auto args = app.arguments();
    if (args.size() != 4 || !QGuiApplication::platformName().startsWith("wayland")) {
        qCritical()<<"UNITYQT_ARGUMENT_OR_PLATFORM_REJECTED"<<"argc"<<args.size()<<"platform"<<QGuiApplication::platformName();
        return 2;
    }
#ifdef UNITYQT_RELEASE_RUNTIME
    // Real session mode is only for a directly selected UnityQt login.
    // The private smoke mode has no native power or arbitrary app dispatch.
    const bool smoke=args[1]=="--isolated-smoke";
    const bool nativeSession=args[1]=="--unityqt-session";
    if (!smoke && !nativeSession) {qCritical()<<"UNITYQT_MODE_REJECTED";return 2;}
    const auto address=qgetenv("DBUS_SESSION_BUS_ADDRESS");
    if (address.isEmpty()) {qCritical()<<"UNITYQT_BUS_ADDRESS_MISSING";return 2;}
    if (smoke) {
        QString socket=qEnvironmentVariable("WAYLAND_DISPLAY");
        if (!QDir::isAbsolutePath(socket)) socket=QDir(qEnvironmentVariable("XDG_RUNTIME_DIR")).filePath(socket);
        const auto canonical=QFileInfo(socket).canonicalFilePath();
        if (!qEnvironmentVariableIsSet("UNITY_HOST_BUS") || address==qgetenv("UNITY_HOST_BUS") ||
            canonical.isEmpty() || canonical!=qEnvironmentVariable("UNITYQT_TEST_SOCKET") ||
            canonical==qEnvironmentVariable("UNITYQT_HOST_SOCKET") || qEnvironmentVariableIsSet("WAYLAND_SOCKET")) return 2;
    } else if (qEnvironmentVariableIsSet("UNITY_HOST_BUS") ||
        qEnvironmentVariable("XDG_SESSION_TYPE")!="wayland" ||
        qEnvironmentVariable("XDG_SESSION_DESKTOP")!="unityqt" ||
        !qEnvironmentVariable("XDG_CURRENT_DESKTOP").split(':').contains("UnityQt")) {
        qCritical()<<"UNITYQT_NATIVE_SESSION_ENV_REJECTED";return 2;
    }
    const QDir panel(args[2]),launcher(args[3]);
    auto *busInterface=QDBusConnection::sessionBus().interface();
    if (!busInterface) {qCritical()<<"UNITYQT_BUS_INTERFACE_MISSING";return 2;}
    const QDBusReply<bool> plasma=busInterface->isServiceRegistered("org.kde.plasmashell");
    if (!plasma.isValid() || plasma.value()) {qCritical()<<"UNITYQT_PLASMA_OWNER_REJECTED"<<plasma.isValid();return 2;}
    const bool live=true;
#else
    const bool nativeSession=false;
    const QDir panel(args[1]), launcher(args[2]), evidence(args[3]);
    if (!evidence.exists()) return 2;
    const bool live = qEnvironmentVariable("UNITYQT_TASK_GATE") == "1";
#endif
    const auto screens = app.screens();
    qInfo() << "UNITYQT_START" << QGuiApplication::platformName()
            << "screens" << screens.size() << "QT_SCALE_FACTOR" << qgetenv("QT_SCALE_FACTOR");
    for (auto *s : screens)
        qInfo() << "UNITYQT_SCREEN" << s->name() << s->geometry()
                << "screen DPR" << s->devicePixelRatio();
#ifdef UNITYQT_RELEASE_RUNTIME
    if (screens.isEmpty()) return 3;
#else
    if (screens.size() != 2) return 3;
#endif
    std::unique_ptr<WindowBackend> backend;
    if (live) {
        backend=std::make_unique<WindowBackend>(nullptr,nativeSession);
        if (!backend->start()) return 11;
        QObject::connect(backend.get(),&WindowBackend::connectionFailed,&app,[&]{app.exit(11);});
    }
#ifdef UNITYQT_RELEASE_RUNTIME
    const bool appGate=true;
#else
    const bool appGate=qEnvironmentVariable("UNITYQT_APP_GATE")=="1";
#endif
    std::unique_ptr<ApplicationCatalog> applications;
    if (appGate) applications=std::make_unique<ApplicationCatalog>(nullptr,nativeSession);
    // Panel application names: window app_id/PID to desktop entry.
    ApplicationIdentity applicationIdentity;
    // com.canonical.Unity.LauncherEntry exporters (dynamic quicklists) on the session bus.
    std::unique_ptr<LauncherEntryModel> launcherEntries;
    if (live) launcherEntries=std::make_unique<LauncherEntryModel>();
    // Launcher Trash state and Empty Trash through KIO (one per shell).
    std::unique_ptr<TrashState> trashState;
    if (live) trashState=std::make_unique<TrashState>();
    // The shell is the session's activity client (no plasmashell): start the
    // activity manager and leave its limbo state (activity-session.h).
    std::unique_ptr<ActivitySession> activitySession;
    if (live) activitySession=std::make_unique<ActivitySession>();
#ifdef UNITYQT_RELEASE_RUNTIME
    const bool menuGate=true;
#else
    const bool menuGate=qEnvironmentVariable("UNITYQT_MENU_GATE")=="1";
#endif
    std::unique_ptr<MenuBackend> menus;
    if (menuGate) {
        if (!backend) return 14;
        // Qt 6.11.2 caches registrar presence when creating native menu bars.
        // For this Wayland-only qualification, own the discovery name before
        // starting the exporter. Wayland publishes its address through KWin;
        // X11 RegisterWindow/GetMenuForWindow are NOT implemented by this probe.
        const auto address=qgetenv("DBUS_SESSION_BUS_ADDRESS");
        if (address.isEmpty() || (!nativeSession && (!qEnvironmentVariableIsSet("UNITY_HOST_BUS")
            || address==qgetenv("UNITY_HOST_BUS")))) return 14;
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
#ifdef UNITYQT_RELEASE_RUNTIME
    const bool trayGate=true;
#else
    const bool trayGate=qEnvironmentVariable("UNITYQT_TRAY_GATE")=="1";
#endif
    std::unique_ptr<TrayBackend> tray;
    std::unique_ptr<TrayModel> trayModel;
    if (trayGate) {
        tray=std::make_unique<TrayBackend>();
        if (!tray->start(!nativeSession)) {
            qWarning()<<"UNITYQT_TRAY_WATCHER_FAILED";
            if (!nativeSession) return 15;
            qWarning()<<"UNITYQT_TRAY_DEGRADED_CONTINUING";
        }
        trayModel=std::make_unique<TrayModel>(tray.get());
    }
    std::unique_ptr<IndicatorBackend> indicators;
    if (nativeSession) indicators=std::make_unique<IndicatorBackend>();
    std::unique_ptr<WorkspaceBackend> workspaces;
    if (nativeSession) workspaces=std::make_unique<WorkspaceBackend>();
    std::unique_ptr<WallpaperController> wallpaperController;
    std::vector<std::unique_ptr<QQuickView>> dashes;
    QHash<QQuickView*,NativeMenu*> nativeMenus;
    QHash<QQuickView*,TrayMenu*> trayMenus;
    QHash<QQuickView*,SessionMenu*> sessionMenus;
#ifdef UNITYQT_RELEASE_RUNTIME
    const bool sessionControlsGate=true;
#else
    const bool sessionControlsGate=qEnvironmentVariable("UNITYQT_SESSION_CONTROLS_GATE")=="1";
    const bool trayControlsGate=qEnvironmentVariable("UNITYQT_TRAY_CONTROLS_GATE")=="1";
    const bool nativeMenuGate=qEnvironmentVariable("UNITYQT_NATIVE_MENU_GATE")=="1";
    NestedInput input;
    const bool interactionRun=nativeMenuGate && evidence.dirName()=="after";
    if (interactionRun && !input.start()) {
        qCritical()<<"UNITYQT_NESTED_INPUT_UNAVAILABLE";return 14;
    }
#endif
    std::vector<Surface> surfaces;
    std::vector<Surface> desktops;
#ifdef UNITYQT_RELEASE_RUNTIME
    const bool desktopGate=true;
#else
    const bool desktopGate=qEnvironmentVariable("UNITYQT_DESKTOP_GATE")=="1";
#endif
    QString wallpaper;
    if (desktopGate && nativeSession) {
        wallpaperController=std::make_unique<WallpaperController>();
    } else if (desktopGate) {
        const QString config=QDir(QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation))
            .filePath("unityqt-desktop.ini");
        QSettings settings(config,QSettings::IniFormat);
        wallpaper=settings.value("Desktop/Wallpaper").toString();
        if (!QFileInfo(wallpaper).isFile() || !QDir::isAbsolutePath(wallpaper)) {
            qCritical()<<"UNITYQT_WALLPAPER_INVALID"; return 13;
        }
    }
    using L = LayerShellQt::Window;
    auto buildSurfaces = [&]() -> int {
        for (auto *screen : app.screens()) {
            DesktopFiles *desktopFiles=nullptr;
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
                const bool filesEnabled=nativeSession && screen==app.primaryScreen();
                layer->setKeyboardInteractivity(filesEnabled ? L::KeyboardInteractivityOnDemand : L::KeyboardInteractivityNone);
                layer->setActivateOnShow(false);
                desktop->resize(screen->geometry().size());
                desktop->rootContext()->setContextProperty("unityWallpaper",QUrl::fromLocalFile(wallpaper));
                desktop->rootContext()->setContextProperty("unityWallpaperController",wallpaperController.get());
                WallpaperMenu *wallpaperMenu=wallpaperController ? new WallpaperMenu(wallpaperController.get(),desktop.get()) : nullptr;
                desktop->rootContext()->setContextProperty("unityWallpaperMenu",wallpaperMenu);
                desktopFiles=filesEnabled ? new DesktopFiles(desktop.get(),wallpaperController.get(),
                    QStandardPaths::writableLocation(QStandardPaths::DesktopLocation)) : nullptr;
                desktop->rootContext()->setContextProperty("unityDesktopFiles",desktopFiles);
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
                dash->rootContext()->setContextProperty("unityWallpaperController",wallpaperController.get());
                dash->rootContext()->setContextProperty("unityDashWindow",dash.get());
                dash->rootContext()->setContextProperty("unityMenuBackend",menus.get());
                dash->setSource(QUrl::fromLocalFile(launcher.filePath("StandaloneDash.qml")));
                if (dash->status()!=QQuickView::Ready || !dash->rootObject()) return 12;
                // QML owns the rendering; native window owns visibility/focus.
                dashWindow=dash.get();
                dashes.push_back(std::move(dash));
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
                view->rootContext()->setContextProperty("unityApplications",applications.get());
                view->rootContext()->setContextProperty("unityApplicationIdentity",&applicationIdentity);
                view->rootContext()->setContextProperty("unityDesktopFiles",desktopFiles);
                view->rootContext()->setContextProperty("unityNativeActions",nativeSession);
                view->rootContext()->setContextProperty("unityWallpaperController",wallpaperController.get());
                view->rootContext()->setContextProperty("unityWorkspaces",workspaces.get());
                // Unity tooltips and quicklists: xdg_popups of this launcher surface.
                LauncherPopupHost *launcherPopups=nullptr;
                if (!top && live) launcherPopups=new LauncherPopupHost(view.get(),applications.get(),launcherEntries.get());
                view->rootContext()->setContextProperty("unityLauncherPopups",launcherPopups);
                view->rootContext()->setContextProperty("unityTrash",top ? nullptr : trashState.get());
                WorkspaceMenu *workspaceMenu=nullptr;
                if (!top && workspaces) workspaceMenu=new WorkspaceMenu(workspaces.get(),view.get());
                view->rootContext()->setContextProperty("unityWorkspaceMenu",workspaceMenu);
                view->rootContext()->setContextProperty("unityMenuBackend",menus.get());
                NativeMenu *native=nullptr;
                if (top && menuGate) {
                    native=new NativeMenu(menus.get(),view.get());
                    nativeMenus.insert(view.get(),native);
                }
                view->rootContext()->setContextProperty("unityMenuPopup",native);
                view->rootContext()->setContextProperty("unityTrayModel",trayModel.get());
                TrayMenu *trayMenu=nullptr;
                if (top && trayGate) {
                    trayMenu=new TrayMenu(tray.get(),view.get());
                    trayMenus.insert(view.get(),trayMenu);
                }
                view->rootContext()->setContextProperty("unityTrayMenu",trayMenu);
                SessionMenu *sessionMenu=nullptr;
                if (top && sessionControlsGate) {
                    // Deliberately disable switch user in the mock capability set.
                    // Never query or dispatch real system power in qualification.
    #ifdef UNITYQT_RELEASE_RUNTIME
                    sessionMenu=new SessionMenu(view.get(),{},false,nativeSession);
    #else
                    sessionMenu=new SessionMenu(view.get(),{"lock","logout","suspend","restart","shutdown"},true);
    #endif
                    sessionMenus.insert(view.get(),sessionMenu);
                }
                view->rootContext()->setContextProperty("unitySessionMenu",sessionMenu);
                view->rootContext()->setContextProperty("unityIndicators",indicators.get());
                IndicatorMenu *indicatorMenu=nullptr;
                if (top && indicators) indicatorMenu=new IndicatorMenu(indicators.get(),view.get());
                view->rootContext()->setContextProperty("unityIndicatorMenu",indicatorMenu);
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
        return 0;
    };
    if (const int rc=buildSurfaces()) return rc;
#ifdef UNITYQT_RELEASE_RUNTIME
    // Readiness is re-armed after each settled native topology rebuild.
    QTimer readiness;
    readiness.setInterval(200);
    QObject::connect(&readiness,&QTimer::timeout,&app,[&]{
        const auto count=app.screens().size();
        if (!count || surfaces.size()!=size_t(count)*2 || desktops.size()!=size_t(count)) return;
        for (const auto &surface:surfaces) {
            if (!surface.view->isExposed()) return;
            if (surface.kind=="launcher" &&
                !surface.view->rootObject()->property("allTilesReady").toBool()) return;
        }
        for (const auto &surface:desktops) {
            if (!surface.view->isExposed() || ((nativeSession || !wallpaper.isEmpty()) &&
                !surface.view->rootObject()->property("wallpaperReady").toBool())) return;
        }
        readiness.stop();
        qInfo()<<"UNITYQT_RELEASE_READY"<<count<<"nativeActions"<<nativeSession;
    });
    readiness.start();
    if (nativeSession) {
        auto toggleOverlay=[&](bool hud) {
            if (dashes.empty()) return false;
            // One global Dash at a time. Prefer the active application's screen.
            bool wasVisible=false;
            for (const auto &dash:dashes) {
                if (dash->isVisible()) {dash->hide();wasVisible=true;}
            }
            if (wasVisible) return true;
            QScreen *target=nullptr;
            if (backend) for (const auto &v:backend->entries()) {
                const auto row=v.toMap();
                if (row.value("active").toBool() && !row.value("minimized").toBool()) {
                    target=app.screenAt(row.value("geometry").toRect().center());
                    if (target) break;
                }
            }
            if (!target) target=app.screenAt(QCursor::pos());
            if (!target) target=app.primaryScreen();
            QQuickView *view=dashes.front().get();
            for (const auto &dash:dashes) if (dash->screen()==target) {view=dash.get();break;}
            if (hud && menus) menus->beginHud();
            view->rootObject()->setProperty("hudMode",hud);
            view->show();
            return true;
        };
        ShellActions shellActions([&]{return toggleOverlay(false);},[&]{return toggleOverlay(true);});
        if (workspaces) QObject::connect(workspaces.get(),&WorkspaceBackend::currentDesktopChanged,&shellActions,[&]{
            for (const auto &dash:dashes) {
                if (!dash->isVisible()) continue;
                const bool hud=dash->rootObject()->property("hudMode").toBool();
                dash->hide();
                if (hud && menus) menus->endHud();
                qInfo()<<"UNITYQT_OVERLAY_DESKTOP_DISMISS"<<(hud ? "hud" : "dash");
            }
        });
        // Keep backend models, registrar and tray ownership alive. Only shell
        // windows are replaced; KWin and ordinary application windows are untouched.
        // Connections/timer live through app.exec(), and are destroyed before surfaces.
        QTimer topologyTimer;
        topologyTimer.setSingleShot(true);
        topologyTimer.setInterval(350);
        std::vector<QMetaObject::Connection> screenConnections;
        unsigned topologyGeneration=0;
        auto scheduleTopology=[&] { readiness.stop(); topologyTimer.start(); };
        auto clearSurfaces=[&] {
            nativeMenus.clear();
            trayMenus.clear();
            sessionMenus.clear();
            // Launcher context refers to its Dash window: destroy launchers first.
            if (menus) menus->endHud();
            surfaces.clear();
            desktops.clear();
            dashes.clear();
        };
        auto watchScreens=[&] {
            for (const auto &connection:screenConnections) QObject::disconnect(connection);
            screenConnections.clear();
            for (auto *screen:app.screens()) {
                screenConnections.push_back(QObject::connect(screen,&QScreen::geometryChanged,&topologyTimer,[&](const QRect&){scheduleTopology();}));
                screenConnections.push_back(QObject::connect(screen,&QScreen::logicalDotsPerInchChanged,&topologyTimer,[&](qreal){scheduleTopology();}));
                screenConnections.push_back(QObject::connect(screen,&QScreen::physicalDotsPerInchChanged,&topologyTimer,[&](qreal){scheduleTopology();}));
            }
        };
        QObject::connect(&app,&QGuiApplication::screenRemoved,&topologyTimer,[&](QScreen*) {
            // Qt emits this before moving windows off the removed output.
            // Do not leave a Surface holding a removed QScreen.
            clearSurfaces();
            scheduleTopology();
        });
        QObject::connect(&app,&QGuiApplication::screenAdded,&topologyTimer,[&](QScreen*){scheduleTopology();});
        QObject::connect(&app,&QGuiApplication::primaryScreenChanged,&topologyTimer,[&](QScreen*){scheduleTopology();});
        QObject::connect(&topologyTimer,&QTimer::timeout,&app,[&] {
            clearSurfaces();
            watchScreens();
            if (app.screens().isEmpty()) return; // Wait for a subsequent screenAdded.
            if (const int rc=buildSurfaces()) {
                qCritical()<<"UNITYQT_TOPOLOGY_BUILD_FAILED"<<rc;
                app.exit(rc); // Existing service owns failed-shell recovery.
                return;
            }
            qInfo()<<"UNITYQT_TOPOLOGY_REBUILT"<<++topologyGeneration<<app.screens().size();
            for (auto *screen:app.screens())
                qInfo()<<"UNITYQT_SCREEN"<<screen->name()<<screen->geometry()<<"screen DPR"<<screen->devicePixelRatio();
            readiness.start();
        });
        watchScreens();
        return app.exec();
    }
#endif
    // Isolated qualification still requires its fixed starting topology.
    QObject::connect(&app,&QGuiApplication::screenRemoved,&app,[&](QScreen*){app.exit(7);});
    QObject::connect(&app,&QGuiApplication::screenAdded,&app,[&](QScreen*){app.exit(7);});
#ifdef UNITYQT_RELEASE_RUNTIME
    // Private smoke bus only (checked above): own the shell's bus identity, with
    // no actions object, so nested qualification exercises the KWin window-drag
    // plugin's caller check exactly as in a real login.
    qInfo()<<"UNITYQT_SMOKE_SHELL_NAME"<<QDBusConnection::sessionBus().registerService(QStringLiteral("org.unityqt.Shell"));
    return app.exec();
#else
    bool captured = false;
    QString lastTaskCommand, lastDashCommand;
    int dashCommandNumber=0;
    int commandNumber=0;
    QSet<QString> capturedMenus;
    const bool menuSignalGate=qEnvironmentVariable("UNITYQT_MENU_SIGNAL_GATE")=="1";
    int menuStep=0,oldMenuKey=-1,oldMenuGeneration=-1;
    QList<int> oldNestedPath;
    QJsonObject checkBefore,checkAfter,proofSaved;
    auto actionNamed=[](QMenu *menu,const QString &label)->QAction* {
        if (!menu) return nullptr;
        for (auto *a:menu->actions()) if (a->text()==label) return a;
        return nullptr;
    };
    auto readyMenu=[](QMenu *menu){
        return menu && menu->isVisible() && menu->windowHandle() && menu->windowHandle()->isExposed();
    };
    auto captureNative=[&](QMenu *menu,const QString &name)->QJsonObject {
        if (!readyMenu(menu)) return {};
        QJsonArray rows;
        for (auto *action:menu->actions()) {
            if (!action->isVisible()) continue;
            const QRect g=menu->actionGeometry(action);
            rows.append(QJsonObject{{"id",action->data().toInt()},{"label",action->text()},
                {"enabled",action->isEnabled()},{"separator",action->isSeparator()},
                {"submenu",action->menu()!=nullptr},{"checkable",action->isCheckable()},
                {"checked",action->isChecked()},{"x",g.x()},{"y",g.y()},{"w",g.width()},{"h",g.height()}});
        }
        auto pix=menu->grab();
        if (pix.isNull() || !pix.save(evidence.filePath(name+".png"))) return {};
        return QJsonObject{{"class",QString::fromLatin1(menu->metaObject()->className())},
            {"style",menu->style()->objectName()},{"applicationStyle",app.style()->objectName()},
            {"paletteMatches",menu->palette()==app.palette(menu)},{"screen",menu->screen()->name()},
            {"width",menu->width()},{"height",menu->height()},{"dpr",pix.devicePixelRatio()},
            {"exposed",menu->windowHandle()->isExposed()},{"rows",rows}};
    };
    bool traySeen=false,trayRemoved=false;
    const bool trayActionGate=qEnvironmentVariable("UNITYQT_TRAY_ACTION_GATE")=="1";
    const bool traySignalGate=qEnvironmentVariable("UNITYQT_TRAY_SIGNAL_GATE")=="1";
    bool trayUpdated=false;
    int trayControlStep=0;
    int sessionStep=0;
    QJsonObject sessionProof;
    const QStringList sessionActions{"lock","logout","suspend","restart","shutdown"};
    QPoint trayPoint;
    QJsonObject trayMenuProof;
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
            if (trayControlsGate && interactionRun && trayUpdated && target && trayControlStep<4) {
                auto *native=trayMenus.value(target);
                if (!native || tray->registeredItems().size()!=1) {app.exit(15);return;}
                if (trayControlStep==0) {
                    QVariant result;
                    if (!QMetaObject::invokeMethod(target->rootObject(),"fixtureTrayPoint",
                        Q_RETURN_ARG(QVariant,result),Q_ARG(QVariant,QVariant(fixturePid)))) {app.exit(15);return;}
                    const auto point=QJsonDocument::fromJson(result.toString().toUtf8()).object();
                    if (!point.contains("x") || !point.contains("y")) {app.exit(15);return;}
                    const QPoint local(point.value("x").toInt(),point.value("y").toInt());
                    if (!QRect(QPoint(),target->size()).contains(local)) {app.exit(15);return;}
                    trayPoint=target->screen()->geometry().topLeft()+local;
                    if (!input.click(trayPoint,BTN_MIDDLE)) {app.exit(15);return;}
                    trayControlStep=1;return;
                }
                if (trayControlStep==1) {
                    if (!input.click(trayPoint,BTN_RIGHT)) {app.exit(15);return;}
                    trayControlStep=2;return;
                }
                if (trayControlStep==2) {
                    auto *menu=native->root();
                    if (!readyMenu(menu)) return;
                    auto *action=actionNamed(menu,"ProbeTrayAction");
                    if (!action || !action->isEnabled()) {app.exit(15);return;}
                    trayMenuProof=captureNative(menu,"tray-menu");
                    const auto g=menu->actionGeometry(action);
                    if (trayMenuProof.isEmpty() || !g.isValid() || !menu->rect().contains(g) ||
                        !input.click(menu->mapToGlobal(g.center()))) {app.exit(15);return;}
                    trayControlStep=3;return;
                }
                if (native->root() && native->root()->isVisible()) return;
                if (!input.scroll(trayPoint,15)) {app.exit(15);return;}
                trayControlStep=4;
                trayMenuProof.insert("dismissed",true);
                QSaveFile out(evidence.filePath("tray-menu.json"));
                if (!out.open(QIODevice::WriteOnly) || out.write(QJsonDocument(trayMenuProof).toJson())<0 || !out.commit()) {app.exit(15);return;}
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
                    if (trayControlsGate) record.insert("staleControlsRejected",
                        trayControlStep==4 && !tray->secondary(fixtureTrayKey,0,0) &&
                        !tray->context(fixtureTrayKey,0,0) && !tray->scroll(fixtureTrayKey,120,"vertical") &&
                        tray->menuEndpoint(fixtureTrayKey).isEmpty());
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
                if (interactionRun && (phase=="A" || phase=="Bsilent" || phase=="C")) {
                    auto *native=nativeMenus.value(target);
                    if (!native || !target) {app.exit(14);return;}
                    auto open=[&](const QString &label) {
                        QVariant result;
                        if (!QMetaObject::invokeMethod(target->rootObject(),"fixtureMenuPoint",
                            Q_RETURN_ARG(QVariant,result),Q_ARG(QVariant,QVariant(fixturePid)),
                            Q_ARG(QVariant,QVariant(label)))) return false;
                        const auto point=QJsonDocument::fromJson(result.toString().toUtf8()).object();
                        if (!point.contains("x") || !point.contains("y")) return false;
                        const QPoint pos(point.value("x").toInt(),point.value("y").toInt());
                        if (!QRect(QPoint(),target->size()).contains(pos)) return false;
                        return input.click(target->screen()->geometry().topLeft()+pos);
                    };
                    auto clickAction=[&](QMenu *menu,QAction *action) {
                        if (!readyMenu(menu) || !action || !action->isEnabled()) return false;
                        const QRect g=menu->actionGeometry(action);
                        if (!g.isValid() || !menu->rect().contains(g)) return false;
                        return input.click(menu->mapToGlobal(g.center()));
                    };
                    QMenu *root=native->root();
                    if (phase=="A") {
                        if (menuStep==0) {if (!open("ProbeFile")) {app.exit(14);return;} menuStep=1;return;}
                        if (menuStep==1) {
                            if (!readyMenu(root)) return;
                            auto proof=captureNative(root,"menu-dropdown");
                            auto *leaf=actionNamed(root,"ProbeOpen");
                            auto *disabled=actionNamed(root,"ProbeDisabled");
                            if (proof.isEmpty() || !leaf || !disabled) {app.exit(14);return;}
                            const int top=model.value("menus").toList().first().toMap().value("id").toInt();
                            proof.insert("disabledRejected",!disabled->isEnabled() &&
                                !menus->clickPath(native->key(),native->generation(),{top,disabled->data().toInt()}));
                            proofSaved=proof;
                            if (!clickAction(root,leaf)) {app.exit(14);return;}
                            menuStep=2;return;
                        }
                        if (root && root->isVisible()) return;
                        proofSaved.insert("dismissed",true);
                        record.insert("popup",proofSaved);
                        record.insert("dispatched",true);
                        menuStep=0;
                    } else if (phase=="Bsilent") {
                        if (menuStep==0) {if (!open("ProbeNavigate")) {app.exit(14);return;} menuStep=1;return;}
                        if (menuStep==5) {
                            if (root && root->isVisible()) return;
                            proofSaved.insert("keyboardDispatched",true);
                            proofSaved.insert("dismissed",true);
                            record.insert("cascade",proofSaved);
                            menuStep=0;
                        } else {
                            if (!readyMenu(root)) return;
                            auto *more=actionNamed(root,"ProbeMore");
                            if (!more || !more->menu()) {app.exit(14);return;}
                            auto *sub=more->menu();
                            if (menuStep==1) {
                                if (!clickAction(root,more)) {app.exit(14);return;}
                                menuStep=2;return;
                            }
                            if (menuStep==2) {
                                if (!readyMenu(sub)) return;
                                auto *deep=actionNamed(sub,"ProbeDeeper");
                                auto *disabled=actionNamed(sub,"ProbeNestedDisabled");
                                if (!deep || !deep->menu() || !disabled) {app.exit(14);return;}
                                auto proof=captureNative(sub,"menu-cascade");
                                auto parent=captureNative(root,"menu-cascade-parent");
                                if (proof.isEmpty() || parent.isEmpty()) {app.exit(14);return;}
                                const int top=model.value("menus").toList().at(1).toMap().value("id").toInt();
                                proof.insert("disabledRejected",!disabled->isEnabled() &&
                                    !menus->clickPath(native->key(),native->generation(),{top,more->data().toInt(),disabled->data().toInt()}));
                                proof.insert("parent",parent);
                                proofSaved=proof;
                                if (!clickAction(sub,deep)) {app.exit(14);return;}
                                menuStep=3;return;
                            }
                            auto *deep=actionNamed(sub,"ProbeDeeper");
                            auto *third=deep?deep->menu():nullptr;
                            if (!readyMenu(third)) return;
                            auto *leaf=actionNamed(third,"ProbeDeepAction");
                            if (!leaf) {app.exit(14);return;}
                            if (menuStep==3) {
                                auto proof=captureNative(third,"menu-deep");
                                if (proof.isEmpty()) {app.exit(14);return;}
                                const int top=model.value("menus").toList().at(1).toMap().value("id").toInt();
                                oldMenuKey=native->key();oldMenuGeneration=native->generation();
                                oldNestedPath={top,more->data().toInt(),deep->data().toInt(),leaf->data().toInt()};
                                proofSaved.insert("wrongParentRejected",!menus->clickPath(oldMenuKey,oldMenuGeneration,{top,leaf->data().toInt()}));
                                proofSaved.insert("deep",proof);
                                // A menu with one entry may already have selected it.
                                // Still exercise native keyboard selection before Return.
                                if (third->activeAction()!=leaf && !input.key(KEY_DOWN)) {app.exit(14);return;}
                                menuStep=4;return;
                            }
                            if (third->activeAction()!=leaf) return;
                            if (!input.key(KEY_ENTER)) {app.exit(14);return;}
                            menuStep=5;return;
                        }
                    } else {
                        if (menuStep==0) {if (!open("ProbeTools")) {app.exit(14);return;} menuStep=1;return;}
                        if (menuStep==1) {
                            if (!readyMenu(root)) return;
                            auto *toggle=actionNamed(root,"ProbeToggle");
                            if (!toggle || !toggle->isChecked()) return;
                            checkBefore=captureNative(root,"menu-checked");
                            if (checkBefore.isEmpty() || !clickAction(root,toggle)) {app.exit(14);return;}
                            menuStep=2;return;
                        }
                        if (menuStep==2) {
                            if (root && root->isVisible()) return;
                            const auto rows=model.value("menus").toList().at(1).toMap().value("children").toList();
                            bool updated=false;
                            for (const auto &v:rows) if (v.toMap().value("label")=="ProbeToggle" &&
                                v.toMap().value("toggleState").toInt()==0) updated=true;
                            if (!updated) return;
                            if (!open("ProbeTools")) {app.exit(14);return;}
                            menuStep=3;return;
                        }
                        if (menuStep==3) {
                            if (!readyMenu(root)) return;
                            auto *toggle=actionNamed(root,"ProbeToggle");
                            if (!toggle || toggle->isChecked()) return;
                            checkAfter=captureNative(root,"menu-unchecked");
                            if (checkAfter.isEmpty() || !input.key(KEY_ESC)) {app.exit(14);return;}
                            menuStep=4;return;
                        }
                        if (menuStep==4) {
                            if (root && root->isVisible()) return;
                            if (!open("ProbeTools")) {app.exit(14);return;}
                            menuStep=5;return;
                        }
                        if (menuStep==5) {
                            if (!readyMenu(root)) return;
                            // Click inside the known disposable application, not the
                            // desktop: retain its active menu exporter for reopen.
                            QPoint outside;
                            bool found=false;
                            for (const auto &v:backend->entries()) {
                                const auto row=v.toMap();
                                if (row.value("pid").toUInt()!=fixturePid || row.value("key").toInt()!=native->key()) continue;
                                const auto g=row.value("geometry").toRect();
                                if (g.width()<80 || g.height()<80) continue;
                                outside=QPoint(g.right()-30,g.bottom()-30);
                                found=target->screen()->geometry().contains(outside) &&
                                    !QRect(root->mapToGlobal(QPoint()),root->size()).contains(outside);
                                if (found) break;
                            }
                            if (!found || !input.click(outside)) {app.exit(14);return;}
                            menuStep=6;return;
                        }
                        if (menuStep==6) {
                            if (root && root->isVisible()) return;
                            if (!open("ProbeTools")) {app.exit(14);return;}
                            menuStep=7;return;
                        }
                        if (!readyMenu(root)) return;
                        record.insert("interaction",QJsonObject{{"checked",checkBefore},{"unchecked",checkAfter},
                            {"escapeDismissed",true},{"outsideDismissed",true},{"reopened",true}});
                        menuStep=0;
                    }
                } else if (phase=="A") record.insert("dispatched",menus->fixtureClick(fixturePid));
                if (interactionRun && phase=="closed") {
                    bool hidden=true;
                    for (auto *native:nativeMenus) if (native->root() && native->root()->isVisible()) hidden=false;
                    record.insert("popupsHidden",hidden);
                    record.insert("staleNestedRejected",!oldNestedPath.isEmpty() &&
                        !menus->clickPath(oldMenuKey,oldMenuGeneration,oldNestedPath));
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
        if (captured && interactionRun && sessionControlsGate &&
            QFileInfo::exists(evidence.filePath("session-controls-request")) &&
            !QFileInfo::exists(evidence.filePath("session-controls.json"))) {
            QQuickView *target=nullptr;
            for (const auto &v:surfaces) if (v.kind=="panel" && v.screen==app.primaryScreen()) target=v.view.get();
            auto *session=sessionMenus.value(target);
            if (!target || !session) {app.exit(16);return;}
            const int actionIndex=sessionStep/3;
            if (actionIndex==sessionActions.size()) {
                sessionProof.insert("dispatched",QJsonArray::fromStringList(session->dispatched()));
                sessionProof.insert("invalidRejected",!session->request("invalid"));
                sessionProof.insert("disabledRejected",!session->request("switch"));
                QSaveFile out(evidence.filePath("session-controls.json"));
                if (!out.open(QIODevice::WriteOnly) || out.write(QJsonDocument(sessionProof).toJson())<0 || !out.commit()) {app.exit(16);return;}
                return;
            }
            if (sessionStep%3==0) {
                QVariant value;
                if (!QMetaObject::invokeMethod(target->rootObject(),"fixtureSessionPoint",Q_RETURN_ARG(QVariant,value))) {app.exit(16);return;}
                const auto p=QJsonDocument::fromJson(value.toString().toUtf8()).object();
                if (!p.contains("x") || !p.contains("y")) {app.exit(16);return;}
                const QPoint local(p.value("x").toInt(),p.value("y").toInt());
                if (!QRect(QPoint(),target->size()).contains(local) ||
                    !input.click(target->screen()->geometry().topLeft()+local)) {app.exit(16);return;}
                ++sessionStep;return;
            }
            auto *menu=session->root();
            if (sessionStep%3==1) {
                if (!readyMenu(menu)) return;
                if (sessionStep==1) {
                    sessionProof=captureNative(menu,"session-controls");
                    if (sessionProof.isEmpty()) {app.exit(16);return;}
                    QJsonArray ids,enabled;
                    for (auto *a:menu->actions()) {ids.append(a->data().toString());enabled.append(a->isEnabled());}
                    sessionProof.insert("ids",ids);sessionProof.insert("enabled",enabled);
                }
                QAction *action=nullptr;
                for (auto *a:menu->actions()) if (a->data().toString()==sessionActions.at(actionIndex)) action=a;
                if (!action || !action->isEnabled()) {app.exit(16);return;}
                const auto g=menu->actionGeometry(action);
                if (!g.isValid() || !menu->rect().contains(g) || !input.click(menu->mapToGlobal(g.center()))) {app.exit(16);return;}
                ++sessionStep;return;
            }
            if ((menu && menu->isVisible()) || session->dispatched().size()!=actionIndex+1) return;
            ++sessionStep;return;
        }
        if (captured && live) {
            // Test-only protocol, limited to the disposable named fixture.
            QFile command(evidence.filePath("task-command.txt"));
            if (!command.open(QIODevice::ReadOnly)) return;
            const QString request=QString::fromUtf8(command.readAll()).trimmed();
            if (request.isEmpty() || request==lastTaskCommand) return;
            // Force only the fixture's own panel controls visible, then
            // wait for their actual original artwork before observing/dispatch.
            for (const auto &surface:surfaces) {
                if (surface.kind!="panel") continue;
                auto *root=surface.view->rootObject();
                const bool available=root->property("controlsAvailable").toBool();
                root->setProperty("forceControls",available);
                if (available && !root->property("controlsReady").toBool()) return;
            }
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
                if (s.kind=="panel" && row.value("controlsReady").toBool() && row.value("present").toBool() && parts[1]=="observe") {
                    const auto image=s.view->grabWindow();
                    if (image.isNull() || !image.save(evidence.filePath("task-controls-"+parts[0]+".png"))) {app.exit(10);return;}
                }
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
            if (commandNumber==5) {
                for (const auto &surface:surfaces)
                    if (surface.kind=="panel") surface.view->rootObject()->setProperty("forceControls",false);
            }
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
    QTimer::singleShot(sessionControlsGate ? 260000 : nativeMenuGate ? 240000 : trayGate ? 190000 : menuGate ? 150000 : appGate ? 100000 : 60000,&app,[&]{qCritical()<<"UNITYQT_PROBE_TIMEOUT";app.exit(8);});
    return app.exec();
#endif
}
