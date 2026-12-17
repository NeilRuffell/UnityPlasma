// Panel application identity: the production resolver (a port of Plasma
// 6.7.5 libtaskmanager's windowUrlFromMetadata/servicesFromPid/
// servicesFromCmdLine/appDataFromUrl) on the real KService/KSycoca, with
// private XDG directories holding only the fixture desktop entries and real
// helper processes for the PID paths. Covers native applications, a Wayland
// app_id that differs from the desktop ID (StartupWMClass, Name, reverse-DNS
// suffix, command line), Snap (BAMF_DESKTOP_FILE_HINT), Flatpak (exported
// desktop ID), AppImage (APPDIR), a custom user entry overriding a system
// entry, localized names, an app-*.scope cgroup that is not used (as in
// Plasma) and the binary-name fallback.
// With UNITYQT_TASKMANAGER_PARITY, every case is also resolved by the real
// libtaskmanager (TaskManager::windowUrlFromMetadata + appDataFromUrl) and the
// results must be identical.
#include "application-identity.h"
#include <QDir>
#include <QFileInfo>
#include <QFile>
#include <QGuiApplication>
#include <QProcess>
#include <QTemporaryDir>
#include <QThread>
#include <cstdio>
#include <cstdlib>
#ifdef UNITYQT_TASKMANAGER_PARITY
#include <taskmanager/tasktools.h>
#endif

namespace {
int failures=0;
void check(bool ok,const QString &name,const QString &detail=QString())
{
    std::printf("%s %s %s\n",ok?"PASS":"FAIL",qPrintable(name),qPrintable(detail));
    if (!ok) ++failures;
}
void write(const QString &path,const QString &body)
{
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly)) std::abort();
    f.write(("[Desktop Entry]\nType=Application\n"+body).toUtf8());
}
}

