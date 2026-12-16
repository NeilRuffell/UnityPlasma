#include "window-backend.h"
#include <QSocketNotifier>
#include <QIcon>
#include <QDataStream>
#include <QByteArray>
#include <unistd.h>
#include <fcntl.h>
#include <QDebug>
#include <QVariantMap>
#include <QTimer>
#include <QUuid>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QStringList>
#include <algorithm>
#include <cerrno>
#include <cstring>

using WM=org_kde_plasma_window_management;
using W=org_kde_plasma_window;
using VDM=org_kde_plasma_virtual_desktop_management;
using VD=org_kde_plasma_virtual_desktop;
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
constexpr uint32_t onAllDesktops=ORG_KDE_PLASMA_WINDOW_MANAGEMENT_STATE_ON_ALL_DESKTOPS;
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
    for (auto &[id,desktop]:desktops)
        if (desktop->proxy) wl_proxy_destroy(reinterpret_cast<wl_proxy*>(desktop->proxy));
    if (desktopManager) wl_proxy_destroy(reinterpret_cast<wl_proxy*>(desktopManager));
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
            if (std::strcmp(iface,"org_kde_plasma_virtual_desktop_management")==0 && !self->desktopManager) {
                self->bindDesktops(r,name,version);
                return;
            }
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
            else if (self->desktopManager && name==self->desktopManagerName) {
                // Without desktop state the launcher falls back to no filtering.
                qWarning()<<"UNITYQT_DESKTOP_PROTOCOL_REMOVED";
                for (auto &[id,desktop]:self->desktops) desktop->removed=true;
                self->liveOutputDesktops.clear();
                self->publishDesktops();
            }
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
        emitEntries();
        flush();
    });
    connect(writer,&QSocketNotifier::activated,this,[this]{flush();});
    emitEntries();
    publishDesktops();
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
// One KWin update (for example a window leaving one desktop and entering
// another) arrives as several events in one dispatch. Publish the entries once
// per dispatch, so no consumer sees an intermediate membership.
void WindowBackend::changed() { entriesDirty=true; }
void WindowBackend::emitEntries()
{
    if (!entriesDirty) return;
    entriesDirty=false;
    emit entriesChanged();
}

void WindowBackend::bindDesktops(wl_registry *r,uint32_t name,uint32_t version)
{
    // Version 4 adds output_entered (the desktop active on each output).
    // Earlier versions still give KWin's active desktop through activated.
    const uint32_t bound=std::min<uint32_t>(version,4);
    desktopManagerName=name;
    desktopManager=static_cast<VDM*>(wl_registry_bind(r,name,&org_kde_plasma_virtual_desktop_management_interface,bound));
    static const auto listener=[]{
        org_kde_plasma_virtual_desktop_management_listener l{};
        l.desktop_created=[](void *p,VDM*,const char *id,uint32_t){static_cast<WindowBackend*>(p)->addDesktop(id);};
        l.desktop_removed=[](void *p,VDM*,const char *id){static_cast<WindowBackend*>(p)->removeDesktop(QString::fromUtf8(id));};
        l.done=[](void *p,VDM*){static_cast<WindowBackend*>(p)->publishDesktops();};
        l.rows=[](void*,VDM*,uint32_t){};
        return l;
    }();
    org_kde_plasma_virtual_desktop_management_add_listener(desktopManager,&listener,this);
    qInfo()<<"UNITYQT_DESKTOP_PROTOCOL_BOUND"<<"advertised"<<version<<"bound"<<bound;
}

