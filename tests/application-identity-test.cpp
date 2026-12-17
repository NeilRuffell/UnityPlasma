// Window app_id/PID to desktop entry resolution (panel application name).
// Uses the real KService/KSycoca on private XDG directories that hold only the
// fixture desktop entries below, so no host entry can influence the result.
// Covers desktop IDs that differ from the Wayland app_id: a snap whose app_id
// is not its desktop ID (modelled on Chromium's snap), a Flatpak, a unique and
// an ambiguous StartupWMClass, NoDisplay entries, localized names and a
// launcher/terminal scope that must not name the window, and systemd XDG
// application launch scopes (app-[<launcher>-]<ID>-<random>.scope), including
// the physically observed app-org.chromium.Chromium-235835.scope with app_id
// chromium-browser, accepted only for the launched process itself.
#include "application-identity.h"
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <cstdio>
#include <cstdlib>

namespace {
int failures=0;
void check(bool ok,const char *name,const QString &detail=QString())
{
    std::printf("%s %s %s\n",ok?"PASS":"FAIL",name,qPrintable(detail));
    if (!ok) ++failures;
}
void write(const QString &dir,const QString &id,const QString &body)
{
    QFile f(dir+"/"+id);
    if (!f.open(QIODevice::WriteOnly)) std::abort();
    f.write(("[Desktop Entry]\nType=Application\n"+body).toUtf8());
}
QString cg(const QString &unit)
{
    return "0::/user.slice/user-1000.slice/user@1000.service/app.slice/"+unit+"\n";
}
QString show(const QVariantMap &m)
{
    return m.isEmpty() ? QStringLiteral("none") :
        m.value("name").toString()+" ("+m.value("desktopId").toString()+", "+m.value("method").toString()+")";
}
}

