#include "window-backend.h"
#include <QSocketNotifier>
#include <QDebug>
#include <QVariantMap>
#include <QTimer>
#include <QUuid>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QStringList>
#include <cerrno>
#include <cstring>

using WM=org_kde_plasma_window_management;
using W=org_kde_plasma_window;
namespace {
constexpr uint32_t active=ORG_KDE_PLASMA_WINDOW_MANAGEMENT_STATE_ACTIVE;
constexpr uint32_t minimized=ORG_KDE_PLASMA_WINDOW_MANAGEMENT_STATE_MINIMIZED;
constexpr uint32_t maximized=ORG_KDE_PLASMA_WINDOW_MANAGEMENT_STATE_MAXIMIZED;
constexpr uint32_t closeable=ORG_KDE_PLASMA_WINDOW_MANAGEMENT_STATE_CLOSEABLE;
constexpr uint32_t minimizable=ORG_KDE_PLASMA_WINDOW_MANAGEMENT_STATE_MINIMIZABLE;
constexpr uint32_t maximizable=ORG_KDE_PLASMA_WINDOW_MANAGEMENT_STATE_MAXIMIZABLE;
constexpr uint32_t skipTaskbar=ORG_KDE_PLASMA_WINDOW_MANAGEMENT_STATE_SKIPTASKBAR;
constexpr uint32_t fullscreen=ORG_KDE_PLASMA_WINDOW_MANAGEMENT_STATE_FULLSCREEN;
constexpr uint32_t movable=ORG_KDE_PLASMA_WINDOW_MANAGEMENT_STATE_MOVABLE;
// Installed only for the UnityQt session's KWin; see kwin-plugin/windowdrag.cpp.
const QString dragService=QStringLiteral("org.kde.KWin");
const QString dragPath=QStringLiteral("/org/unityqt/WindowDrag");
const QString dragInterface=QStringLiteral("org.unityqt.KWin.WindowDrag1");
}

WindowBackend::WindowBackend(QObject *parent,bool nativeActions):QObject(parent),m_nativeActions(nativeActions) {}
WindowBackend::~WindowBackend()
{
    if (reader) reader->setEnabled(false);
    if (writer) writer->setEnabled(false);
    for (auto &[key,row]:rows)
        if (row->proxy) org_kde_plasma_window_destroy(row->proxy);
    if (manager) wl_proxy_destroy(reinterpret_cast<wl_proxy*>(manager));
    if (registry) wl_registry_destroy(registry);
    if (display) wl_display_disconnect(display);
}

bool WindowBackend::start()
{
    display=wl_display_connect(nullptr);
    if (!display) {qCritical()<<"UNITYQT_WINDOW_CONNECTION_FAILED";return false;}
    registry=wl_display_get_registry(display);
    static const wl_registry_listener registryListener={
        [](void *data,wl_registry *r,uint32_t name,const char *iface,uint32_t version){
            auto *self=static_cast<WindowBackend*>(data);
            if (std::strcmp(iface,"org_kde_plasma_window_management")!=0 || self->manager) return;
            // Bind version 13 deliberately: UUID, geometry, state, menu address.
            // No dependency on newer stacking-order or activity extensions.
            if (version<13) return;
            self->managerName=name;
            self->manager=static_cast<WM*>(wl_registry_bind(r,name,&org_kde_plasma_window_management_interface,13));
            static const auto listener=[]{
                org_kde_plasma_window_management_listener l{};
                l.show_desktop_changed=[](void*,WM*,uint32_t){};
                l.window=[](void*,WM*,uint32_t){};
                l.stacking_order_changed=[](void*,WM*,wl_array*){};
                l.stacking_order_uuid_changed=[](void*,WM*,const char*){};
                l.window_with_uuid=[](void *p,WM*,uint32_t,const char *uuid){
                    static_cast<WindowBackend*>(p)->addWindow(uuid);
                };
                return l;
            }();
            org_kde_plasma_window_management_add_listener(self->manager,&listener,self);
            qInfo()<<"UNITYQT_WINDOW_PROTOCOL_BOUND"<<"advertised"<<version<<"bound"<<13;
        },
        [](void *data,wl_registry*,uint32_t name){
            auto *self=static_cast<WindowBackend*>(data);
            if (name==self->managerName) self->fail();
        }
    };
    wl_registry_add_listener(registry,&registryListener,this);
    if (wl_display_roundtrip(display)<0 || !manager) {
        qCritical()<<"UNITYQT_WINDOW_PROTOCOL_UNAVAILABLE (check KWin desktop-entry authorization)";
        return false;
    }
    if (wl_display_roundtrip(display)<0 || failed) return false;
    const int fd=wl_display_get_fd(display);
    reader=new QSocketNotifier(fd,QSocketNotifier::Read,this);
    writer=new QSocketNotifier(fd,QSocketNotifier::Write,this);
    writer->setEnabled(false);
    connect(reader,&QSocketNotifier::activated,this,[this]{
        if (wl_display_dispatch(display)<0) {fail();return;}
        flush();
    });
    connect(writer,&QSocketNotifier::activated,this,[this]{flush();});
    flush();
    if (!failed) probePanelDrag();
    return !failed;
}