void WindowBackend::addDesktop(const char *id)
{
    if (!id || !*id || !desktopManager) return;
    const QString key=QString::fromUtf8(id);
    if (desktops.count(key) && !desktops.at(key)->removed) return;
    auto desktop=std::make_unique<Desktop>();
    desktop->owner=this;
    desktop->id=key;
    desktop->proxy=org_kde_plasma_virtual_desktop_management_get_virtual_desktop(desktopManager,id);
    static const auto listener=[]{
        org_kde_plasma_virtual_desktop_listener l{};
        l.desktop_id=[](void*,VD*,const char*){};
        l.name=[](void*,VD*,const char*){};
        l.activated=[](void *p,VD*){static_cast<Desktop*>(p)->active=true;};
        l.deactivated=[](void *p,VD*){static_cast<Desktop*>(p)->active=false;};
        l.done=[](void *p,VD*){static_cast<Desktop*>(p)->owner->publishDesktops();};
        l.removed=[](void *p,VD*){auto *d=static_cast<Desktop*>(p);d->owner->removeDesktop(d->id);};
        l.position=[](void*,VD*,uint32_t){};
        // Each output has exactly one active desktop: the one that entered it last.
        l.output_entered=[](void *p,VD*,const char *output){
            auto *d=static_cast<Desktop*>(p);
            if (output && *output) d->owner->liveOutputDesktops.insert(QString::fromUtf8(output),d->id);
        };
        return l;
    }();
    org_kde_plasma_virtual_desktop_add_listener(desktop->proxy,&listener,desktop.get());
    auto old=desktops.find(key);
    if (old!=desktops.end()) {
        // A removed desktop with the same id is still awaiting deferred destruction.
        wl_proxy_destroy(reinterpret_cast<wl_proxy*>(old->second->proxy));
        desktops.erase(old);
    }
    desktops.emplace(key,std::move(desktop));
}

void WindowBackend::removeDesktop(const QString &id)
{
    const auto it=desktops.find(id);
    if (it==desktops.end() || it->second->removed) return;
    it->second->removed=true;
    for (auto o=liveOutputDesktops.begin();o!=liveOutputDesktops.end();)
        o=o.value()==id ? liveOutputDesktops.erase(o) : std::next(o);
    // Destroy the proxy after the current dispatch, as for windows.
    Desktop *target=it->second.get();
    QTimer::singleShot(0,this,[this,id,target]{
        const auto found=desktops.find(id);
        if (found==desktops.end() || found->second.get()!=target || !target->removed) return;
        wl_proxy_destroy(reinterpret_cast<wl_proxy*>(target->proxy));
        desktops.erase(found);
    });
    publishDesktops();
}

