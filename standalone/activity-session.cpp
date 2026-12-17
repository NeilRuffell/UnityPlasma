#include "activity-session.h"
#include <QDBusConnectionInterface>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusServiceWatcher>
#include <QDebug>
#include <QJsonDocument>
#include <QJsonObject>

namespace {
const QString service=QStringLiteral("org.kde.ActivityManager");
const QString path=QStringLiteral("/ActivityManager/Activities");
const QString interface=QStringLiteral("org.kde.ActivityManager.Activities");
void log(const char *tag,const QJsonObject &o)
{
    qInfo().noquote()<<tag<<QJsonDocument(o).toJson(QJsonDocument::Compact);
}
}

ActivitySession::ActivitySession(const QDBusConnection &bus,QObject *parent)
    : QObject(parent),m_bus(bus)
{
    m_bus.connect(service,path,interface,QStringLiteral("CurrentActivityChanged"),this,SLOT(currentActivityChanged(QString)));
    // A restarted daemon reloads its saved state and can be in limbo again.
    m_watcher=new QDBusServiceWatcher(service,m_bus,QDBusServiceWatcher::WatchForRegistration,this);
    connect(m_watcher,&QDBusServiceWatcher::serviceRegistered,this,&ActivitySession::ensure);
    ensure();
}

void ActivitySession::currentActivityChanged(const QString &activity)
{
    m_current=activity;
    // "If the activity is empty, this means we are entering a limbo state."
    if (activity.isEmpty()) ensure();
}

void ActivitySession::ensure()
{
    if (m_pending) return;
    m_pending=true;
    // The call itself D-Bus-activates the daemon when it is not running yet.
    auto *call=new QDBusPendingCallWatcher(m_bus.asyncCall(QDBusMessage::createMethodCall(service,path,interface,QStringLiteral("CurrentActivity"))),this);
    connect(call,&QDBusPendingCallWatcher::finished,this,[this](QDBusPendingCallWatcher *w){
        w->deleteLater();
        const QDBusPendingReply<QString> reply=*w;
        if (reply.isError()) {
            m_pending=false;
            log("UNITYQT_ACTIVITY_UNAVAILABLE",{{"error",reply.error().name()}});
            return;
        }
        m_current=reply.value();
        if (!m_current.isEmpty()) {
            m_pending=false;
            log("UNITYQT_ACTIVITY_CURRENT",{{"activity",m_current},{"selected",false}});
            emit ready(m_current,false);
            return;
        }
        select();
    });
}

void ActivitySession::select()
{
    auto *call=new QDBusPendingCallWatcher(m_bus.asyncCall(QDBusMessage::createMethodCall(service,path,interface,QStringLiteral("ListActivities"))),this);
    connect(call,&QDBusPendingCallWatcher::finished,this,[this](QDBusPendingCallWatcher *w){
        w->deleteLater();
        const QDBusPendingReply<QStringList> reply=*w;
        if (reply.isError() || reply.value().isEmpty()) {
            // No activities: the daemon's first start adds its default one and
            // makes it current by itself (CurrentActivityChanged follows).
            m_pending=false;
            log("UNITYQT_ACTIVITY_LIMBO",{{"activities",reply.isError() ? -1 : 0}});
            return;
        }
        const QString chosen=reply.value().first();
        auto msg=QDBusMessage::createMethodCall(service,path,interface,QStringLiteral("SetCurrentActivity"));
        msg<<chosen;
        auto *set=new QDBusPendingCallWatcher(m_bus.asyncCall(msg),this);
        const int count=reply.value().size();
        connect(set,&QDBusPendingCallWatcher::finished,this,[this,chosen,count](QDBusPendingCallWatcher *s){
            s->deleteLater();
            m_pending=false;
            const QDBusPendingReply<bool> ok=*s;
            const bool done=!ok.isError() && ok.value();
            if (done) m_current=chosen;
            log("UNITYQT_ACTIVITY_INITIALIZED",{{"activity",chosen},{"activities",count},{"ok",done}});
            if (done) emit ready(chosen,true);
        });
    });
}
