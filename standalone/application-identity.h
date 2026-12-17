#pragma once
#include <QHash>
#include <QObject>
#include <QVariantMap>

// One generic mapping from a Wayland window (xdg app_id and client PID) to
// its desktop entry, for the panel's application name. No per-application
// aliases. Order:
//  1. desktop ID equal to the app_id (the xdg-shell convention);
//  2. the desktop ID that the client's own sandbox scope names, from
//     /proc/PID/cgroup: snapd's snap.<snap>.<app> scope is <snap>_<app>.desktop
//     and Flatpak's app-flatpak-<id>-N.scope is <id>.desktop. Only these
//     sandbox-created scopes are used: an ordinary app-*.scope can belong to
//     the launcher or terminal that started the process;
//  3. the single desktop entry whose StartupWMClass equals the app_id
//     (case-insensitive).
// Entries hidden from menus (NoDisplay) still name their application.
class ApplicationIdentity : public QObject {
    Q_OBJECT
public:
    explicit ApplicationIdentity(QObject *parent=nullptr);
    // {desktopId, name, method}; empty map when no desktop entry matches.
    Q_INVOKABLE QVariantMap resolve(const QString &appId,int pid);
    // Same resolution with the cgroup text supplied (qualification).
    QVariantMap resolveWithCgroup(const QString &appId,const QString &cgroup) const;
    // Desktop IDs named by a sandbox scope in /proc/PID/cgroup text.
    static QStringList sandboxDesktopIds(const QString &cgroup);
private:
    QHash<QString,QVariantMap> m_cache;
};