int main(int argc,char **argv)
{
    QTemporaryDir root;
    if (!root.isValid()) return 2;
    const QString home=root.path()+"/home", sys=root.path()+"/sys", flat=root.path()+"/flatpak/exports/share";
    const QString bin=root.path()+"/bin", image=root.path()+"/appimage-mount";
    for (const auto &d:{home+"/applications",sys+"/applications",flat+"/applications",bin,image,root.path()+"/cache",root.path()+"/config"})
        QDir().mkpath(d);
    qputenv("XDG_DATA_HOME",home.toUtf8());
    qputenv("XDG_DATA_DIRS",(sys+":"+flat).toUtf8());
    qputenv("XDG_CACHE_HOME",(root.path()+"/cache").toUtf8());
    qputenv("XDG_CONFIG_HOME",(root.path()+"/config").toUtf8());
    qputenv("XDG_CONFIG_DIRS",(root.path()+"/none").toUtf8());
    qputenv("PATH",(bin+":/usr/bin:/bin").toUtf8());
    qputenv("LANGUAGE","fr");
    qputenv("LC_ALL","fr_FR.UTF-8");
    // Helper executables: copies of identity-process-helper (built next to this
    // test) under distinct names. Not copies of sleep: on Ubuntu 26.10 that is
    // the rust-coreutils multi-call binary, which exits at once under any
    // other name, leaving no process to resolve.
    const QString helper=qEnvironmentVariableIsSet("UNITYQT_IDENTITY_HELPER") ?
        qEnvironmentVariable("UNITYQT_IDENTITY_HELPER") :
        QFileInfo(QString::fromLocal8Bit(argv[0])).absolutePath()+"/identity-process-helper";
    for (const auto &n:{"uqt-exact","uqt-base","uqt-unknown","uqt-snap","uqt-image","uqt-scope"})
        if (!QFile::copy(helper,bin+"/"+n) || !QFile::setPermissions(bin+"/"+n,QFile::ReadOwner|QFile::WriteOwner|QFile::ExeOwner)) {
            std::fprintf(stderr,"cannot install helper %s\n",qPrintable(helper)); return 3;
        }
    const QString A=sys+"/applications/";
    // Native, desktop ID = app_id, localized.
    write(A+"org.example.Native.desktop","Name=Native\nName[fr]=Natif\nExec=native %U\n");
    // app_id differs from desktop ID.
    write(A+"org.example.Viewer.desktop","Name=Viewer\nExec=viewer\nStartupWMClass=viewer-window\n");
    write(A+"shared-one.desktop","Name=Shared One\nExec=one\nStartupWMClass=SharedClass\n");
    write(A+"shared-two.desktop","Name=Shared Two\nExec=two\nStartupWMClass=SharedClass\n");
    write(A+"fancy.desktop","Name=Fancy Editor\nExec=fancy\n");
    write(A+"org.kde.dragonplayer.desktop","Name=Dragon Player\nExec=dragon\n");
    write(A+"exact-cmd.desktop","Name=Exact Command\nExec="+bin+"/uqt-exact 3001\n");
    write(A+"base-cmd.desktop","Name=Base Command\nExec=uqt-base 3002\n");
    write(A+"hidden-tool.desktop","Name=Hidden Tool\nExec=hidden\nNoDisplay=true\n");
    // Snap: desktop file outside the app_id namespace, named by BAMF hint.
    write(A+"snapapp_snapapp.desktop","Name=Snap App\nExec=/snap/bin/snapapp\n");
    // Flatpak: exported entry, app_id = Flatpak ID.
    write(flat+"/applications/org.example.Flat.desktop","Name=Flat App\nExec=flatpak run org.example.Flat\nX-Flatpak=org.example.Flat\n");
    // Custom user entry overriding the system copy.
    write(A+"org.example.Custom.desktop","Name=System Custom\nExec=custom\n");
    write(home+"/applications/org.example.Custom.desktop","Name=My Custom Name\nExec=custom\n");
    // AppImage: desktop file only inside the mounted image.
    write(image+"/MyImage.desktop","Name=My AppImage\nExec=AppRun\n");

    qputenv("QT_QPA_PLATFORM","offscreen");
    QGuiApplication app(argc,argv);
    auto spawn=[&](const QString &program,const QStringList &args,const QStringList &env={}){
        auto *p=new QProcess(&app);
        auto e=QProcessEnvironment::systemEnvironment();
        for (const auto &kv:env) e.insert(kv.section('=',0,0),kv.section('=',1));
        p->setProcessEnvironment(e);
        p->start(program,args);
        if (!p->waitForStarted()) std::abort();
        QThread::msleep(50); // exec complete: /proc shows the helper
        // Fixture precondition, reported separately from resolver results:
        // the helper must still be running with the intended command line.
        QFile cmd(QStringLiteral("/proc/%1/cmdline").arg(p->processId()));
        const QByteArray line=cmd.open(QIODevice::ReadOnly) ? cmd.readAll().replace('\0',' ').trimmed() : QByteArray();
        const QByteArray want=(program+" "+args.join(' ')).toLocal8Bit();
        check(p->state()==QProcess::Running && line==want,"fixture-helper-running-"+QFileInfo(program).fileName(),QString::fromLocal8Bit(line));
        return quint32(p->processId());
    };
    const quint32 exactPid=spawn(bin+"/uqt-exact",{"3001"});
    const quint32 basePid=spawn(bin+"/uqt-base",{"3002"});
    const quint32 unknownPid=spawn(bin+"/uqt-unknown",{"3003"});
    const quint32 snapPid=spawn(bin+"/uqt-snap",{"3004"},{"BAMF_DESKTOP_FILE_HINT="+A+"snapapp_snapapp.desktop"});
    const quint32 imagePid=spawn(bin+"/uqt-image",{"3005"},{"APPDIR="+image});
    const quint32 scopePid=spawn(bin+"/uqt-scope",{"3006"});

    ApplicationIdentity identity;
    auto expect=[&](const QString &name,const QString &appId,quint32 pid,const QString &wantName,const QString &wantUrl){
        const QUrl url=ApplicationIdentity::windowUrlFromMetadata(appId,pid);
        const auto data=ApplicationIdentity::appDataFromUrl(url);
        check(data.name==wantName && url.toString()==wantUrl,name,
              QString("%1/%2 -> %3 name=%4").arg(appId).arg(pid).arg(url.toString(),data.name));
#ifdef UNITYQT_TASKMANAGER_PARITY
        const QUrl kdeUrl=TaskManager::windowUrlFromMetadata(appId,pid,QString());
        const auto kde=TaskManager::appDataFromUrl(kdeUrl);
        check(kdeUrl==url && kde.name==data.name && kde.id==data.id,"parity-"+name,
              QString("kde %1 name=%2 id=%3 | port %4 name=%5 id=%6").arg(kdeUrl.toString(),kde.name,kde.id,url.toString(),data.name,data.id));
#endif
    };
    expect("native-desktop-id-localized","org.example.Native",0,"Natif","applications:org.example.Native.desktop");
    expect("native-desktop-id-case-insensitive","org.example.native",0,"Natif","applications:org.example.Native.desktop");
    expect("mismatched-app-id-startup-wm-class","viewer-window",0,"Viewer","applications:org.example.Viewer.desktop");
    expect("startup-wm-class-case-insensitive","VIEWER-WINDOW",0,"Viewer","applications:org.example.Viewer.desktop");
    expect("mismatched-app-id-name","fancy editor",0,"Fancy Editor","applications:fancy.desktop");
    expect("mismatched-app-id-reverse-dns-suffix","dragonplayer",0,"Dragon Player","applications:org.kde.dragonplayer.desktop");
    expect("nodisplay-entry-by-desktop-id","hidden-tool",0,"Hidden Tool","applications:hidden-tool.desktop");
    expect("mismatched-app-id-exact-command-line","unrelated-id-1",exactPid,"Exact Command","applications:exact-cmd.desktop");
    expect("mismatched-app-id-command-basename","unrelated-id-2",basePid,"Base Command","applications:base-cmd.desktop");
    expect("snap-bamf-desktop-file-hint","snap-window-id",snapPid,"Snap App","applications:snapapp_snapapp.desktop");
    expect("flatpak-exported-desktop-id","org.example.Flat",0,"Flat App","applications:org.example.Flat.desktop");
    expect("custom-user-entry-overrides-system","org.example.Custom",0,"My Custom Name","applications:org.example.Custom.desktop");
    expect("appimage-appdir-desktop-file","myimage-runtime",imagePid,"My AppImage","file://"+image+"/MyImage.desktop");
    expect("unknown-process-binary-name","unrelated-id-3",unknownPid,"uqt-unknown","file://"+bin+"/uqt-unknown");
    // A self-named systemd scope (app-<reverse DNS>-<pid>.scope, as observed for
    // Chromium) is not identity evidence for Plasma either: only metadata and
    // the process are used, so the process command line decides here.
    expect("scope-name-not-used-binary-fallback","chromium-browser-like",scopePid,"uqt-scope","file://"+bin+"/uqt-scope");
    expect("no-app-id-no-pid","",0,"","");
    // Ambiguous StartupWMClass: Plasma picks by menuId prefix, else first;
    // the port must make the same choice (checked by parity), and a name.
    {
        const QUrl url=ApplicationIdentity::windowUrlFromMetadata("sharedclass",0);
        const auto data=ApplicationIdentity::appDataFromUrl(url);
        check(data.name=="Shared One" || data.name=="Shared Two","ambiguous-startup-wm-class-plasma-choice",url.toString()+" "+data.name);
#ifdef UNITYQT_TASKMANAGER_PARITY
        check(TaskManager::windowUrlFromMetadata("sharedclass",0,QString())==url,"parity-ambiguous-startup-wm-class");
#endif
    }
    // resolve(): the panel's entry point (and its cache).
    const auto r=identity.resolve("viewer-window",0);
    check(r.value("name").toString()=="Viewer" && r.value("desktopId").toString()=="org.example.Viewer.desktop","resolve-entry-point",r.value("name").toString());
    check(identity.resolve("viewer-window",0)==r,"resolve-cached");
    check(identity.resolve("",0).isEmpty(),"resolve-empty");
    for (auto *p:app.findChildren<QProcess*>()) { p->kill(); p->waitForFinished(); }
#ifdef UNITYQT_TASKMANAGER_PARITY
    std::printf("PARITY with libtaskmanager: checked\n");
#endif
    std::printf("RESULT %s failures=%d\n",failures?"FAIL":"PASS",failures);
    return failures?1:0;
}
