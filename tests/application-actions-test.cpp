// Offscreen qualification of the generic Plasma application actions in Unity
// launcher quicklists (docs/application-actions.md).
//
// Every capability is tested present and absent with generic fixtures, and
// every row is activated and its effect observed, not only its appearance:
//   new-instance  TaskManager::canLauchNewInstance predicate (NoDisplay,
//                 SingleMainWindow, X-GNOME-SingleWindow, "new…window" and
//                 "WindowNew" action identifiers; labels are irrelevant) and
//                 the KIO launch it triggers (marker file).
//   places        FileManager category -> KFilePlacesModel rows; activation
//                 opens the place URL in the application (marker file).
//   activity      The daemon is started from a seeded state whose saved
//                 last-used activity is not one of its activities (its limbo
//                 state: empty CurrentActivity, nothing recorded or returned).
//                 The shell's ActivitySession must start it, leave limbo through
//                 SetCurrentActivity, repair the saved state and leave a valid
//                 current activity alone.
//   recent        Resources recorded by the real kactivitymanagerd on the
//                 private bus, the what-to-remember privacy setting, opening
//                 through KIO and "Forget".
//   media         Plasma's own Mpris2Model (libkmpris QML module) with a
//                 generic MPRIS player on the private bus: PID and
//                 DesktopEntry matching, live Play/Pause relabel, method calls
//                 received by the player, Restore and Quit for a windowless
//                 player, suppression for two or more windows.
//   audio         Plasma's stream matching over KF6PulseAudioQt on a private
//                 PulseAudio server: a playback stream matched by PID and by a
//                 same-cgroup child PID, Mute toggled and confirmed by the server.
//                 Skipped (SKIP line) when STREAM_PID is 0.
//   regressions   Existing rows (exporter, desktop actions, identity, windows,
//                 Lock/Unlock, Quit) keep order; exactly one Quit.
// Usage: application-actions-test UI_DIR OUT_DIR MARKER STREAM_PID
#include <QApplication>
#include <QDBusAbstractAdaptor>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QDBusObjectPath>
#include <QDBusReply>
#include <QSignalSpy>
#include <QDir>
#include <QEventLoop>
#include <QTimer>
#include <QElapsedTimer>
#include <QFile>
#include <QProcess>
#include <QSet>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QStandardPaths>
#include <QTest>
#include <KConfig>
#include <KConfigGroup>
#include <PlasmaActivities/ResourceInstance>
#include <algorithm>
#include <cstdio>
#include <functional>
#include "activity-session.h"
#include "application-actions.h"
#include "application-catalog.h"
#include "launcher-popups.h"
#include "unity-popup.h"

using UnityPopup::Item;

namespace {
int failures=0;
void check(bool ok,const char *name,const QString &detail=QString())
{
    std::printf("%s %s %s\n",ok?"PASS":"FAIL",name,qPrintable(detail));
    std::fflush(stdout);
    if (!ok) ++failures;
}
bool waitFor(const std::function<bool()> &condition,int ms=5000)
{
    QElapsedTimer t; t.start();
    while (!condition() && t.elapsed()<ms) QTest::qWait(25);
    return condition();
}
QString keys(const QList<Item> &items)
{
    QStringList out;
    for (const auto &i:items) out.append(i.kind==Item::Separator ? QStringLiteral("-") : i.key);
    return out.join(' ');
}
int indexOfKey(const QList<Item> &items,const QString &key)
{
    for (int i=0;i<items.size();++i) if (items[i].key==key) return i;
    return -1;
}
Item itemFor(const QList<Item> &items,const QString &key)
{
    const int i=indexOfKey(items,key);
    return i>=0 ? items[i] : Item();
}
QString markerText(const QString &marker)
{
    QFile f(marker);
    return f.open(QIODevice::ReadOnly) ? QString::fromUtf8(f.readAll()).trimmed() : QString();
}
QVariantMap app(const QString &id,const QString &name,bool running,const QVariantList &windows={})
{
    return {{"name",name},{"desktopId",id},{"pinned",true},{"running",running},{"windows",windows}};
}
QVariantMap window(int key,const QString &caption,qint64 pid)
{
    return {{"key",key},{"caption",caption},{"active",false},{"pid",pid}};
}
const QString A=QStringLiteral("org.unityqt.actionsmulti.desktop");
const QString SINGLE=QStringLiteral("org.unityqt.actionssingle.desktop");
const QString GNOME=QStringLiteral("org.unityqt.actionsgnomesingle.desktop");
const QString NEWWIN=QStringLiteral("org.unityqt.actionsnewwindow.desktop");
const QString WINDOWNEW=QStringLiteral("org.unityqt.actionswindownew.desktop");
const QString LABEL=QStringLiteral("org.unityqt.actionslabel.desktop");
const QString FILES=QStringLiteral("org.unityqt.actionsfiles.desktop");
const QString PLAYER=QStringLiteral("org.unityqt.actionsplayer.desktop");
const QString AUDIO=QStringLiteral("org.unityqt.actionsaudio.desktop");
}

