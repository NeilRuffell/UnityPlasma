// Window app_id/PID to desktop entry resolution (panel application name).
// Uses the real KService/KSycoca on private XDG directories that hold only the
// fixture desktop entries below, so no host entry can influence the result.
// Covers desktop IDs that differ from the Wayland app_id: a snap whose app_id
// is not its desktop ID (modelled on Chromium's snap), a Flatpak, a unique and
// an ambiguous StartupWMClass, NoDisplay entries, localized names and a
// launcher/terminal scope that must not name the window.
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
    QCoreApplication app(argc,argv);
    ApplicationIdentity id;
    auto expect=[&](const char *name,const QString &appId,const QString &cgroup,const QString &wantName,const QString &wantMethod){
        const auto r=id.resolveWithCgroup(appId,cgroup);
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
    expect("terminal-scope-not-trusted","unknown-tool",cg("app-org.example.Term-4242.scope"),"","");
    expect("launcher-scope-not-trusted","unknown-tool",cg("app-gnome-org.example.Term-4242.scope"),"","");
    expect("unknown-snap-falls-through","beta-tool",cg("snap.other.thing-0b4c2a5e-1111-2222-3333-444455556666.scope"),"","");
    expect("empty-app-id-snap-scope","",chromiumScope,"Chromium","sandbox-scope");
    expect("no-match","org.example.Missing","","","");
    check(ApplicationIdentity::sandboxDesktopIds(cg("snap.firefox.firefox.service")+"1:name=systemd:/x\n")==QStringList{"firefox_firefox"},
          "parse-snap-service",ApplicationIdentity::sandboxDesktopIds(cg("snap.firefox.firefox.service")).join(","));
    check(ApplicationIdentity::sandboxDesktopIds(cg("app-flatpak-org.example.My\\x2dApp-7.scope"))==QStringList{"org.example.My-App"},
          "parse-flatpak-escaped",ApplicationIdentity::sandboxDesktopIds(cg("app-flatpak-org.example.My\\x2dApp-7.scope")).join(","));
    // Live path: this process's own /proc cgroup (no sandbox scope expected).
    const auto live=id.resolve("org.example.Alpha",int(QCoreApplication::applicationPid()));
    check(live.value("name").toString()=="Alpha (fr)","live-pid-resolution",show(live));
    check(id.resolve("org.example.Alpha",int(QCoreApplication::applicationPid()))==live,"cached-result");
    std::printf("RESULT %s failures=%d\n",failures?"FAIL":"PASS",failures);
    return failures?1:0;
}
