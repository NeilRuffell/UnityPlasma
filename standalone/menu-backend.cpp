#include "menu-backend.h"
#include "window-backend.h"
#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusVariant>
#include <QDebug>
#include <QQuickView>
#include <QScreen>
#include <LayerShellQt/Window>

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
    connect(m_windows,&WindowBackend::entriesChanged,this,&MenuBackend::syncActive);
    qInfo()<<"UNITYQT_MENU_SIGNAL_MODE"<<m_fallback.interval();
    syncActive();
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
    const int key=active.value("key",-1).toInt();
    const QString service=active.value("menuService").toString(), path=active.value("menuPath").toString();
    const QString caption=active.value("caption").toString();
    const bool titleChanged=m_caption!=caption;
    m_caption=caption;
    m_pid=active.value("pid").toUInt();
    if (key!=m_key || service!=m_service || path!=m_path) {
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
    msg << 0 << -1 << QStringList{"label","visible","enabled","type","children-display","toggle-type","toggle-state"};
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
            for (const auto &v:root.value("children").toList()) {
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

QVariantMap MenuBackend::topMenu(int windowKey,int menuId) const
{
    if (windowKey!=m_key || !hasEndpoint()) return {};
    for (const auto &v:m_menus) {
        const auto row=v.toMap();
        if (row.value("id").toInt()==menuId && row.value("visible").toBool()
            && row.value("enabled").toBool() && row.value("submenu").toBool()) return row;
    }
    return {};
}
bool MenuBackend::prepareMenu(int windowKey,int menuId)
{
    if (topMenu(windowKey,menuId).isEmpty()) return false;
    return prepareNode(menuId);
}
QVariantMap MenuBackend::subMenu(int windowKey,int menuId,int submenuId) const
{
    const auto top=topMenu(windowKey,menuId);
    for (const auto &v:top.value("children").toList()) {
        const auto row=v.toMap();
        if (row.value("id").toInt()==submenuId && row.value("visible").toBool()
            && row.value("enabled").toBool() && row.value("submenu").toBool()) return row;
    }
    return {};
}
bool MenuBackend::prepareSubmenu(int windowKey,int menuId,int submenuId)
{
    return !subMenu(windowKey,menuId,submenuId).isEmpty() && prepareNode(submenuId);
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
bool MenuBackend::clickItem(int windowKey,int menuId,int itemId)
{
    return clickLeaf(topMenu(windowKey,menuId),windowKey,menuId,itemId);
}
bool MenuBackend::clickSubItem(int windowKey,int menuId,int submenuId,int itemId)
{
    return clickLeaf(subMenu(windowKey,menuId,submenuId),windowKey,submenuId,itemId);
}
bool MenuBackend::clickLeaf(const QVariantMap &parent,int windowKey,int menuId,int itemId)
{
    for (const auto &v:parent.value("children").toList()) {
        const auto row=v.toMap();
        if (row.value("id").toInt()!=itemId) continue;
        if (!row.value("visible").toBool() || !row.value("enabled").toBool()
            || row.value("separator").toBool() || row.value("submenu").toBool()) return false;
        const bool sent=sendEvent(itemId,QStringLiteral("clicked"));
        if (sent) qInfo()<<"UNITYQT_MENU_POPUP_CLICK"<<windowKey<<menuId<<itemId;
        return sent;
    }
    return false;
}
void MenuBackend::closeMenu(int windowKey,int menuId)
{
    if (!topMenu(windowKey,menuId).isEmpty()) sendEvent(menuId,QStringLiteral("closed"));
}
void MenuBackend::closeSubmenu(int windowKey,int menuId,int submenuId)
{
    if (!subMenu(windowKey,menuId,submenuId).isEmpty()) sendEvent(submenuId,QStringLiteral("closed"));
}
MenuPopupPositioner::MenuPopupPositioner(QQuickView *view):QObject(view),m_view(view) {}
bool MenuPopupPositioner::showAt(int x,int height)
{
    return showColumnsAt(x,height,1);
}
bool MenuPopupPositioner::showColumnsAt(int x,int height,int columns)
{
    const auto *screen=m_view->screen();
    if (!screen || height<3 || screen->geometry().height()<=24) return false;
    height=qMin(height,screen->geometry().height()-24);
    if (columns<1 || columns>2) return false;
    if (columns==2 && screen->geometry().width()<480) return false;
    const int width=qMin(240*columns,screen->geometry().width());
    if (width<1) return false;
    auto *layer=LayerShellQt::Window::get(m_view);
    if (!layer) return false;
    layer->setMargins(QMargins(qBound(0,x,screen->geometry().width()-width),24,0,0));
    layer->setDesiredSize(QSize(width,height));
    m_view->resize(width,height);
    m_view->show();
    return true;
}
void MenuPopupPositioner::dismiss()
{
    m_view->hide();
}