// --- generic MPRIS player on a second bus connection ------------------------
class MprisRoot : public QDBusAbstractAdaptor {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface","org.mpris.MediaPlayer2")
    Q_PROPERTY(bool CanQuit READ yes)
    Q_PROPERTY(bool CanRaise READ yes)
    Q_PROPERTY(bool HasTrackList READ no)
    Q_PROPERTY(QString Identity READ identity)
    Q_PROPERTY(QString DesktopEntry READ desktopEntry)
    Q_PROPERTY(QStringList SupportedUriSchemes READ none)
    Q_PROPERTY(QStringList SupportedMimeTypes READ none)
public:
    explicit MprisRoot(QObject *parent) : QDBusAbstractAdaptor(parent) {}
    bool yes() const {return true;}
    bool no() const {return false;}
    QString identity() const {return QStringLiteral("Player Fixture");}
    QString desktopEntry() const {return QStringLiteral("org.unityqt.actionsplayer");}
    QStringList none() const {return {};}
    QStringList calls;
public slots:
    void Quit() {calls<<"Quit";}
    void Raise() {calls<<"Raise";}
};
class MprisPlayer : public QDBusAbstractAdaptor {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface","org.mpris.MediaPlayer2.Player")
    Q_PROPERTY(QString PlaybackStatus READ status)
    Q_PROPERTY(bool CanControl READ yes)
    Q_PROPERTY(bool CanPlay READ yes)
    Q_PROPERTY(bool CanPause READ yes)
    Q_PROPERTY(bool CanGoNext READ yes)
    Q_PROPERTY(bool CanGoPrevious READ no)
    Q_PROPERTY(bool CanSeek READ no)
    Q_PROPERTY(bool CanStop READ yes)
    Q_PROPERTY(QVariantMap Metadata READ metadata)
    Q_PROPERTY(double Volume READ volume)
    Q_PROPERTY(qlonglong Position READ position)
    Q_PROPERTY(double Rate READ rate)
    Q_PROPERTY(double MinimumRate READ rate)
    Q_PROPERTY(double MaximumRate READ rate)
public:
    MprisPlayer(QObject *parent,QDBusConnection bus) : QDBusAbstractAdaptor(parent),m_bus(bus) {}
    QString status() const {return m_status;}
    bool yes() const {return true;}
    bool no() const {return false;}
    QVariantMap metadata() const {return {{"mpris:trackid",QVariant::fromValue(QDBusObjectPath("/org/unityqt/track/1"))},{"xesam:title",QStringLiteral("Fixture Track")}};}
    double volume() const {return 1;}
    qlonglong position() const {return 0;}
    double rate() const {return 1;}
    QStringList calls;
    void setStatus(const QString &status)
    {
        m_status=status;
        auto msg=QDBusMessage::createSignal("/org/mpris/MediaPlayer2","org.freedesktop.DBus.Properties","PropertiesChanged");
        msg<<QStringLiteral("org.mpris.MediaPlayer2.Player")<<QVariantMap{{"PlaybackStatus",status}}<<QStringList();
        m_bus.send(msg);
    }
public slots:
    void Play() {calls<<"Play";setStatus("Playing");}
    void Pause() {calls<<"Pause";setStatus("Paused");}
    void PlayPause() {calls<<"PlayPause";}
    void Stop() {calls<<"Stop";setStatus("Stopped");}
    void Next() {calls<<"Next";}
    void Previous() {calls<<"Previous";}
    void Seek(qlonglong) {}
    void SetPosition(const QDBusObjectPath &,qlonglong) {}
    void OpenUri(const QString &) {}
private:
    QDBusConnection m_bus;
    QString m_status=QStringLiteral("Stopped");
};