int main(int argc,char **argv)
{
    QTemporaryDir root;
    if (!root.isValid()) return 2;
    const QString data=root.path()+"/data", apps=data+"/applications";
    QDir().mkpath(apps);
    QDir().mkpath(root.path()+"/cache");
    QDir().mkpath(root.path()+"/config");
    qputenv("XDG_DATA_HOME",data.toUtf8());
    qputenv("XDG_DATA_DIRS",(root.path()+"/none").toUtf8());
    qputenv("XDG_CACHE_HOME",(root.path()+"/cache").toUtf8());
    qputenv("XDG_CONFIG_HOME",(root.path()+"/config").toUtf8());
    qputenv("XDG_CONFIG_DIRS",(root.path()+"/none").toUtf8());
    qputenv("LANGUAGE","fr");
    qputenv("LC_ALL","fr_FR.UTF-8");
    // Chromium's snap: desktop ID chromium_chromium, StartupWMClass chromium,
    // while the browser's Wayland app_id is chromium-browser.
    write(apps,"chromium_chromium.desktop","Name=Chromium\nExec=env BAMF_DESKTOP_FILE_HINT=/var/lib/snapd/desktop/applications/chromium_chromium.desktop /snap/bin/chromium %U\nIcon=chromium\nStartupWMClass=chromium\n");
    write(apps,"org.example.Alpha.desktop","Name=Alpha\nName[fr]=Alpha (fr)\nExec=alpha\n");
    write(apps,"gamma.desktop","Name=Gamma Hidden Entry\nExec=gamma\nNoDisplay=true\n");
    write(apps,"beta.desktop","Name=Beta\nExec=beta\nStartupWMClass=BetaWindow\n");
    write(apps,"shared-one.desktop","Name=Shared One\nExec=one\nStartupWMClass=Shared\n");
    write(apps,"shared-two.desktop","Name=Shared Two\nExec=two\nStartupWMClass=Shared\n");
    write(apps,"org.example.Flat.desktop","Name=Flat\nExec=flatpak run org.example.Flat\n");
    write(apps,"org.example.Term.desktop","Name=Example Terminal\nExec=term\n");
    write(apps,"my-snap_my-app.desktop","Name=My Snap App\nExec=my-snap.my-app\n");
    // Generic launch-scope fixtures; Chromium's deb/PPA-style entry has no
    // StartupWMClass and an app_id unrelated to its desktop ID.
    write(apps,"org.chromium.Chromium.desktop","Name=Chromium\nName[fr]=Chromium\nExec=chromium %U\nIcon=chromium\n");
    write(apps,"org.example.Launched.desktop","Name=Launched\nName[fr]=Lancé\nExec=launched\n");
    write(apps,"org.example.My-App.desktop","Name=My App\nExec=my-app\n");
    write(apps,"org.example.Svc.desktop","Name=Service App\nExec=svc\n");
    QCoreApplication app(argc,argv);
    ApplicationIdentity id;
    auto expect=[&](const char *name,const QString &appId,const QString &cgroup,const QString &wantName,const QString &wantMethod){
        ApplicationIdentity::Context c; c.cgroup=cgroup;
        const auto r=id.resolveWithContext(appId,c);
        check(r.value("name").toString()==wantName && r.value("method").toString()==wantMethod,name,appId+" -> "+show(r));
    };
    const QString chromiumScope=cg("snap.chromium.chromium-6bb7e1d6-7e39-4a1d-b9e6-6b0b6c3a3b2f.scope");
    expect("chromium-snap-scope-names-chromium","chromium-browser",chromiumScope,"Chromium","sandbox-scope");
    expect("chromium-without-scope-not-guessed","chromium-browser","","","");
    expect("chromium-desktop-id-app-id","chromium_chromium","","Chromium","desktop-id");
    expect("chromium-wm-class","chromium","","Chromium","startup-wm-class");
    expect("exact-desktop-id-localized-name","org.example.Alpha","","Alpha (fr)","desktop-id");
    expect("desktop-suffix-tolerated","org.example.Alpha.desktop","","Alpha (fr)","desktop-id");
    expect("exact-id-wins-over-scope","org.example.Alpha",chromiumScope,"Alpha (fr)","desktop-id");
    expect("nodisplay-entry-still-named","gamma","","Gamma Hidden Entry","desktop-id");
    expect("unique-startup-wm-class-case-insensitive","betawindow","","Beta","startup-wm-class");
    expect("ambiguous-startup-wm-class-not-guessed","shared","","","");
    expect("flatpak-scope","flat-window",cg("app-flatpak-org.example.Flat-48213.scope"),"Flat","sandbox-scope");
    expect("snap-names-with-dashes","my-app-window",cg("snap.my-snap.my-app-0b4c2a5e-1111-2222-3333-444455556666.scope"),"My Snap App","sandbox-scope");
    expect("launch-scope-unverified-not-trusted","chromium-browser",cg("app-org.chromium.Chromium-235835.scope"),"","");
    expect("terminal-scope-not-trusted","unknown-tool",cg("app-org.example.Term-4242.scope"),"","");
    expect("launcher-scope-not-trusted","unknown-tool",cg("app-gnome-org.example.Term-4242.scope"),"","");
    expect("unknown-snap-falls-through","beta-tool",cg("snap.other.thing-0b4c2a5e-1111-2222-3333-444455556666.scope"),"","");
    expect("empty-app-id-snap-scope","",chromiumScope,"Chromium","sandbox-scope");
    expect("no-match","org.example.Missing","","","");
    check(ApplicationIdentity::sandboxDesktopIds(cg("snap.firefox.firefox.service")+"1:name=systemd:/x\n")==QStringList{"firefox_firefox"},
          "parse-snap-service",ApplicationIdentity::sandboxDesktopIds(cg("snap.firefox.firefox.service")).join(","));
    check(ApplicationIdentity::sandboxDesktopIds(cg("app-flatpak-org.example.My\\x2dApp-7.scope"))==QStringList{"org.example.My-App"},
          "parse-flatpak-escaped",ApplicationIdentity::sandboxDesktopIds(cg("app-flatpak-org.example.My\\x2dApp-7.scope")).join(","));
    // systemd XDG application launch scopes, with the process facts the
    // resolver reads from /proc and /sys/fs/cgroup.
    auto launch=[&](const char *name,const QString &appId,const QString &unit,bool tty,bool launched,const QString &wantName,const QString &wantMethod){
        ApplicationIdentity::Context c; c.cgroup=cg(unit); c.controllingTerminal=tty; c.scopeLaunch=launched;
        const auto r=id.resolveWithContext(appId,c);
        check(r.value("name").toString()==wantName && r.value("method").toString()==wantMethod,name,appId+" "+unit+" -> "+show(r));
    };
    launch("observed-chromium-launch-scope","chromium-browser","app-org.chromium.Chromium-235835.scope",false,true,"Chromium","launch-scope");
    launch("chromium-launch-scope-from-terminal-rejected","chromium-browser","app-org.chromium.Chromium-235835.scope",true,true,"","");
    launch("chromium-launch-scope-child-of-running-app-rejected","chromium-browser","app-org.chromium.Chromium-235835.scope",false,false,"","");
    launch("generic-launch-scope-localized","some-window","app-org.example.Launched-1234.scope",false,true,"Lancé","launch-scope");
    launch("launcher-prefixed-launch-scope","some-window","app-kde-org.example.Launched-0f3a9c.scope",false,true,"Lancé","launch-scope");
    launch("escaped-dash-launch-scope","some-window","app-org.example.My\\x2dApp-77.scope",false,true,"My App","launch-scope");
    launch("service-launch-unit","some-window","app-org.example.Svc@4b2e1c.service",false,true,"Service App","launch-scope");
    launch("service-launch-unit-no-instance","some-window","app-org.example.Svc.service",false,true,"Service App","launch-scope");
    launch("terminal-launched-tool-not-named-terminal","unknown-tool","app-org.example.Term-4242.scope",true,true,"","");
    launch("terminal-tab-child-not-named-terminal","unknown-tool","app-org.example.Term-4242.scope",false,false,"","");
    launch("unknown-launch-scope-id","some-window","app-org.example.Missing-12.scope",false,true,"","");
    launch("exact-id-wins-over-launch-scope","org.example.Alpha","app-org.example.Launched-1.scope",false,true,"Alpha (fr)","desktop-id");
    launch("unique-wm-class-wins-over-launch-scope","betawindow","app-org.example.Launched-1.scope",false,true,"Beta","startup-wm-class");
    launch("launch-scope-decides-ambiguous-wm-class","shared","app-shared\\x2done-9.scope",false,true,"Shared One","launch-scope");
    launch("non-app-unit-ignored","some-window","session-3.scope",false,true,"","");
    // Launched-process rule on synthetic process tables {pid, ppid, start}.
    using P=ApplicationIdentity::Process;
    check(ApplicationIdentity::launchedProcess(10,{P{10,1,100},P{11,10,150},P{12,10,160}}),"launched-leader-with-children");
    check(ApplicationIdentity::launchedProcess(11,{P{10,1,100},P{11,10,150}}),"launched-through-wrapper-parent");
    check(!ApplicationIdentity::launchedProcess(12,{P{10,1,100},P{11,10,120},P{12,10,150}}),"later-child-of-running-app-rejected");
    check(!ApplicationIdentity::launchedProcess(13,{P{10,1,100}}),"process-outside-scope-rejected");
    check(ApplicationIdentity::launchedProcess(11,{P{10,1,100},P{11,10,150},P{12,10,150}}),"same-tick-sibling-ignored");
    // Live path: this process's own /proc facts (no sandbox scope expected).
    const auto own=ApplicationIdentity::processContext(int(QCoreApplication::applicationPid()));
    check(!own.cgroup.isEmpty(),"live-process-context-read",own.cgroup.trimmed()+QString(" tty=%1 launch=%2").arg(own.controllingTerminal).arg(own.scopeLaunch));
    const auto live=id.resolve("org.example.Alpha",int(QCoreApplication::applicationPid()));
    check(live.value("name").toString()=="Alpha (fr)","live-pid-resolution",show(live));
    check(id.resolve("org.example.Alpha",int(QCoreApplication::applicationPid()))==live,"cached-result");
    std::printf("RESULT %s failures=%d\n",failures?"FAIL":"PASS",failures);
    return failures?1:0;
}