void WindowBackend::fail()
{
    if (failed) return;
    failed=true;
    if (reader) reader->setEnabled(false);
    if (writer) writer->setEnabled(false);
    qCritical()<<"UNITYQT_WINDOW_PROTOCOL_DISCONNECTED";
    emit connectionFailed();
}
void WindowBackend::flush()
{
    if (failed) return;
    if (wl_display_flush(display)<0) {
        if (errno==EAGAIN) {if (writer) writer->setEnabled(true);}
        else fail();
    } else if (writer) writer->setEnabled(false);
}
void WindowBackend::changed() { emit entriesChanged(); }

void WindowBackend::addWindow(const char *uuid)
{
    if (!uuid || !*uuid) return;
    for (const auto &[key,row]:rows)
        if (row->uuid==QString::fromUtf8(uuid)) return;
    auto row=std::make_unique<Row>();
    row->owner=this;
    row->key=nextKey++;
    row->uuid=QString::fromUtf8(uuid);
    row->proxy=org_kde_plasma_window_management_get_window_by_uuid(manager,uuid);
    static const auto listener=[]{
        org_kde_plasma_window_listener l{};
        l.title_changed=[](void *p,W*,const char *v){auto *r=static_cast<Row*>(p);r->title=QString::fromUtf8(v);r->owner->changed();};
        l.app_id_changed=[](void *p,W*,const char *v){auto *r=static_cast<Row*>(p);r->appId=QString::fromUtf8(v);r->owner->changed();};
        l.state_changed=[](void *p,W*,uint32_t v){auto *r=static_cast<Row*>(p);r->state=v;r->owner->changed();};
        l.virtual_desktop_changed=[](void*,W*,int32_t){};
        l.themed_icon_name_changed=[](void *p,W*,const char *v){auto *r=static_cast<Row*>(p);r->icon=QString::fromUtf8(v);r->owner->changed();};
        l.unmapped=[](void *p,W*){
            auto *r=static_cast<Row*>(p);
            r->unmapped=true;
            auto *self=r->owner;
            const int key=r->key;
            self->changed();
            // Defer proxy destruction until the current dispatch has returned.
            QTimer::singleShot(0,self,[self,key]{
                auto it=self->rows.find(key);
                if (it==self->rows.end()) return;
                org_kde_plasma_window_destroy(it->second->proxy);
                self->rows.erase(it);
                self->flush();
            });
        };
        l.initial_state=[](void *p,W*){auto *r=static_cast<Row*>(p);r->initial=true;r->owner->changed();};
        l.parent_window=[](void *p,W*,W *parent){auto *r=static_cast<Row*>(p);r->transient=parent!=nullptr;r->owner->changed();};
        l.geometry=[](void *p,W*,int32_t x,int32_t y,uint32_t w,uint32_t h){
            auto *r=static_cast<Row*>(p);r->geometry=QRect(x,y,int(w),int(h));r->owner->changed();
        };
        l.icon_changed=[](void*,W*){};
        l.pid_changed=[](void *p,W*,uint32_t v){auto *r=static_cast<Row*>(p);r->pid=v;r->owner->changed();};
        l.virtual_desktop_entered=[](void*,W*,const char*){};
        l.virtual_desktop_left=[](void*,W*,const char*){};
        l.application_menu=[](void *p,W*,const char *service,const char *path){
            auto *r=static_cast<Row*>(p);
            r->menuService=QString::fromUtf8(service);r->menuPath=QString::fromUtf8(path);
            r->owner->changed();
        };
        return l;
    }();
    org_kde_plasma_window_add_listener(row->proxy,&listener,row.get());
    const int key=row->key;
    rows.emplace(key,std::move(row));
}