QObject *loadModel(QQmlEngine &engine,const QString &file,const char *name)
{
    QQmlComponent component(&engine,QUrl::fromLocalFile(file));
    QObject *object=component.create();
    check(object!=nullptr,name,component.errorString().trimmed());
    return object;
}

void newInstance(ApplicationCatalog &catalog,LauncherPopupHost &host,const QString &marker)
{
    using ApplicationActions::canLaunchNewInstance;
    check(canLaunchNewInstance(catalog.service(A)),"new-instance-present-multiwindow");
    check(!canLaunchNewInstance(catalog.service(SINGLE)),"new-instance-absent-SingleMainWindow");
    check(!canLaunchNewInstance(catalog.service(GNOME)),"new-instance-absent-X-GNOME-SingleWindow");
    check(!canLaunchNewInstance(catalog.service(NEWWIN)),"new-instance-absent-new-window-action-id","label is not English");
    check(!canLaunchNewInstance(catalog.service(WINDOWNEW)),"new-instance-absent-WindowNew-action-id");
    check(canLaunchNewInstance(catalog.service(LABEL)),"new-instance-present-despite-new-window-label","decided by identifier, never label");
    check(!canLaunchNewInstance(KService::Ptr()),"new-instance-absent-unresolved");
    check(!catalog.service(QStringLiteral("org.unityqt.actionshidden.desktop")),"new-instance-absent-NoDisplay","NoDisplay services are not in the catalog");

    // Launcher (not running) items never offer it: CanLaunchNewInstance is a window role.
    host.openQuicklist("pin:"+A,app(A,"Multi Fixture",false),57,200);
    check(indexOfKey(host.quicklist()->items(),"new-instance")<0,"new-instance-absent-not-running",keys(host.quicklist()->items()));
    host.closeQuicklist();
    host.openQuicklist("app:multi",app(A,"Multi Fixture",true,{window(1,"Multi one",1)}),57,200);
    auto items=host.quicklist()->items();
    check(itemFor(items,"new-instance").text=="Open New Window","new-instance-row",keys(items));
    QFile::remove(marker);
    check(host.quicklist()->activateIndex(indexOfKey(items,"new-instance")),"new-instance-activate");
    check(waitFor([&]{return markerText(marker)=="multi";},8000),"new-instance-launched-through-kio",markerText(marker));
    host.openQuicklist("app:single",app(SINGLE,"Single Fixture",true,{window(2,"Single",1)}),57,200);
    check(indexOfKey(host.quicklist()->items(),"new-instance")<0,"new-instance-absent-in-quicklist",keys(host.quicklist()->items()));
    host.closeQuicklist();
    host.openQuicklist("app:newwin",app(NEWWIN,"New Window Fixture",true,{window(3,"NW",1)}),57,200);
    items=host.quicklist()->items();
    check(keys(items).startsWith("action:NewWindow -") && indexOfKey(items,"new-instance")<0,"new-instance-no-duplicate-of-desktop-action",keys(items));
    host.closeQuicklist();
}

void places(ApplicationCatalog &catalog,LauncherPopupHost &host,const QString &marker)
{
    const auto present=ApplicationActions::places(catalog.service(FILES),false);
    QStringList titles;
    for (const auto &p:present.rows) titles<<p.title+"="+p.url.toString();
    check(!present.rows.isEmpty() && present.rows.first().url==QUrl::fromLocalFile(QDir::homePath()),"places-present-filemanager",titles.join(", "));
    check(ApplicationActions::places(catalog.service(A),false).rows.isEmpty(),"places-absent-not-filemanager");
    host.openQuicklist("app:files",app(FILES,"Files Fixture",true,{window(4,"Files",1)}),57,200);
    auto items=host.quicklist()->items();
    check(indexOfKey(items,"heading:places")>indexOfKey(items,"new-instance") && indexOfKey(items,"place:0")>0
          && indexOfKey(items,"recent:forget")<0 && indexOfKey(items,"app")>indexOfKey(items,"place:0"),"places-quicklist-order",keys(items));
    check(!itemFor(items,"heading:places").enabled,"places-heading-not-selectable");
    QFile::remove(marker);
    check(host.quicklist()->activateIndex(indexOfKey(items,"place:0")),"places-activate");
    check(waitFor([&]{return markerText(marker)=="files "+QDir::homePath();},8000),"places-opened-in-application",markerText(marker));
}

