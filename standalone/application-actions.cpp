#include "application-actions.h"
#include <KApplicationTrader>
#include <KConfig>
#include <KConfigGroup>
#include <KFilePlacesModel>
#include <KServiceAction>
#include <QFile>
#include <QStandardPaths>
#include <memory>
#include <QSet>
#ifdef UNITYQT_HAVE_PULSEAUDIO_QT
#include <PulseAudioQt/Client>
#include <PulseAudioQt/Context>
#include <PulseAudioQt/SinkInput>
#endif
#ifdef UNITYQT_HAVE_ACTIVITY_STATS
#include <PlasmaActivities/Consumer>
#include <PlasmaActivities/Stats/Cleaning>
#include <PlasmaActivities/Stats/ResultSet>
#include <PlasmaActivities/Stats/Terms>
#endif

namespace ApplicationActions {

bool canLaunchNewInstance(const KService::Ptr &service)
{
    // tasktools.cpp canLauchNewInstance. Plasma returns true for an
    // application URL without a service; the Unity launcher only offers
    // application actions for a resolved desktop entry, so no service = no row.
    if (!service) return false;
    if (service->noDisplay()) return false;
    if (service->property<bool>(QStringLiteral("SingleMainWindow"))) return false;
    if (service->property<bool>(QStringLiteral("X-GNOME-SingleWindow"))) return false;
    // "Hide our own action if there's already a New Window action": decided on
    // the desktop action identifier, never on its translated label.
    for (const KServiceAction &action:service->actions()) {
        if (action.name().startsWith(u"new",Qt::CaseInsensitive) && action.name().endsWith(u"window",Qt::CaseInsensitive))
            return false;
        if (action.name()==QLatin1String("WindowNew")) return false;
    }
    return true;
}

Places places(const KService::Ptr &service,bool showAll)
{
    Places result;
    // "Since we can't have dynamic jump list actions, at least add the user's
    // Places for file managers." The predicate is the XDG category alone.
    if (!service || !service->categories().contains(QLatin1String("FileManager"))) return result;
    KFilePlacesModel model;
    // Plasma's top-level list: each place of the first group, then one
    // submenu per later group. Unity quicklists have no submenus, so a later
    // group is shown inline after a separator but still counts as one entry.
    QList<QList<Place>> entries;
    QString previousGroup;
    for (int i=0;i<model.rowCount();++i) {
        const QModelIndex index=model.index(i,0);
        if (model.isHidden(index)) continue;
        Place place;
        place.title=index.data(Qt::DisplayRole).toString();
        place.url=index.data(KFilePlacesModel::UrlRole).toUrl();
        const QString group=index.data(KFilePlacesModel::GroupRole).toString();
        if (previousGroup.isEmpty()) previousGroup=group;
        const bool submenu=previousGroup!=group || (!entries.isEmpty() && entries.last().first().groupStart);
        if (previousGroup!=group) {
            place.groupStart=true;
            previousGroup=group;
            entries.append({place});
        } else if (submenu) entries.last().append(place);
        else entries.append({place});
    }
    // "There is nothing more frustrating than having a More entry that ends
    // up showing just one or two additional entries."
    if (!showAll && entries.size()>7) {
        result.more=entries.size()-5;
        entries=entries.mid(0,5);
    }
    for (const auto &entry:std::as_const(entries)) {
        bool groupStart=entry.first().groupStart;
        for (auto place:entry) {
            if (!place.url.isValid() || place.title.isEmpty()) continue;
            place.groupStart=groupStart;
            groupStart=false;
            result.rows.append(place);
        }
    }
    return result;
}

#ifdef UNITYQT_HAVE_ACTIVITY_STATS
namespace KAStats=KActivities::Stats;
#endif

QObject *activityTracker()
{
#ifdef UNITYQT_HAVE_ACTIVITY_STATS
    // Root cause of the missing Recent Files (docs/application-actions.md):
    // plasma-activities-stats resolves Activity::current() through a shared
    // ActivitiesCache that lives only while some Consumer does. A ResultSet
    // built from the running event loop (every quicklist open) with no other
    // Consumer alive creates a fresh cache, which reports the null activity
    // until its asynchronous load finishes, so the query matched nothing.
    // One persistent Consumer, as plasmashell has, keeps the cache loaded and
    // follows CurrentActivityChanged by D-Bus signal; no polling.
    static KActivities::Consumer *consumer=new KActivities::Consumer;
    return consumer;
#else
    return nullptr;
#endif
}

QString loadedCurrentActivity()
{
#ifdef UNITYQT_HAVE_ACTIVITY_STATS
    auto *consumer=static_cast<KActivities::Consumer *>(activityTracker());
    if (consumer->serviceStatus()!=KActivities::Consumer::Running) return QString();
    const QString current=consumer->currentActivity();
    // Null id: offline default of the cache; empty: activity-manager limbo.
    return current==QLatin1String("00000000-0000-0000-0000-000000000000") ? QString() : current;
#else
    return QString();
#endif
}

Recents recentDocuments(const KService::Ptr &service)
{
    Recents result;
    if (!service) return result;
    // Backend::recentDocumentActions honours the activity manager's
    // "Which data to keep in activity history" setting (2 = NoApplications).
    const KConfig settings(QStringLiteral("kactivitymanagerd-pluginsrc"),KConfig::NoGlobals);
    if (settings.group(QStringLiteral("Plugin-org.kde.ActivityManager.Resources.Scoring"))
            .readEntry("what-to-remember",0)==2) return result;
    QString agent=service->storageId();
    if (agent.endsWith(QLatin1String(".desktop"))) agent.chop(8);
    // The agent is the desktop file *name*; a storage id with a sub-directory
    // prefix ("kde-foo.desktop") keeps it, exactly as Plasma's fileName().
    const QString entry=service->entryPath();
    if (!entry.isEmpty()) {
        agent=entry.section(u'/',-1);
        if (agent.endsWith(QLatin1String(".desktop"))) agent.chop(8);
    }
    result.agent=agent;
#ifdef UNITYQT_HAVE_ACTIVITY_STATS
    using namespace KAStats;
    using namespace KAStats::Terms;
    // Same query as Backend::recentDocumentActions; Activity::current() is
    // resolved by the loaded persistent tracker, never by a transient cache.
    const QString current=loadedCurrentActivity();
    if (current.isEmpty()) return result;
    const auto query=UsedResources|RecentlyUsedFirst|Agent(agent)|Type::any()|Activity(current);
    const KAStats::ResultSet results(query);
    bool allFolders=true,allDownloads=true,allRemoteWithoutFileName=true;
    const QString downloads=QStandardPaths::writableLocation(QStandardPaths::DownloadLocation);
    for (auto it=results.begin();result.rows.size()<5 && it!=results.end();++it) {
        const QUrl url=(*it).url();
        const QString mimeType=(*it).mimetype();
        if (!url.isValid()) continue;
        allFolders=allFolders && mimeType==QLatin1String("inode/directory");
        allDownloads=allDownloads && url.toLocalFile().startsWith(downloads);
        allRemoteWithoutFileName=allRemoteWithoutFileName && !url.isLocalFile() && url.fileName().isEmpty();
        Recent recent;
        recent.title=url.isLocalFile() && !url.fileName().isEmpty() ? url.fileName() : url.toDisplayString();
        recent.url=url;
        recent.mimeType=mimeType;
        result.rows.append(recent);
    }
    result.kind=allDownloads ? Recents::Downloads : allRemoteWithoutFileName ? Recents::Connections
        : allFolders ? Recents::Folders : Recents::Files;
#endif
    return result;
}

KService::Ptr serviceForRecent(const KService::Ptr &service,const QString &mimeType)
{
    // "prevents using a service file that does not support opening a mime
    // type for a file it created"
    if (!service) return {};
    if (!mimeType.isEmpty() && mimeType!=QLatin1String("application/octet-stream") && !service->hasMimeType(mimeType))
        return KApplicationTrader::preferredService(mimeType);
    return service;
}

void forgetRecentDocuments(const QString &agent)
{
    if (agent.isEmpty()) return;
#ifdef UNITYQT_HAVE_ACTIVITY_STATS
    using namespace KAStats;
    using namespace KAStats::Terms;
    KAStats::forgetResources(UsedResources|Agent(agent)|Type::any()|Activity::current());
#endif
}

QString recentTitle(Recents::Kind kind)
{
    switch (kind) {
    case Recents::Downloads: return QStringLiteral("Recent Downloads");
    case Recents::Connections: return QStringLiteral("Recent Connections");
    case Recents::Folders: return QStringLiteral("Recent Places");
    case Recents::Files: break;
    }
    return QStringLiteral("Recent Files");
}

QString forgetTitle(Recents::Kind kind)
{
    switch (kind) {
    case Recents::Downloads: return QStringLiteral("Forget Recent Downloads");
    case Recents::Connections: return QStringLiteral("Forget Recent Connections");
    case Recents::Folders: return QStringLiteral("Forget Recent Places");
    case Recents::Files: break;
    }
    return QStringLiteral("Forget Recent Files");
}

namespace {
qint64 statParent(qint64 pid)
{
    QFile stat(QStringLiteral("/proc/%1/stat").arg(pid));
    if (!stat.open(QIODevice::ReadOnly)) return -1;
    const QByteArray line=stat.readAll();
    // "pid (comm) state ppid ...": comm may contain spaces and parentheses.
    const int close=line.lastIndexOf(')');
    if (close<0) return -1;
    const auto fields=line.mid(close+2).split(' ');
    return fields.size()>1 ? fields.at(1).toLongLong() : -1;
}
QByteArray cgroup(qint64 pid)
{
    QFile file(QStringLiteral("/proc/%1/cgroup").arg(pid));
    return file.open(QIODevice::ReadOnly) ? file.readAll().trimmed() : QByteArray();
}
}

qint64 parentPid(qint64 pid)
{
    // Backend::parentPid via KSysGuard::Processes: the parent counts only when
    // it lives in the same (non-empty) cgroup, i.e. the same application scope.
    if (pid<=0) return -1;
    const qint64 parent=statParent(pid);
    if (parent<=0) return -1;
    const QByteArray own=cgroup(pid);
    return !own.isEmpty() && cgroup(parent)==own ? parent : -1;
}

bool audioAvailable()
{
#ifdef UNITYQT_HAVE_PULSEAUDIO_QT
    PulseAudioQt::Context::instance();
    return true;
#else
    return false;
#endif
}

QList<QObject *> audioStreams(const QString &desktopId,const QString &appName,const QVariantList &pids)
{
    QList<QObject *> result;
#ifdef UNITYQT_HAVE_PULSEAUDIO_QT
    // PulseAudio.qml registerPidMatch: application names that were ever
    // matched by PID never fall back to name matching again.
    static QSet<QString> pidMatches;
    struct Stream { PulseAudioQt::SinkInput *input; qint64 pid; QString appName,portalAppId; };
    QList<Stream> streams;
    for (auto *input:PulseAudioQt::Context::instance()->sinkInputs()) {
        if (!input || input->isVirtualStream()) continue;  // PulseObjectFilterModel VirtualStream=false
        const QVariantMap props=input->client() ? input->client()->properties() : QVariantMap();
        streams.append({input,props.value(QStringLiteral("application.process.id")).toLongLong(),
                        props.value(QStringLiteral("application.name")).toString(),
                        props.value(QStringLiteral("pipewire.access.portal.app_id")).toString()});
    }
    QString appId=desktopId;
    if (appId.endsWith(QLatin1String(".desktop"))) appId.chop(8);
    auto add=[&result](const QList<PulseAudioQt::SinkInput *> &found){
        for (auto *s:found) if (!result.contains(s)) result.append(s);
    };
    for (const auto &pidValue:pids) {
        const qint64 pid=pidValue.toLongLong();
        QList<PulseAudioQt::SinkInput *> found;
        // "Check appid first for app using portal".
        for (const auto &s:streams) if (!appId.isEmpty() && s.portalAppId==appId) found.append(s.input);
        if (found.isEmpty()) {
            // streamsForPid: skip portal streams (sandbox pid), then same-cgroup children.
            for (const auto &s:streams) if (pid>0 && s.pid==pid && s.portalAppId.isEmpty()) found.append(s.input);
            if (found.isEmpty() && pid>0)
                for (const auto &s:streams) if (s.pid>0 && parentPid(s.pid)==pid) found.append(s.input);
            if (!found.isEmpty()) pidMatches.insert(appName);
            else if (!pidMatches.contains(appName))
                for (const auto &s:streams) if (!appName.isEmpty() && s.appName==appName) found.append(s.input);
        }
        add(found);
    }
#else
    Q_UNUSED(desktopId) Q_UNUSED(appName) Q_UNUSED(pids)
#endif
    return result;
}

}