QVariantList WindowBackend::entries() const
{
    QVariantList result;
    for (const auto &[key,r]:rows) {
        if (!r->initial || r->unmapped || r->transient || (r->state&skipTaskbar) || r->geometry.isEmpty()) continue;
        result.append(QVariantMap{
            {"key",key},{"uuid",r->uuid},{"caption",r->title},{"appId",r->appId},
            {"icon",r->icon.isEmpty()?QStringLiteral("application-x-executable"):r->icon},
            {"geometry",r->geometry},{"pid",r->pid},{"pin",QString()},
            {"menuService",r->menuService},{"menuPath",r->menuPath},
            {"active",bool(r->state&active)},{"minimized",bool(r->state&minimized)},
            {"maximized",bool(r->state&maximized)},{"closable",bool(r->state&closeable)},
            {"minimizable",bool(r->state&minimizable)},{"maximizable",bool(r->state&maximizable)},
            {"fullscreen",bool(r->state&fullscreen)},{"movable",bool(r->state&movable)}
        });
    }
    return result;
}
bool WindowBackend::request(int key,const QString &action)
{
    const auto it=rows.find(key);
    if (failed || it==rows.end()) return false;
    const auto &r=*it->second;
    if (!r.initial || r.unmapped || r.transient || (r.state&skipTaskbar)) return false;
    if (action=="activate") {
        org_kde_plasma_window_set_state(r.proxy,active,active);
    } else if (action=="minimize" && (r.state&minimizable) && !(r.state&minimized)) {
        org_kde_plasma_window_set_state(r.proxy,minimized,minimized);
    } else if (action=="restore" && (r.state&maximizable) && (r.state&maximized)) {
        org_kde_plasma_window_set_state(r.proxy,maximized|active,active);
    } else if (action=="close" && (r.state&closeable)) {
        org_kde_plasma_window_close(r.proxy);
    } else return false;
    flush();
    return !failed;
}

int WindowBackend::spread(const QVariantList &keys)
{
    // Only explicit native launcher gestures can invoke a physical KWin effect.
    if (!m_nativeActions || failed || keys.size()<2 || keys.size()>256) return 0;
    QStringList ids;
    for (const auto &key:keys) {
        bool ok=false;
        const int number=key.toInt(&ok);
        const auto it=rows.find(number);
        if (!ok || it==rows.end()) return 0;
        const auto &r=*it->second;
        if (!r.initial || r.unmapped || r.transient || (r.state&skipTaskbar)
            || r.geometry.isEmpty() || QUuid(r.uuid).isNull() || ids.contains(r.uuid)) return 0;
        ids.append(r.uuid);
    }
    // WindowView accepts exact KWin internal window UUIDs (D-Bus array of strings).
    // Do not enable/load effects or change compositor configuration.
    auto message=QDBusMessage::createMethodCall(
        "org.kde.KWin.Effect.WindowView1","/org/kde/KWin/Effect/WindowView1",
        "org.kde.KWin.Effect.WindowView1","activate");
    message.setAutoStartService(false);
    message<<ids;
    const int requestId=nextSpread++;
    qInfo()<<"UNITYQT_WINDOW_SPREAD_REQUEST"<<requestId<<ids.size();
    auto *watcher=new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(message,1500),this);
    connect(watcher,&QDBusPendingCallWatcher::finished,this,[this,requestId](QDBusPendingCallWatcher *w){
        const auto reply=w->reply();
        w->deleteLater();
        const bool accepted=reply.type()==QDBusMessage::ReplyMessage;
        if (accepted) qInfo()<<"UNITYQT_WINDOW_SPREAD_ACCEPTED"<<requestId;
        else qWarning()<<"UNITYQT_WINDOW_SPREAD_FAILED"<<requestId<<reply.errorMessage();
        emit spreadFinished(requestId,accepted);
    });
    return requestId;
}