QString daemonCurrent()
{
    const QDBusReply<QString> r=QDBusConnection::sessionBus().call(QDBusMessage::createMethodCall(
        "org.kde.ActivityManager","/ActivityManager/Activities","org.kde.ActivityManager.Activities","CurrentActivity"));
    return r.isValid() ? r.value() : QStringLiteral("<error>");
}

void activity(ApplicationCatalog &catalog,const QString &out)
{
    // Seeded by the runner: one activity (generated id, passed as
    // UNITYQT_FIXTURE_ACTIVITY) and a stale saved last-used id.
    const QString seeded=qEnvironmentVariable("UNITYQT_FIXTURE_ACTIVITY");
    const bool started=waitFor([&]{return daemonCurrent()!="<error>";},10000);
    check(started && daemonCurrent().isEmpty(),"activity-limbo-reproduced","current='"+daemonCurrent()+"'");
    // In limbo the statistics plugin records nothing and Activity::current()
    // matches nothing: the physical defect.
    const QString doc=QDir(out).filePath("limbo.txt");
    {QFile f(doc); if (f.open(QIODevice::WriteOnly)) f.write("limbo\n");}
    KActivities::ResourceInstance::notifyAccessed(QUrl::fromLocalFile(doc),QStringLiteral("org.unityqt.actionsmulti"));
    QTest::qWait(1500);
    check(ApplicationActions::recentDocuments(catalog.service(A)).rows.isEmpty(),"activity-limbo-hides-recent-files");

    ActivitySession session;
    QSignalSpy ready(&session,&ActivitySession::ready);
    check(ready.wait(10000) || !ready.isEmpty(),"activity-session-ready");
    const auto args=ready.isEmpty() ? QList<QVariant>() : ready.first();
    check(args.value(0).toString()==seeded && args.value(1).toBool(),"activity-session-left-limbo",args.value(0).toString());
    check(waitFor([&]{return daemonCurrent()==seeded;}),"activity-daemon-current-is-listed-activity",daemonCurrent());
    const QString state=QDir(QStandardPaths::writableLocation(QStandardPaths::GenericStateLocation)).filePath("kactivitymanagerdstaterc");
    check(waitFor([&]{QFile f(state); return f.open(QIODevice::ReadOnly) && f.readAll().contains(("currentActivity="+seeded).toUtf8());},5000),
          "activity-saved-state-repaired");
    ActivitySession second;
    QSignalSpy again(&second,&ActivitySession::ready);
    check((again.wait(5000) || !again.isEmpty()) && again.first().value(0).toString()==seeded && !again.first().value(1).toBool(),
          "activity-valid-current-left-alone");
}

// Runs fn from inside a running event loop, as every quicklist opens in the
// shell (QThread::loopLevel() > 0). The checks above run from main() before
// exec(), where plasma-activities-stats resolves Activity::current() with a
// blocking D-Bus call; inside a loop it uses its cached Consumer instead.
template<typename F> void insideEventLoop(F fn)
{
    QEventLoop loop;
    QTimer::singleShot(0,&loop,[&]{fn(); loop.quit();});
    loop.exec();
}

