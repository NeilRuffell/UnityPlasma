#pragma once
// Generic KDE Plasma application-action providers for the Unity launcher
// quicklist. Each function is a port or direct reuse of the Plasma 6.7.5 code
// path named beside it; no application is special-cased anywhere.
//
//   canLaunchNewInstance  plasma-workspace libtaskmanager/tasktools.cpp
//                         canLauchNewInstance (not exported by libtaskmanager)
//   places                plasma-desktop applets/taskmanager/backend.cpp
//                         Backend::placesActions (KFilePlacesModel)
//   recentDocuments       Backend::recentDocumentActions (PlasmaActivities Stats)
//   openRecentDocument    Backend::handleRecentDocumentAction
//   forgetRecentDocuments Backend::handleRecentDocumentAction (forget branch)
//   parentPid             Backend::parentPid (same process cgroup only)
//
//   audioStreams          plasma-desktop applets/taskmanager/qml/PulseAudio.qml
//                         and Task.qml updateAudioStreams, over KF6PulseAudioQt
//
// MPRIS controls are not reimplemented: the launcher loads Plasma's own
// Mpris2Model (QML module org.kde.plasma.private.mpris, libkmpris), see
// LauncherMediaPlayers.qml. plasma-pa's QML module is not used for audio
// because it links libplasma; KF6PulseAudioQt is the KDE PulseAudio library
// without it.
#include <KService>
#include <QList>
#include <QObject>
#include <QVariantList>
#include <QString>
#include <QUrl>

namespace ApplicationActions {

// TaskManager::canLauchNewInstance for a resolved application service.
// Absent service, NoDisplay, SingleMainWindow, X-GNOME-SingleWindow, or a
// desktop action whose *identifier* already opens a new window ("new…window",
// case-insensitive, or "WindowNew") all hide the generic action.
bool canLaunchNewInstance(const KService::Ptr &service);

struct Place {
    QString title;
    QUrl url;
    bool groupStart=false;  // first row of a later KFilePlacesModel group
};
struct Places {
    QList<Place> rows;
    int more=0;             // Plasma "N more Places…" count (0 = none)
};
// Places of a service whose Categories contain FileManager; empty otherwise.
// showAll=false applies Plasma's truncation: more than 7 top-level entries
// (a later group counts as one, being a submenu in Plasma) are cut to 5.
Places places(const KService::Ptr &service,bool showAll);

struct Recent {
    QString title;
    QUrl url;
    QString mimeType;
};
struct Recents {
    enum Kind { Files, Downloads, Connections, Folders };
    QList<Recent> rows;     // at most 5, most recent first
    Kind kind=Files;
    QString agent;          // desktop file name without ".desktop"
};
// Resources the activity manager recorded for this application in the
// current activity, honouring the "what-to-remember" privacy setting. Empty
// until activityTracker() has loaded the activity manager's state.
Recents recentDocuments(const KService::Ptr &service);
// The process's persistent KActivities::Consumer (null without activity
// support). Create it once at start-up in the GUI thread; it emits
// currentActivityChanged(QString) and serviceStatusChanged(...). Plasma keeps
// one alive in plasmashell; without it a quicklist opened from the event loop
// resolves Activity::current() to a not-yet-loaded (null) activity.
QObject *activityTracker();
// Current activity once the tracker is loaded, else empty.
QString loadedCurrentActivity();
// Service that opens a recent document: the application itself if it handles
// the MIME type, otherwise the preferred handler; null if none.
KService::Ptr serviceForRecent(const KService::Ptr &service,const QString &mimeType);
void forgetRecentDocuments(const QString &agent);

QString recentTitle(Recents::Kind kind);
QString forgetTitle(Recents::Kind kind);

// Parent process of pid when both share a cgroup, else -1.
qint64 parentPid(qint64 pid);

// True when built with KF6PulseAudioQt; connects to the sound server once.
bool audioAvailable();
// Playback streams (non-virtual sink inputs) of a launcher group, matched per
// window as Plasma does: portal app id, then PID (or a same-cgroup child),
// then, for applications never matched by PID, the application name.
QList<QObject *> audioStreams(const QString &desktopId,const QString &appName,const QVariantList &pids);

}