void WindowBackend::probePanelDrag()
{
    // Absence of the plugin disables the gesture; there is deliberately no
    // fallback to request_move, which warps the pointer to the window centre.
    // The plugin is installed disabled; this session's shell asks the running
    // KWin to load it through KWin's own Plugins interface. No config is written.
    auto version=[this](auto &&next){
        auto message=QDBusMessage::createMethodCall(dragService,dragPath,dragInterface,"Version");
        message.setAutoStartService(false);
        auto *watcher=new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(message,1500),this);
        connect(watcher,&QDBusPendingCallWatcher::finished,this,[next](QDBusPendingCallWatcher *w){
            const auto reply=w->reply();
            w->deleteLater();
            next(reply.type()==QDBusMessage::ReplyMessage && reply.arguments().size()==1
                && reply.arguments().constFirst().toUInt()==1,reply.errorName());
        });
    };
    auto publish=[this](bool ok,const QString &why){
        if (ok) qInfo()<<"UNITYQT_PANEL_DRAG_AVAILABLE"<<1;
        else qInfo()<<"UNITYQT_PANEL_DRAG_UNAVAILABLE"<<why;
        if (ok!=m_panelDrag) {m_panelDrag=ok;emit panelDragAvailableChanged();}
    };
    version([this,version,publish](bool ok,const QString &why){
        if (ok) {publish(true,QString());return;}
        auto load=QDBusMessage::createMethodCall(dragService,"/Plugins","org.kde.KWin.Plugins","LoadPlugin");
        load.setAutoStartService(false);
        load<<QStringLiteral("unityqt-window-drag");
        auto *watcher=new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(load,3000),this);
        connect(watcher,&QDBusPendingCallWatcher::finished,this,[version,publish,why](QDBusPendingCallWatcher *w){
            const auto reply=w->reply();
            w->deleteLater();
            const bool loaded=reply.type()==QDBusMessage::ReplyMessage && reply.arguments().size()==1
                && reply.arguments().constFirst().toBool();
            qInfo()<<"UNITYQT_PANEL_DRAG_PLUGIN_LOAD"<<(loaded?"loaded":"not-loaded")<<reply.errorName();
            if (!loaded) {publish(false,why);return;}
            version([publish](bool ok,const QString &err){publish(ok,err);});
        });
    });
}

bool WindowBackend::beginPanelMove(int key)
{
    const auto it=rows.find(key);
    if (failed || !m_panelDrag || m_panelMovePending || it==rows.end()) return false;
    const auto &r=*it->second;
    // Live protocol state; KWin's plugin re-validates against compositor state.
    if (!r.initial || r.unmapped || r.transient || (r.state&skipTaskbar) || !(r.state&active)
        || !(r.state&maximized) || (r.state&minimized) || (r.state&fullscreen) || !(r.state&movable)
        || QUuid(r.uuid).isNull()) {
        qInfo()<<"UNITYQT_PANEL_DRAG_REJECTED"<<key;
        return false;
    }
    auto message=QDBusMessage::createMethodCall(dragService,dragPath,dragInterface,"BeginMove");
    message.setAutoStartService(false);
    message<<r.uuid;
    m_panelMovePending=true;
    qInfo()<<"UNITYQT_PANEL_DRAG_REQUEST"<<key;
    auto *watcher=new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(message,1000),this);
    connect(watcher,&QDBusPendingCallWatcher::finished,this,[this,key](QDBusPendingCallWatcher *w){
        const auto reply=w->reply();
        w->deleteLater();
        m_panelMovePending=false;
        const QString result=reply.type()==QDBusMessage::ReplyMessage && reply.arguments().size()==1
            ? reply.arguments().constFirst().toString() : QStringLiteral("dbus-error");
        qInfo()<<"UNITYQT_PANEL_DRAG_RESULT"<<key<<result;
        emit panelMoveFinished(key,result);
    });
    return true;
}