void existingHistory(ApplicationCatalog &catalog,LauncherPopupHost &host,const QString &out)
{
    // History written beforehand by another client process through the
    // activity manager (as an editor records an opened file), then read by
    // this process, which never recorded it.
    const QString doc=QDir(out).filePath("existing-history.txt");
    {QFile f(doc); if (f.open(QIODevice::WriteOnly)) f.write("existing\n");}
    // UNITYQT_SELF: this binary behind the runner's loader, when one is needed.
    const QString self=qEnvironmentVariable("UNITYQT_SELF",QCoreApplication::applicationFilePath());
    const int code=QProcess::execute(QStringLiteral("/bin/sh"),{QStringLiteral("-c"),self+QStringLiteral(" \"$@\""),QStringLiteral("sh"),
        QStringLiteral("--record"),QUrl::fromLocalFile(doc).toString(),QStringLiteral("org.unityqt.actionsmulti")});
    check(code==0,"history-recorded-by-other-process",QString::number(code));
    ApplicationActions::Recents direct;
    check(waitFor([&]{direct=ApplicationActions::recentDocuments(catalog.service(A));return !direct.rows.isEmpty();},10000),
          "history-visible-outside-event-loop");
    ApplicationActions::Recents looped;
    insideEventLoop([&]{looped=ApplicationActions::recentDocuments(catalog.service(A));});
    check(!looped.rows.isEmpty() && looped.rows.value(0).url==QUrl::fromLocalFile(doc),"history-visible-inside-event-loop",
          looped.rows.isEmpty() ? QStringLiteral("no rows") : looped.rows.value(0).url.toString());
    QStringList popup;
    insideEventLoop([&]{
        host.openQuicklist("app:multi",app(A,"Multi Fixture",true,{window(1,"Multi one",1)}),57,200);
        popup=QStringList(keys(host.quicklist()->items()).split(' '));
    });
    check(popup.contains("heading:recent") && popup.contains("recent:0"),"history-quicklist-inside-event-loop",popup.join(' '));
    host.closeQuicklist();
    ApplicationActions::forgetRecentDocuments(direct.agent);
    check(waitFor([&]{return ApplicationActions::recentDocuments(catalog.service(A)).rows.isEmpty();},8000),"history-forgotten");
}

void recents(ApplicationCatalog &catalog,LauncherPopupHost &host,const QString &out,const QString &marker)
{
    // Record two resources for the generic agent through the real daemon.
    const QString doc=QDir(out).filePath("recent-one.txt"),doc2=QDir(out).filePath("recent-two.txt");
    for (const auto &f:{doc,doc2}) {QFile file(f); if (file.open(QIODevice::WriteOnly)) file.write("fixture\n");}
    KActivities::ResourceInstance::notifyAccessed(QUrl::fromLocalFile(doc),QStringLiteral("org.unityqt.actionsmulti"));
    QTest::qWait(1100);
    KActivities::ResourceInstance::notifyAccessed(QUrl::fromLocalFile(doc2),QStringLiteral("org.unityqt.actionsmulti"));
    ApplicationActions::Recents r;
    const bool recorded=waitFor([&]{r=ApplicationActions::recentDocuments(catalog.service(A));return r.rows.size()==2;},15000);
    QStringList rows;
    for (const auto &x:r.rows) rows<<x.title+"("+x.mimeType+")";
    check(recorded && r.agent=="org.unityqt.actionsmulti" && QSet<QString>{r.rows.value(0).title,r.rows.value(1).title}==QSet<QString>{"recent-one.txt","recent-two.txt"},
          "recent-present-recorded-by-activity-manager",rows.join(", "));
    check(ApplicationActions::recentTitle(r.kind)=="Recent Files","recent-heading-files");
    const auto handler=ApplicationActions::serviceForRecent(catalog.service(A),r.rows.value(0).mimeType);
    check(handler && handler->storageId()==A,"recent-handler-is-application",r.rows.value(0).mimeType);
    check(ApplicationActions::recentDocuments(catalog.service(SINGLE)).rows.isEmpty(),"recent-absent-other-agent");
    // Privacy setting: "Which data to keep in activity history: none".
    {
        KConfig cfg(QStringLiteral("kactivitymanagerd-pluginsrc"),KConfig::NoGlobals);
        cfg.group(QStringLiteral("Plugin-org.kde.ActivityManager.Resources.Scoring")).writeEntry("what-to-remember",2);
        cfg.sync();
        check(ApplicationActions::recentDocuments(catalog.service(A)).rows.isEmpty(),"recent-absent-what-to-remember-none");
        cfg.group(QStringLiteral("Plugin-org.kde.ActivityManager.Resources.Scoring")).deleteEntry("what-to-remember");
        cfg.sync();
    }
    host.openQuicklist("app:multi",app(A,"Multi Fixture",true,{window(1,"Multi one",1)}),57,200);
    auto items=host.quicklist()->items();
    // Rows follow the activity manager's RecentlyUsedFirst order.
    check(itemFor(items,"heading:recent").text=="Recent Files" && itemFor(items,"recent:0").text==r.rows.value(0).title
          && itemFor(items,"recent:1").text==r.rows.value(1).title
          && itemFor(items,"recent:forget").text=="Forget Recent Files","recent-quicklist-rows",keys(items));
    QFile::remove(marker);
    const QString first=r.rows.value(0).url.toLocalFile();
    check(host.quicklist()->activateIndex(indexOfKey(items,"recent:0")),"recent-activate");
    check(waitFor([&]{return markerText(marker)=="multi "+first;},8000),"recent-opened-in-application",markerText(marker));
    host.openQuicklist("app:multi",app(A,"Multi Fixture",true,{window(1,"Multi one",1)}),57,200);
    items=host.quicklist()->items();
    check(host.quicklist()->activateIndex(indexOfKey(items,"recent:forget")),"recent-forget-activate");
    check(waitFor([&]{return ApplicationActions::recentDocuments(catalog.service(A)).rows.isEmpty();},8000),"recent-forgotten");
    host.openQuicklist("app:multi",app(A,"Multi Fixture",true,{window(1,"Multi one",1)}),57,200);
    check(indexOfKey(host.quicklist()->items(),"heading:recent")<0,"recent-absent-after-forget",keys(host.quicklist()->items()));
    host.closeQuicklist();
}