void WindowBackend::publishDesktops()
{
    QVariantMap outputs;
    for (auto o=liveOutputDesktops.cbegin();o!=liveOutputDesktops.cend();++o) {
        const auto it=desktops.find(o.value());
        if (it!=desktops.end() && !it->second->removed) outputs.insert(o.key(),o.value());
    }
    QString active;
    for (const auto &[id,desktop]:desktops)
        if (desktop->active && !desktop->removed) {active=id;break;}
    if (outputs==m_outputDesktops && active==m_activeDesktop) return;
    m_outputDesktops=outputs;
    m_activeDesktop=active;
    qInfo()<<"UNITYQT_DESKTOP_STATE"<<"active"<<active<<"outputs"<<outputs.size();
    emit desktopStateChanged();
}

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
        l.virtual_desktop_changed=[](void*,W*,int32_t){}; // deprecated numeric form
        l.themed_icon_name_changed=[](void *p,W*,const char *v){auto *r=static_cast<Row*>(p);r->icon=QString::fromUtf8(v);++r->iconGeneration;r->windowIcon=QIcon();r->owner->changed();};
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
        l.icon_changed=[](void *p,W *window){
            auto *r=static_cast<Row*>(p);
            auto *self=r->owner;
            const int key=r->key;
            const auto generation=++r->iconGeneration;
            r->icon.clear();
            r->windowIcon=QIcon();
            self->changed();
            int fds[2];
            if (pipe2(fds,O_CLOEXEC|O_NONBLOCK)!=0) return;
            // KWin writes a QDataStream QIcon. Keep its writer blocking, and
            // drain our reader asynchronously without blocking Wayland dispatch.
            if (fcntl(fds[1],F_SETFL,0)<0) {close(fds[0]);close(fds[1]);return;}
            auto *job=new QObject(self);
            const int fd=fds[0];
            QObject::connect(job,&QObject::destroyed,[fd]{close(fd);});
            auto *notifier=new QSocketNotifier(fd,QSocketNotifier::Read,job);
            auto bytes=std::make_shared<QByteArray>();
            QObject::connect(notifier,&QSocketNotifier::activated,job,[self,job,notifier,bytes,fd,key,generation]{
                char buffer[16384];
                for (;;) {
                    const auto n=read(fd,buffer,sizeof(buffer));
                    if (n>0) {
                        bytes->append(buffer,n);
                        if (bytes->size()>8*1024*1024) break;
                        continue;
                    }
                    if (n<0 && errno==EINTR) continue;
                    if (n<0 && (errno==EAGAIN || errno==EWOULDBLOCK)) return;
                    if (n==0) {
                        QDataStream stream(*bytes);
                        QIcon icon;
                        stream>>icon;
                        const auto it=self->rows.find(key);
                        if (stream.status()==QDataStream::Ok && !icon.isNull() &&
                            it!=self->rows.end() && !it->second->unmapped &&
                            it->second->iconGeneration==generation) {
                            it->second->windowIcon=icon;
                            self->changed();
                            self->emitEntries();
                            qInfo()<<"UNITYQT_WINDOW_ICON_RECEIVED"<<key;
                        }
                    }
                    break;
                }
                notifier->setEnabled(false);
                job->deleteLater();
            });
            QTimer::singleShot(3000,job,[job,notifier]{notifier->setEnabled(false);job->deleteLater();});
            org_kde_plasma_window_get_icon(window,fds[1]);
            close(fds[1]);
        };
        l.pid_changed=[](void *p,W*,uint32_t v){auto *r=static_cast<Row*>(p);r->pid=v;r->owner->changed();};
        // KWin's per-window desktop membership; empty means all desktops.
        l.virtual_desktop_entered=[](void *p,W*,const char *id){
            auto *r=static_cast<Row*>(p);
            const QString desktop=QString::fromUtf8(id);
            if (!desktop.isEmpty() && !r->desktops.contains(desktop)) {r->desktops.append(desktop);r->owner->changed();}
        };
        l.virtual_desktop_left=[](void *p,W*,const char *id){
            auto *r=static_cast<Row*>(p);
            if (r->desktops.removeAll(QString::fromUtf8(id))) r->owner->changed();
        };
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
            {"icon",!r->windowIcon.isNull()?QVariant::fromValue(r->windowIcon):QVariant(r->icon.isEmpty()?QStringLiteral("application-x-executable"):r->icon)},
            {"iconQuality",!r->windowIcon.isNull()?2:(!r->icon.isEmpty() && r->icon!="application-x-executable" && (QIcon::hasThemeIcon(r->icon) || !QIcon(r->icon).isNull())?1:0)},
            {"geometry",r->geometry},{"pid",r->pid},{"pin",QString()},
            {"menuService",r->menuService},{"menuPath",r->menuPath},
            {"active",bool(r->state&active)},{"minimized",bool(r->state&minimized)},
            {"maximized",bool(r->state&maximized)},{"closable",bool(r->state&closeable)},
            {"minimizable",bool(r->state&minimizable)},{"maximizable",bool(r->state&maximizable)},
            {"fullscreen",bool(r->state&fullscreen)},{"movable",bool(r->state&movable)},
            {"desktops",r->desktops},
            {"onAllDesktops",bool(r->state&onAllDesktops) || r->desktops.isEmpty()}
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
    // KWin loads the plugin itself, only in a UnityQt login (session-scoped
    // plugin path); the shell never asks KWin to load or enable plugins.
    auto message=QDBusMessage::createMethodCall(dragService,dragPath,dragInterface,"Version");
    message.setAutoStartService(false);
    auto *watcher=new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(message,1500),this);
    connect(watcher,&QDBusPendingCallWatcher::finished,this,[this](QDBusPendingCallWatcher *w){
        const auto reply=w->reply();
        w->deleteLater();
        const bool ok=reply.type()==QDBusMessage::ReplyMessage && reply.arguments().size()==1
            && reply.arguments().constFirst().toUInt()==1;
        if (ok) qInfo()<<"UNITYQT_PANEL_DRAG_AVAILABLE"<<1;
        else qInfo()<<"UNITYQT_PANEL_DRAG_UNAVAILABLE"<<reply.errorName();
        if (ok!=m_panelDrag) {m_panelDrag=ok;emit panelDragAvailableChanged();}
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
