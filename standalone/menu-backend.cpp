#include "menu-backend.h"
#include "window-backend.h"
#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusVariant>
#include <QDebug>
#include <QList>
#include <QStringList>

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
            {"separator",props.value("type").toString()==QStringLiteral("separator")},
            {"toggleType",props.value("toggle-type").toString()},
            {"toggleState",props.value("toggle-state",0).toInt()},
            {"iconName",props.value("icon-name").toString()},
            {"submenu",props.value("children-display").toString()==QStringLiteral("submenu") || !children.isEmpty()},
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
namespace {
const QString menuInterface=QStringLiteral("com.canonical.dbusmenu");
}
MenuBackend::MenuBackend(WindowBackend *windows,QObject *parent):QObject(parent),m_windows(windows)
{
    m_debounce.setSingleShot(true);
    m_debounce.setInterval(50);
    m_fallback.setInterval(2000);
    connect(&m_debounce,&QTimer::timeout,this,&MenuBackend::refresh);
    connect(&m_fallback,&QTimer::timeout,this,[this]{schedule(QStringLiteral("compatibility"));});
    if (m_windows) connect(m_windows,&WindowBackend::entriesChanged,this,&MenuBackend::syncActive);
    qInfo()<<"UNITYQT_MENU_SIGNAL_MODE"<<m_fallback.interval();
    if (m_windows) syncActive();
}
MenuBackend::~MenuBackend()
{
    unsubscribe();
}
bool MenuBackend::hasEndpoint() const
{
    return m_key>=0 && m_service.startsWith(':') && m_path.startsWith('/');
}
bool MenuBackend::subscribe()
{
    if (!hasEndpoint()) return false;
    auto bus=QDBusConnection::sessionBus();
    for (const auto &name:QStringList{"LayoutUpdated","ItemsPropertiesUpdated"}) {
        // A final QDBusMessage parameter receives the complete signal;
        // no exporter-specific complex type registration is needed.
        if (!bus.connect(m_service,m_path,menuInterface,name,this,SLOT(menuSignal(QDBusMessage)))) {
            unsubscribe();
            return false;
        }
    }
    m_subscribed=true;
    return true;
}
void MenuBackend::unsubscribe()
{
    if (hasEndpoint()) {
        auto bus=QDBusConnection::sessionBus();
        for (const auto &name:QStringList{"LayoutUpdated","ItemsPropertiesUpdated"})
            bus.disconnect(m_service,m_path,menuInterface,name,this,SLOT(menuSignal(QDBusMessage)));
    }
    m_subscribed=false;
}
void MenuBackend::menuSignal(const QDBusMessage &message)
{
    if (!m_subscribed || !hasEndpoint() || message.service()!=m_service ||
        message.path()!=m_path || message.interface()!=menuInterface) return;
    qInfo()<<"UNITYQT_MENU_SIGNAL"<<message.member()<<m_service<<m_path;
    schedule(message.member());
}
void MenuBackend::syncActive()
{
    QVariantMap active;
    for (const auto &v:m_windows->entries()) {
        const auto row=v.toMap();
        if (row.value("active").toBool() && !row.value("minimized").toBool()) {active=row;break;}
    }
    if (m_hudActive && active.isEmpty()) {
        // Layer-shell keyboard focus may temporarily leave no active ordinary window.
        // Retain only the same live, non-minimized window and exact endpoint.
        for (const auto &v:m_windows->entries()) {
            const auto row=v.toMap();
            if (row.value("key").toInt()==m_key && !row.value("minimized").toBool() &&
                row.value("menuService").toString()==m_service &&
                row.value("menuPath").toString()==m_path) return;
        }
    }
    const int key=active.value("key",-1).toInt();
    const QString service=active.value("menuService").toString(), path=active.value("menuPath").toString();
    const QString caption=active.value("caption").toString();
    const bool titleChanged=m_caption!=caption;
    m_caption=caption;
    m_pid=active.value("pid").toUInt();
    if (key!=m_key || service!=m_service || path!=m_path) {
        m_hudActive=false;
        unsubscribe();
        m_fallback.stop();
        m_debounce.stop();
        ++m_generation;
        m_pending=false;m_dirty=false;m_reason.clear();
        m_key=key;m_service=service;m_path=path;
        m_menus.clear();
        emit changed();
        if (hasEndpoint()) {
            if (!subscribe()) qWarning()<<"UNITYQT_MENU_SUBSCRIBE_FAILED"<<m_service<<m_path;
            qInfo()<<"UNITYQT_MENU_ENDPOINT"<<m_service<<m_path;
            m_fallback.start();
            schedule(QStringLiteral("endpoint"));
        }
    } else if (titleChanged && hasEndpoint()) {
        schedule(QStringLiteral("title"));
    }
}
void MenuBackend::selectEndpoint(int key,const QString &service,const QString &path)
{
    if (m_windows) return;
    unsubscribe();
    m_fallback.stop();
    m_debounce.stop();
    ++m_generation;
    m_pending=false;m_dirty=false;m_reason.clear();
    m_key=key;m_service=service;m_path=path;
    m_menus.clear();
    emit changed();
    if (hasEndpoint()) {
        if (!subscribe()) qWarning()<<"UNITYQT_TRAY_MENU_SUBSCRIBE_FAILED"<<service<<path;
        m_fallback.start();
        schedule(QStringLiteral("tray-endpoint"));
    }
}
void MenuBackend::schedule(const QString &reason)
{
    if (!hasEndpoint()) return;
    m_dirty=true;
    // Do not let periodic compatibility work overwrite a native trigger.
    if (m_reason.isEmpty() || reason!=QStringLiteral("compatibility")) m_reason=reason;
    if (!m_pending && !m_debounce.isActive()) m_debounce.start();
}
void MenuBackend::refresh()
{
    if (m_pending || !m_dirty || !hasEndpoint()) return;
    auto msg=QDBusMessage::createMethodCall(m_service,m_path,menuInterface,"GetLayout");
    msg << 0 << -1 << QStringList{"label","visible","enabled","type","children-display","toggle-type","toggle-state","icon-name"};
    const int generation=m_generation;
    m_pending=true;m_dirty=false;
    qInfo()<<"UNITYQT_MENU_FETCH"<<m_reason<<m_service<<m_path;
    m_reason.clear();
    auto *watcher=new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(msg,1500),this);
    connect(watcher,&QDBusPendingCallWatcher::finished,this,[this,generation](QDBusPendingCallWatcher *w){
        const auto reply=w->reply();
        w->deleteLater();
        // An old exporter reply must not clear a new endpoint's pending state.
        if (generation!=m_generation) return;
        m_pending=false;
        QVariantList rows;
        if (reply.type()==QDBusMessage::ReplyMessage && reply.arguments().size()==2) {
            int budget=4096;
            const auto root=decode(reply.arguments().at(1).value<QDBusArgument>(),0,budget);
            if (!m_windows && !root.isEmpty() && root.value("id").toInt()==0) {
                auto menu=root;
                menu.insert("submenu",true);
                rows.append(menu);
            } else if (m_windows) {
                for (const auto &v:root.value("children").toList())
                    if (v.toMap().value("visible").toBool()) rows.append(v);
            }
        } else qWarning()<<"UNITYQT_MENU_LAYOUT_ERROR"<<reply.errorMessage();
        if (rows!=m_menus) {m_menus=rows;emit changed();}
        if (m_dirty && !m_debounce.isActive()) m_debounce.start();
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

QVariantMap MenuBackend::node(int key,int generation,const QList<int> &path) const
{
    if (key!=m_key || generation!=m_generation || !hasEndpoint() ||
        path.isEmpty() || path.size()>8) return {};
    QVariantList rows=m_menus;
    QVariantMap found;
    for (qsizetype i=0;i<path.size();++i) {
        found.clear();
        for (const auto &v:rows) {
            const auto row=v.toMap();
            if (row.value("id").toInt()==path[i] && row.value("visible").toBool() &&
                row.value("enabled").toBool() && !row.value("separator").toBool()) {
                found=row;break;
            }
        }
        if (found.isEmpty()) return {};
        if (i+1<path.size() && !found.value("submenu").toBool()) return {};
        rows=found.value("children").toList();
    }
    return found;
}
bool MenuBackend::preparePath(int key,int generation,const QList<int> &path)
{
    const auto row=node(key,generation,path);
    return !row.isEmpty() && row.value("submenu").toBool() && prepareNode(path.last());
}
bool MenuBackend::prepareNode(int menuId)
{
    auto msg=QDBusMessage::createMethodCall(m_service,m_path,menuInterface,"AboutToShow");
    msg<<menuId;
    const int generation=m_generation;
    auto *watcher=new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(msg,1500),this);
    connect(watcher,&QDBusPendingCallWatcher::finished,this,[this,generation,menuId](QDBusPendingCallWatcher *w){
        const auto reply=w->reply();w->deleteLater();
        if (generation!=m_generation) return;
        if (reply.type()==QDBusMessage::ReplyMessage) {
            qInfo()<<"UNITYQT_MENU_ABOUT_TO_SHOW_REPLY"<<menuId;
            // Qt's exporter returns false even when a callback may change items.
            schedule(QStringLiteral("about-to-show"));
        } else qWarning()<<"UNITYQT_MENU_ABOUT_TO_SHOW_FAILED"<<reply.errorMessage();
    });
    return true;
}
bool MenuBackend::sendEvent(int id,const QString &event)
{
    if (!hasEndpoint()) return false;
    auto msg=QDBusMessage::createMethodCall(m_service,m_path,menuInterface,"Event");
    msg<<id<<event<<QVariant::fromValue(QDBusVariant(0))<<uint(0);
    return QDBusConnection::sessionBus().send(msg);
}
bool MenuBackend::clickPath(int key,int generation,const QList<int> &path)
{
    const auto row=node(key,generation,path);
    if (path.size()<2 || row.isEmpty() || row.value("submenu").toBool()) return false;
    const bool sent=sendEvent(path.last(),QStringLiteral("clicked"));
    if (sent) {
        qInfo()<<"UNITYQT_NATIVE_MENU_CLICK"<<key<<path;
        if (isGlobalMenu()) qInfo()<<"UNITYQT_GLOBAL_MENU_ACTION_SENT"<<key<<path;
    }
    return sent;
}
void MenuBackend::closePath(int key,int generation,const QList<int> &path)
{
    const auto row=node(key,generation,path);
    if (!row.isEmpty() && row.value("submenu").toBool()) sendEvent(path.last(),QStringLiteral("closed"));
}

namespace {
QString hudLabel(const QString &label)
{
    QString result;
    for (qsizetype i=0;i<label.size();++i) {
        if (label[i]!=u'_') result+=label[i];
        else if (i+1<label.size() && label[i+1]==u'_') {result+=u'_';++i;}
    }
    return result.trimmed();
}
void collectHud(const QVariantList &rows,const QVariantList &parents,const QStringList &labels,QVariantList &out)
{
    for (const auto &v:rows) {
        const auto row=v.toMap();
        if (!row.value("visible").toBool() || !row.value("enabled").toBool() ||
            row.value("separator").toBool()) continue;
        const auto label=hudLabel(row.value("label").toString());
        if (label.isEmpty()) continue;
        auto path=parents; path.append(row.value("id"));
        auto names=labels; names.append(label);
        if (row.value("submenu").toBool()) collectHud(row.value("children").toList(),path,names,out);
        else if (path.size()>=2 && path.size()<=8)
            out.append(QVariantMap{{"path",path},{"label",names.join(QStringLiteral(" › "))}});
    }
}
}
QVariantList MenuBackend::hudActions() const
{
    QVariantList result;
    if (m_hudActive && hasEndpoint()) collectHud(m_menus,{}, {},result);
    return result;
}
bool MenuBackend::beginHud()
{
    if (!m_windows) return false;
    syncActive();
    if (!hasEndpoint()) return false;
    m_hudActive=true;
    emit changed();
    qInfo()<<"UNITYQT_HUD_TARGET"<<m_key<<hudActions().size();
    schedule(QStringLiteral("hud"));
    return true;
}
void MenuBackend::endHud()
{
    if (!m_hudActive) return;
    m_hudActive=false;
    syncActive();
    emit changed();
}
bool MenuBackend::activateHud(const QVariantList &path,const QString &label)
{
    if (!m_hudActive || !m_windows || path.isEmpty()) return false;
    syncActive();
    if (!m_hudActive) return false;
    const auto rows=hudActions();
    for (const auto &v:rows) {
        const auto row=v.toMap();
        if (row.value("path").toList()!=path || row.value("label").toString()!=label) continue;
        QList<int> ids;
        for (const auto &part:path) ids.append(part.toInt());
        if (!clickPath(m_key,m_generation,ids)) return false;
        qInfo()<<"UNITYQT_HUD_ACTION_SENT"<<m_key;
        return true;
    }
    return false;
}