void media(LauncherPopupHost &host,QObject *players,MprisRoot *root,MprisPlayer *player)
{
    const bool found=waitFor([&]{
        QVariant p; QMetaObject::invokeMethod(players,"playerFor",Q_RETURN_ARG(QVariant,p),Q_ARG(QVariant,PLAYER),Q_ARG(QVariant,0u));
        return p.value<QObject *>()!=nullptr && p.value<QObject *>()->property("canControl").toBool();
    },10000);
    check(found,"media-player-discovered-by-plasma-model");
    // Windowless (launcher) item: DesktopEntry fallback, Restore and Quit.
    host.openQuicklist("pin:"+PLAYER,app(PLAYER,"Player Fixture",false),57,200);
    auto items=host.quicklist()->items();
    check(keys(items).startsWith("media:previous media:playpause media:next media:stop media:raise - app - pin media:quit"),"media-launcher-rows",keys(items));
    check(!itemFor(items,"media:previous").enabled && itemFor(items,"media:playpause").text=="Play","media-capabilities-and-state");
    check(host.quicklist()->activateIndex(indexOfKey(items,"media:playpause")),"media-play-activate");
    check(waitFor([&]{return player->calls.contains("Play");}),"media-play-received-by-player",player->calls.join(","));
    host.openQuicklist("pin:"+PLAYER,app(PLAYER,"Player Fixture",false),57,200);
    check(waitFor([&]{return itemFor(host.quicklist()->items(),"media:playpause").text=="Pause";}),"media-state-playing-label");
    player->setStatus("Paused");
    check(waitFor([&]{return itemFor(host.quicklist()->items(),"media:playpause").text=="Play";}),"media-live-update-while-open");
    items=host.quicklist()->items();
    check(host.quicklist()->activateIndex(indexOfKey(items,"media:next")),"media-next-activate");
    check(waitFor([&]{return player->calls.contains("Next");}),"media-next-received-by-player");
    host.openQuicklist("pin:"+PLAYER,app(PLAYER,"Player Fixture",false),57,200);
    check(host.quicklist()->activateIndex(indexOfKey(host.quicklist()->items(),"media:raise")),"media-raise-activate");
    check(waitFor([&]{return root->calls.contains("Raise");}),"media-raise-received-by-player");
    host.openQuicklist("pin:"+PLAYER,app(PLAYER,"Player Fixture",false),57,200);
    check(host.quicklist()->activateIndex(indexOfKey(host.quicklist()->items(),"media:quit")),"media-quit-activate");
    check(waitFor([&]{return root->calls.contains("Quit");}),"media-quit-received-by-player");
    // Running with one window, matched by PID (the player's own process).
    host.openQuicklist("app:player",app(PLAYER,"Player Fixture",true,{window(5,"Player",QCoreApplication::applicationPid())}),57,200);
    items=host.quicklist()->items();
    check(indexOfKey(items,"media:stop")>=0 && indexOfKey(items,"media:raise")<0 && indexOfKey(items,"media:quit")<0
          && std::count_if(items.cbegin(),items.cend(),[](const Item &i){return i.text=="Quit";})==1,"media-running-one-quit-no-restore",keys(items));
    check(host.quicklist()->activateIndex(indexOfKey(items,"media:stop")),"media-stop-activate");
    check(waitFor([&]{return player->calls.contains("Stop");}),"media-stop-received-by-player");
    // Plasma hides media controls for two or more windows.
    host.openQuicklist("app:player",app(PLAYER,"Player Fixture",true,{window(5,"Player",QCoreApplication::applicationPid()),window(6,"Player 2",QCoreApplication::applicationPid())}),57,200);
    check(indexOfKey(host.quicklist()->items(),"media:playpause")<0,"media-absent-two-windows",keys(host.quicklist()->items()));
    host.openQuicklist("pin:"+A,app(A,"Multi Fixture",false),57,200);
    check(indexOfKey(host.quicklist()->items(),"media:playpause")<0,"media-absent-no-player",keys(host.quicklist()->items()));
    host.closeQuicklist();
}

