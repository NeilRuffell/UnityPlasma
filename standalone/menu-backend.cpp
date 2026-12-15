#include "menu-backend.h"
#include "window-backend.h"
#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusVariant>
#include <QDebug>

namespace {
QVariantMap decode(const QDBusArgument &arg,int depth,int &budget)
{
    if (depth>8 || --budget<0 || arg.currentSignature()!=QStringLiteral("(ia{sv}av)")) return {};
    int id;
    QVariantMap props;
    QVariantList children;
    arg.beginStructure();
    arg>>id>>props;
    arg.beginArray();
    while (!arg.atEnd()) {
        QDBusVariant v;
        arg>>v;
        const auto value=v.variant();
        if (value.userType()!=qMetaTypeId<QDBusArgument>()) return {};
        auto child=decode(value.value<QDBusArgument>(),depth+1,budget);
        if (child.isEmpty()) return {};
        children.append(child);
    }
    arg.endArray();
    arg.endStructure();
    return {{"id",id},{"label",props.value("label").toString()},
            {"visible",props.value("visible",true).toBool()},
            {"enabled",props.value("enabled",true).toBool()},
            {"children",children}};
}
QVariantMap leaf(const QVariantList &rows,const QString &label)
{
    for (const auto &v:rows) {
        const auto row=v.toMap();
        if (!row.value("visible").toBool() || !row.value("enabled").toBool()) continue;
        const auto children=row.value("children").toList();
        if (children.isEmpty() && row.value("label")==label) return row;
        const auto nested=leaf(children,label);
        if (!nested.isEmpty()) return nested;
    }
    return {};
}
}
MenuBackend::MenuBackend(WindowBackend *windows,QObject *parent):QObject(parent),m_windows(windows)
{
    connect(&m_timer,&QTimer::timeout,this,&MenuBackend::refresh);
    m_timer.start(500);
}
void MenuBackend::refresh()
{
    QVariantMap active;
    for (const auto &v:m_windows->entries()) {
        const auto row=v.toMap();
        if (row.value("active").toBool() && !row.value("minimized").toBool()) {active=row;break;}
    }
    const int key=active.value("key",-1).toInt();
    const QString service=active.value("menuService").toString(), path=active.value("menuPath").toString();
    m_caption=active.value("caption").toString();
    m_pid=active.value("pid").toUInt();
    if (key!=m_key || service!=m_service || path!=m_path) {
        ++m_generation;
        m_key=key;m_service=service;m_path=path;
        m_menus.clear();
        emit changed();
    }
    if (m_pending || !m_service.startsWith(':') || !m_path.startsWith('/')) return;
    auto msg=QDBusMessage::createMethodCall(m_service,m_path,"com.canonical.dbusmenu","GetLayout");
    msg << 0 << -1 << QStringList{"label","visible","enabled"};
    const int generation=m_generation;
    m_pending=true;
    auto *watcher=new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(msg,1500),this);
    connect(watcher,&QDBusPendingCallWatcher::finished,this,[this,generation](QDBusPendingCallWatcher *w){
        m_pending=false;
        const auto reply=w->reply();
        w->deleteLater();
        if (generation!=m_generation) return;
        QVariantList rows;
        if (reply.type()==QDBusMessage::ReplyMessage && reply.arguments().size()==2) {
            int budget=4096;
            const auto root=decode(reply.arguments().at(1).value<QDBusArgument>(),0,budget);
            for (const auto &v:root.value("children").toList()) {
                if (v.toMap().value("visible").toBool()) rows.append(v);
            }
        } else qWarning()<<"UNITYQT_MENU_LAYOUT_ERROR"<<reply.errorMessage();
        if (rows!=m_menus) {m_menus=rows;emit changed();}
    });
}
QVariantMap MenuBackend::evidence() const
{
    return {{"key",m_key},{"pid",m_pid},{"caption",m_caption},{"service",m_service},
            {"path",m_path},{"menus",m_menus}};
}
bool MenuBackend::fixtureClick(uint pid)
{
    if (m_clicked || pid==0 || m_pid!=pid || m_caption!="UnityPlasma Menu Fixture A") return false;
    const auto item=leaf(m_menus,"ProbeOpen");
    if (item.isEmpty() || !m_service.startsWith(':') || !m_path.startsWith('/')) return false;
    auto msg=QDBusMessage::createMethodCall(m_service,m_path,"com.canonical.dbusmenu","Event");
    msg<<item.value("id").toInt()<<QStringLiteral("clicked")
       <<QVariant::fromValue(QDBusVariant(0))<<uint(0);
    m_clicked=QDBusConnection::sessionBus().send(msg);
    return m_clicked;
}
