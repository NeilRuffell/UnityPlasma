#pragma once
#include <QHash>
#include <QList>
#include <QObject>
#include <QVariantMap>

// One generic mapping from a Wayland window (xdg app_id and client PID) to
// its desktop entry, for the panel's application name. No per-application
// aliases. Order:
//  1. desktop ID equal to the app_id (the xdg-shell convention);
//  2. the desktop ID named by the client's own sandbox scope, from
//     /proc/PID/cgroup: snapd's snap.<snap>.<app> scope is <snap>_<app>.desktop
//     and Flatpak's app-flatpak-<id>-N.scope is <id>.desktop;
//  3. the single desktop entry whose StartupWMClass equals the app_id
//     (case-insensitive);
//  4. the desktop ID named by the client's systemd application launch scope
//     (systemd XDG integration: app-[<launcher>-]<desktop ID>-<random>.scope
//     or app-[<launcher>-]<desktop ID>[@<random>].service, '-' in the ID
//     escaped as \x2d). KIO and other XDG launchers create it for the desktop
//     entry they start, but every child process inherits it. It therefore
//     names the window only when the window's process is that launch: no
//     controlling terminal (not started from a shell in a terminal's scope),
//     and every scope process that started before it is one of its ancestors
//     (not a later child of a still-running launcher application).
// Entries hidden from menus (NoDisplay) still name their application.
class ApplicationIdentity : public QObject {
    Q_OBJECT
public:
    struct Process { int pid=0; int ppid=0; qulonglong start=0; };
    // What the resolver needs to know about the window's process.
    struct Context {
        QString cgroup;                 // /proc/PID/cgroup text
        bool controllingTerminal=false; // /proc/PID/stat tty_nr != 0
        bool scopeLaunch=false;         // launchedProcess() for its scope
    };
    explicit ApplicationIdentity(QObject *parent=nullptr);
    // {desktopId, name, method}; empty map when no desktop entry matches.
    Q_INVOKABLE QVariantMap resolve(const QString &appId,int pid);
    // Same resolution with the process context supplied (qualification).
    QVariantMap resolveWithContext(const QString &appId,const Context &context) const;
    // Desktop IDs named by a sandbox scope in /proc/PID/cgroup text.
    static QStringList sandboxDesktopIds(const QString &cgroup);
    // Candidate desktop IDs named by a systemd application launch scope.
    static QStringList launchScopeDesktopIds(const QString &cgroup);
    // True when every process of the scope that started before pid is an
    // ancestor of pid (pid is the launched process or its exec/wrapper chain).
    static bool launchedProcess(int pid,const QList<Process> &scope);
    static Context processContext(int pid);
private:
    QHash<QString,QVariantMap> m_cache;
};