bool sinkInputMuted(qint64 pid)
{
    // Independent server query: pactl, through the runner's loader (UNITYQT_PACTL).
    QProcess p;
    p.setProcessChannelMode(QProcess::MergedChannels);
    p.start(QStringLiteral("/bin/sh"),{"-c",qEnvironmentVariable("UNITYQT_PACTL","pactl")+QStringLiteral(" list sink-inputs")});
    p.waitForFinished(5000);
    const QString out=QString::fromUtf8(p.readAllStandardOutput());
    const int at=out.indexOf(QStringLiteral("application.process.id = \"%1\"").arg(pid));
    if (at<0) return false;
    const int mute=out.lastIndexOf(QStringLiteral("Mute: "),at);
    return mute>=0 && out.mid(mute+6,3)==QStringLiteral("yes");
}

void audio(LauncherPopupHost &host,qint64 streamPid)
{
    const bool found=waitFor([&]{
        return ApplicationActions::audioStreams(AUDIO,QStringLiteral("Audio Fixture"),{streamPid}).size()==1;
    },10000);
    check(found,"audio-stream-matched-by-pid");
    const qint64 parent=ApplicationActions::parentPid(streamPid);
    check(parent>0 && ApplicationActions::audioStreams(AUDIO,QStringLiteral("Unrelated Name"),{parent}).size()==1,
          "audio-stream-matched-by-same-cgroup-parent",QString::number(parent));
    check(ApplicationActions::audioStreams(A,QStringLiteral("Multi Fixture"),{qint64(1)}).isEmpty(),"audio-no-stream-for-other-pid");
    host.openQuicklist("app:audio",app(AUDIO,"Audio Fixture",true,{window(7,"Audio",streamPid)}),57,200);
    auto items=host.quicklist()->items();
    const Item mute=itemFor(items,"audio:mute");
    check(mute.kind==Item::Check && !mute.active && mute.text=="Mute","audio-mute-row-unchecked",keys(items));
    check(host.quicklist()->activateIndex(indexOfKey(items,"audio:mute")),"audio-mute-activate");
    check(waitFor([&]{return sinkInputMuted(streamPid);}),"audio-muted-on-server");
    host.openQuicklist("app:audio",app(AUDIO,"Audio Fixture",true,{window(7,"Audio",streamPid)}),57,200);
    check(waitFor([&]{return itemFor(host.quicklist()->items(),"audio:mute").active;}),"audio-mute-row-checked");
    check(host.quicklist()->activateIndex(indexOfKey(host.quicklist()->items(),"audio:mute")),"audio-unmute-activate");
    check(waitFor([&]{return !sinkInputMuted(streamPid);}),"audio-unmuted-on-server");
    host.openQuicklist("app:multi",app(A,"Multi Fixture",true,{window(1,"Multi",1)}),57,200);
    check(indexOfKey(host.quicklist()->items(),"audio:mute")<0,"audio-absent-no-stream",keys(host.quicklist()->items()));
    host.openQuicklist("pin:"+AUDIO,app(AUDIO,"Audio Fixture",false),57,200);
    check(indexOfKey(host.quicklist()->items(),"audio:mute")<0,"audio-absent-not-running");
    host.closeQuicklist();
}

