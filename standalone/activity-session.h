#pragma once
// Standalone activity-manager session integration.
//
// kactivitymanagerd 6.7.5 (src/service/Activities.cpp loadLastActivity)
// restores the last used activity from kactivitymanagerdstaterc. When that
// saved identifier is not one of its activities, setCurrentActivity() rejects
// it and the daemon stays in its "limbo" state: CurrentActivity is "" and the
// statistics plugin neither records nor answers Activity::current() queries.
// The daemon has no further fallback. Plasma's shell starts the daemon through
// KActivities::Controller but does not leave limbo either; a UnityQt session has
// no plasmashell at all. ActivitySession is the shell's activity client:
//   - it starts the daemon (D-Bus activation, as plasmashell's Controller does);
//   - when the daemon reports an empty current activity while it has
//     activities, it selects the first of the daemon's own ordered list
//     (ListActivities, the order Next/PreviousActivity use) through the public
//     SetCurrentActivity, which also repairs the saved state;
//   - it never creates, deletes or renames activities and never reads or writes
//     the statistics database; with no activities at all it waits, because the
//     daemon creates its default activity itself on first start.
// Event driven: daemon (re)appearance and CurrentActivityChanged; no timers.
#include <QDBusConnection>
#include <QObject>
#include <QString>

class QDBusServiceWatcher;

class ActivitySession final : public QObject {
    Q_OBJECT
public:
    explicit ActivitySession(const QDBusConnection &bus=QDBusConnection::sessionBus(),QObject *parent=nullptr);
    QString currentActivity() const { return m_current; }
signals:
    // Emitted with the daemon's current activity after every check; selected
    // is true when this session had to leave limbo.
    void ready(const QString &activity,bool selected);
private slots:
    void currentActivityChanged(const QString &activity);
private:
    void ensure();
    void select();
    QDBusConnection m_bus;
    QDBusServiceWatcher *m_watcher=nullptr;
    QString m_current;
    bool m_pending=false;
};
