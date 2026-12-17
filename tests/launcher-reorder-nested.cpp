// Nested-KWin-only fixture for launcher pin reordering with the real Wayland
// drag and drop: the real StandaloneLauncher.qml / LauncherSurface.qml in a
// 64 px layer-shell surface anchored top-left (like the shell's launcher),
// mock catalog and window backend. Input comes from a private fake-input
// driver; this program injects nothing. Also loads a baseline launcher QML
// (main's) for a cost comparison under identical input.
// stdin commands: "mark NAME" prints frames/CPU since the previous mark,
// "quit" prints the final state and exits.
// Usage: launcher-reorder-nested UI_DIR   (QT_QPA_PLATFORM=wayland)
#include <QGuiApplication>
#include <QQmlContext>
#include <QQuickItem>
#include <QQuickView>
#include <QSocketNotifier>
#include <QElapsedTimer>
#include <LayerShellQt/Window>
#include <cstdio>
#include <ctime>
#include <unistd.h>
#include "launcher-reorder-mocks.h"

static double cpuSeconds()
{
    timespec t{};
    clock_gettime(CLOCK_PROCESS_CPUTIME_ID,&t);
    return t.tv_sec+t.tv_nsec/1e9;
}

int main(int argc,char **argv)
{
    QGuiApplication app(argc,argv);
    if (app.arguments().size()!=2 || !QGuiApplication::platformName().startsWith("wayland")) return 2;
    MockWindows windows; MockApplications applications;
    applications.pins={"a","b","missing","c","d","e"};
    windows.rows={QVariantMap{{"key",1},{"uuid","{1}"},{"caption","VLC"},{"appId","vlc"},{"icon","vlc"},
        {"geometry",QRect(200,100,400,300)},{"pid",1},{"pin",QString()},{"active",false},{"minimized",false},
        {"desktops",QStringList()},{"onAllDesktops",true}}};
    QQuickView view;
    view.setFlags(Qt::FramelessWindowHint);
    auto *layer=LayerShellQt::Window::get(&view);
    using L=LayerShellQt::Window;
    layer->setLayer(L::LayerTop);
    layer->setAnchors(L::Anchors(L::AnchorTop|L::AnchorLeft));
    layer->setExclusiveZone(64);
    layer->setKeyboardInteractivity(L::KeyboardInteractivityNone);
    layer->setScope("unityqt-reorder-fixture");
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
    QObject *root=view.rootObject();
    QElapsedTimer clock; clock.start();
    int frames=0; qint64 last=-1, maxInterval=0;
    QObject::connect(&view,&QQuickWindow::frameSwapped,[&]{
        const qint64 now=clock.elapsed();
        if (last>=0) maxInterval=std::max(maxInterval,now-last);
        last=now; ++frames;
    });
    const bool candidate=root->property("systemDrag").isValid();
    std::printf("NESTED start candidate=%d dpr=%.2f\n",candidate,view.devicePixelRatio());
    std::fflush(stdout);
    double markCpu=cpuSeconds();
    QSocketNotifier input(STDIN_FILENO,QSocketNotifier::Read);
    QObject::connect(&input,&QSocketNotifier::activated,[&]{
        char line[256]; const auto n=read(STDIN_FILENO,line,sizeof line-1);
        if (n<=0) { app.quit(); return; }
        line[n]=0;
        for (const auto &cmd:QString::fromUtf8(line).split('\n',Qt::SkipEmptyParts)) {
            if (cmd.startsWith("mark ")) {
                const double cpu=cpuSeconds();
                std::printf("NESTED mark %s t=%lld frames=%d maxIntervalMs=%lld cpuMs=%.1f\n",qPrintable(cmd.mid(5)),
                            clock.elapsed(),frames,maxInterval,(cpu-markCpu)*1000);
                frames=0; maxInterval=0; last=-1; markCpu=cpu;
            } else if (cmd=="quit") {
                std::printf("NESTED final pins=%s writes=%d dragged=%s\n",qPrintable(applications.pins.join(',')),
                            applications.writes,qPrintable(root->property("draggedPin").toString()));
                app.quit();
            }
            std::fflush(stdout);
        }
    });
    return app.exec();
}