void contentRegressions()
{
    // Existing GetMenus order is preserved around the new groups.
    QuicklistInput input;
    input.name="App"; input.desktopId="x.desktop"; input.running=true; input.pinned=true;
    input.remoteRows={QVariantMap{{"id",1},{"label","Remote"},{"visible",true},{"enabled",true}},
                      QVariantMap{{"id",2},{"label","Quit"},{"visible",true},{"enabled",true},{"quit",true}}};
    input.desktopActions={QVariantMap{{"name","act"},{"text","Act"}}};
    input.windows={window(1,"One",0),window(2,"Two",0)};
    input.newInstance=true;
    input.recents={QVariantMap{{"title","doc.txt"}}}; input.recentTitle="Recent Files"; input.forgetTitle="Forget Recent Files";
    input.media={{"canControl",true},{"canQuit",true}};
    input.audio=1;
    const auto items=buildQuicklist(input);
    check(keys(items)=="remote:1 action:act new-instance - heading:recent recent:0 - recent:forget - audio:mute - app - window:1 window:2 - pin remote:2",
          "content-order-with-all-groups",keys(items));
    QuicklistInput bare;
    bare.name="App"; bare.desktopId="x.desktop";
    check(keys(buildQuicklist(bare))=="app - pin","content-absent-capabilities-unchanged",keys(buildQuicklist(bare)));
}

int main(int argc,char **argv)
{
    if (argc==4 && QByteArray(argv[1])=="--record") {
        // Separate client process: record one resource and exit.
        QCoreApplication record(argc,argv);
        KActivities::ResourceInstance::notifyAccessed(QUrl(QString::fromLocal8Bit(argv[2])),QString::fromLocal8Bit(argv[3]));
        QTimer::singleShot(1500,&record,&QCoreApplication::quit);
        return record.exec();
    }
    QApplication app(argc,argv);
    const auto args=app.arguments();
    if (args.size()!=5) {std::fprintf(stderr,"usage: application-actions-test UI_DIR OUT_DIR MARKER STREAM_PID\n");return 2;}
    const QString ui=args.at(1),out=args.at(2),marker=args.at(3);
    const qint64 streamPid=args.at(4).toLongLong();
    QDir().mkpath(out);
    contentRegressions();
    QWindow surface;
    surface.setGeometry(0,0,64,744);
    surface.show();
    ApplicationCatalog catalog(nullptr,true);
    LauncherPopupHost host(&surface,&catalog,nullptr);
    newInstance(catalog,host,marker);
    places(catalog,host,marker);
    activity(catalog,out);
    existingHistory(catalog,host,out);
    recents(catalog,host,out,marker);

    // Absent service models: no media or audio rows, nothing else changes.
    host.openQuicklist("pin:"+PLAYER,::app(PLAYER,"Player Fixture",false),57,200);
    check(keys(host.quicklist()->items())=="app - pin","models-absent-no-rows",keys(host.quicklist()->items()));
    host.closeQuicklist();

    QDBusConnection playerBus=QDBusConnection::connectToBus(QDBusConnection::SessionBus,"mpris-fixture");
    QObject playerObject;
    auto *root=new MprisRoot(&playerObject);
    auto *player=new MprisPlayer(&playerObject,playerBus);
    playerBus.registerObject("/org/mpris/MediaPlayer2",&playerObject,QDBusConnection::ExportAdaptors);
    check(playerBus.registerService("org.mpris.MediaPlayer2.unityqtfixture"),"mpris-fixture-registered");

    QQmlEngine engine;
    QObject *players=loadModel(engine,ui+"/LauncherMediaPlayers.qml","media-model-loaded");
    check(ApplicationActions::audioAvailable(),"audio-library-built-in");
    host.setProperty("mediaPlayers",QVariant::fromValue(players));
    if (players) media(host,players,root,player);
    // STREAM_PID 0: no private sound server on this machine (host fixture
    // without the pulseaudio daemon); the physical procedure covers Mute.
    if (streamPid>0) audio(host,streamPid);
    else std::printf("SKIP audio no private sound server\n");
    std::printf("RESULT %s failures=%d\n",failures?"FAIL":"PASS",failures);
    return failures?1:0;
}

#include "application-actions-test.moc"
