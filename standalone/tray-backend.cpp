#include "tray-backend.h"
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusArgument>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusReply>
#include <QDBusObjectPath>
#include <QImage>
#include <QBuffer>
#include <QtEndian>
#include <QDebug>
#include <QRegularExpression>
#include <QTimer>
#include <QCoreApplication>
#include <QDBusVariant>
#include <unistd.h>

namespace {
const QString watcherName=QStringLiteral("org.kde.StatusNotifierWatcher");
const QString watcherPath=QStringLiteral("/StatusNotifierWatcher");
const QString itemInterface=QStringLiteral("org.kde.StatusNotifierItem");

// The wire format is an array of (width,height,ARGB32 network-order bytes).
// Prefer a real small icon, bound dimensions and pixel count before allocation.
QImage decodeIcon(const QVariant &value)
{
    if (value.userType()!=qMetaTypeId<QDBusArgument>()) return {};
    const auto arg=value.value<QDBusArgument>();
    if (arg.currentSignature()!=QStringLiteral("a(iiay)")) return {};
    QImage best;
    arg.beginArray();
    int count=0;
    while (!arg.atEnd()) {
        if (++count>64) return {};
        int w=0,h=0;
        QByteArray bytes;
        arg.beginStructure();
        arg>>w>>h>>bytes;
        arg.endStructure();
        if (w<=0 || h<=0 || w>512 || h>512 || bytes.size()!=qint64(w)*h*4) continue;
        if (!best.isNull() && qAbs(best.width()-48)<=qAbs(w-48)) continue;
        QImage image(w,h,QImage::Format_ARGB32);
        if (image.isNull()) continue;
        const auto *p=reinterpret_cast<const uchar*>(bytes.constData());
        for (int y=0;y<h;++y) {
            auto *dst=reinterpret_cast<QRgb*>(image.scanLine(y));
            for (int x=0;x<w;++x,p+=4) dst[x]=qFromBigEndian<quint32>(p);
        }
        best=image;
    }
    arg.endArray();
    return best;
}
}

TrayBackend::TrayBackend(QObject *parent):QObject(parent)
{
    m_watcher.setConnection(QDBusConnection::sessionBus());
    m_watcher.setWatchMode(QDBusServiceWatcher::WatchForUnregistration);
    connect(&m_watcher,&QDBusServiceWatcher::serviceUnregistered,this,[this](const QString &name){
        for (const auto &key:m_items.keys())
            if (m_items.value(key).owner==name) remove(key);
        m_watcher.removeWatchedService(name);
        if (name==m_externalOwner) {
            for (const auto &key:m_items.keys()) remove(key);
            auto bus=QDBusConnection::sessionBus();
            bus.disconnect(m_externalOwner,watcherPath,watcherName,"StatusNotifierItemRegistered",this,SLOT(externalItemRegistered(QString,QDBusMessage)));
            bus.disconnect(m_externalOwner,watcherPath,watcherName,"StatusNotifierItemUnregistered",this,SLOT(externalItemUnregistered(QString,QDBusMessage)));
            if (!m_externalHost.isEmpty()) bus.unregisterService(m_externalHost);
            m_externalOwner.clear();m_externalHost.clear();
            QTimer::singleShot(500,this,[this]{if(!start(false)) qWarning()<<"UNITYQT_TRAY_RECONNECT_FAILED";});
        }
    });
}
TrayBackend::~TrayBackend()
{
    for (const auto &item:m_items) unsubscribe(item);
    if (!m_externalHost.isEmpty()) QDBusConnection::sessionBus().unregisterService(m_externalHost);
    if (m_owned) {
        auto bus=QDBusConnection::sessionBus();
        bus.unregisterService(watcherName);
        bus.unregisterObject(watcherPath);
    }
}
bool TrayBackend::start(bool privateSession)
{
    const auto address=qgetenv("DBUS_SESSION_BUS_ADDRESS");
    if (address.isEmpty() || (privateSession && (!qEnvironmentVariableIsSet("UNITY_HOST_BUS")
        || address==qgetenv("UNITY_HOST_BUS")))) return false;
    auto bus=QDBusConnection::sessionBus();
    auto *iface=bus.interface();
    if (!iface) return false;
    const QDBusReply<bool> owned=iface->isServiceRegistered(watcherName);
    if (!owned.isValid()) return false;
    if (owned.value()) {
        if (privateSession) return false;
        const QDBusReply<QString> owner=iface->serviceOwner(watcherName);
        return owner.isValid() && startExternal(owner.value());
    }
    if (!bus.registerObject(watcherPath,this,QDBusConnection::ExportScriptableSlots|
        QDBusConnection::ExportScriptableSignals|QDBusConnection::ExportScriptableProperties)) return false;
    if (!bus.registerService(watcherName)) {
        bus.unregisterObject(watcherPath);
        if (!privateSession) {
            const QDBusReply<QString> owner=iface->serviceOwner(watcherName);
            if (owner.isValid()) return startExternal(owner.value());
        }
        return false;
    }
    m_owned=true;
    emit StatusNotifierHostRegistered();
    qInfo()<<"UNITYQT_TRAY_SIGNAL_MODE";
    qInfo()<<"UNITYQT_TRAY_WATCHER_OWNED"<<bus.baseService();
    return true;
}
QStringList TrayBackend::registeredItems() const
{
    QStringList result;
    for (auto it=m_items.cbegin();it!=m_items.cend();++it)
        if (it->registered) result.append(it.key());
    result.sort();
    return result;
}
QVariantList TrayBackend::items() const
{
    QVariantList result;
    for (const auto &key:registeredItems()) {
        const auto &r=m_items.value(key);
        const auto status=r.model.value("status").toString();
        if (status=="Active" || status=="NeedsAttention") result.append(r.model);
    }
    return result;
}
void TrayBackend::RegisterStatusNotifierHost(const QString &service)
{
    Q_UNUSED(service)
    // This object is itself a host. External hosts are not qualified here.
}
void TrayBackend::RegisterStatusNotifierItem(const QString &serviceOrPath)
{
    if (!calledFromDBus() || m_items.size()>=128) {
        qWarning()<<"UNITYQT_TRAY_REGISTER_REJECTED"<<"invalid context or item limit";
        return;
    }
    const auto sender=message().service();
    qInfo()<<"UNITYQT_TRAY_REGISTER_REQUEST"<<sender<<serviceOrPath;
    const bool pathForm=serviceOrPath.startsWith('/');
    const QString service=pathForm ? sender : serviceOrPath;
    const QString path=pathForm ? serviceOrPath : QStringLiteral("/StatusNotifierItem");
    static const QRegularExpression pathPattern(QStringLiteral("^/(?:[A-Za-z0-9_]+(?:/[A-Za-z0-9_]+)*)?$"));
    if (!pathPattern.match(path).hasMatch() || service.isEmpty() || service.size()>255) {
        qWarning()<<"UNITYQT_TRAY_REGISTER_REJECTED"<<"invalid service or path";
        return;
    }
    auto *iface=QDBusConnection::sessionBus().interface();
    if (!iface) return;
    const QDBusReply<QString> owner=iface->serviceOwner(service);
    if (!owner.isValid() || owner.value().isEmpty()) {
        qWarning()<<"UNITYQT_TRAY_REGISTER_REJECTED"<<"service owner unavailable"<<service;
        return;
    }
    // KStatusNotifierItem 6.29 exports through a dedicated connection,
    // but registers through the application's normal session connection.
    // Resolve both through the bus daemon; reject unrelated processes.
    const QDBusReply<uint> pid=iface->servicePid(owner.value());
    const QDBusReply<uint> callerPid=iface->servicePid(sender);
    const QDBusReply<uint> ownerUid=iface->serviceUid(owner.value());
    const QDBusReply<uint> callerUid=iface->serviceUid(sender);
    if (!pid.isValid() || !pid.value() || !callerPid.isValid() ||
        pid.value()!=callerPid.value() || !ownerUid.isValid() ||
        !callerUid.isValid() || ownerUid.value()!=callerUid.value()) {
        qWarning()<<"UNITYQT_TRAY_REGISTER_REJECTED"<<"different or unverifiable process"<<sender<<owner.value();
        return;
    }
    qInfo()<<"UNITYQT_TRAY_REGISTER_AUTHORIZED"<<sender<<owner.value()<<pid.value();
    addItem(service,path,owner.value(),pid.value());
}
bool TrayBackend::startExternal(const QString &owner)
{
    auto bus=QDBusConnection::sessionBus();
    auto *iface=bus.interface();
    if (!iface || !owner.startsWith(':')) return false;
    const QDBusReply<uint> uid=iface->serviceUid(owner);
    if (!uid.isValid() || uid.value()!=uint(getuid())) return false;
    m_externalOwner=owner;
    m_externalHost=QStringLiteral("org.kde.StatusNotifierHost-%1").arg(QCoreApplication::applicationPid());
    if (!bus.registerService(m_externalHost)) {m_externalOwner.clear();m_externalHost.clear();return false;}
    if (!bus.connect(owner,watcherPath,watcherName,"StatusNotifierItemRegistered",this,SLOT(externalItemRegistered(QString,QDBusMessage))) ||
        !bus.connect(owner,watcherPath,watcherName,"StatusNotifierItemUnregistered",this,SLOT(externalItemUnregistered(QString,QDBusMessage)))) {
        bus.disconnect(owner,watcherPath,watcherName,"StatusNotifierItemRegistered",this,SLOT(externalItemRegistered(QString,QDBusMessage)));
        bus.disconnect(owner,watcherPath,watcherName,"StatusNotifierItemUnregistered",this,SLOT(externalItemUnregistered(QString,QDBusMessage)));
        bus.unregisterService(m_externalHost);m_externalHost.clear();m_externalOwner.clear();return false;
    }
    m_watcher.addWatchedService(owner);
    auto reg=QDBusMessage::createMethodCall(owner,watcherPath,watcherName,"RegisterStatusNotifierHost");
    reg<<m_externalHost;
    auto *regReply=new QDBusPendingCallWatcher(bus.asyncCall(reg,1500),this);
    connect(regReply,&QDBusPendingCallWatcher::finished,this,[](QDBusPendingCallWatcher *w){
        if (w->isError()) qWarning()<<"UNITYQT_TRAY_EXTERNAL_HOST_FAILED"<<w->error().message();
        else qInfo()<<"UNITYQT_TRAY_EXTERNAL_HOST_REGISTERED";
        w->deleteLater();
    });
    auto get=QDBusMessage::createMethodCall(owner,watcherPath,"org.freedesktop.DBus.Properties","Get");
    get<<watcherName<<QStringLiteral("RegisteredStatusNotifierItems");
    auto *request=new QDBusPendingCallWatcher(bus.asyncCall(get,1500),this);
    connect(request,&QDBusPendingCallWatcher::finished,this,[this,owner](QDBusPendingCallWatcher *w){
        const auto reply=w->reply();w->deleteLater();
        if (owner!=m_externalOwner) return;
        if (reply.type()!=QDBusMessage::ReplyMessage || reply.arguments().size()!=1) {
            qWarning()<<"UNITYQT_TRAY_EXTERNAL_LIST_FAILED"<<reply.errorMessage();return;
        }
        const auto list=reply.arguments().first().value<QDBusVariant>().variant().toStringList();
        for (const auto &key:list) importExternal(key);
        qInfo()<<"UNITYQT_TRAY_EXTERNAL_ITEMS"<<list.size();
    });
    qInfo()<<"UNITYQT_TRAY_EXTERNAL_WATCHER"<<owner;
    return true;
}
void TrayBackend::externalItemRegistered(const QString &key,const QDBusMessage &message)
{
    if (message.service()==m_externalOwner) importExternal(key);
}
void TrayBackend::externalItemUnregistered(const QString &key,const QDBusMessage &message)
{
    if (message.service()==m_externalOwner) remove(key.contains('/')?key:key+QStringLiteral("/StatusNotifierItem"));
}
void TrayBackend::importExternal(const QString &key)
{
    if (m_externalOwner.isEmpty() || m_items.size()>=128 || key.size()>1024) return;
    const int slash=key.indexOf('/');
    const QString service=slash<0?key:key.left(slash);
    const QString path=slash<0?QStringLiteral("/StatusNotifierItem"):key.mid(slash);
    static const QRegularExpression pathPattern(QStringLiteral("^/(?:[A-Za-z0-9_]+(?:/[A-Za-z0-9_]+)*)?$"));
    if (service.isEmpty() || service.size()>255 || !pathPattern.match(path).hasMatch()) return;
    auto *iface=QDBusConnection::sessionBus().interface();
    if (!iface) return;
    const QDBusReply<QString> owner=iface->serviceOwner(service);
    if (!owner.isValid() || owner.value().isEmpty()) return;
    const QDBusReply<uint> pid=iface->servicePid(owner.value()),uid=iface->serviceUid(owner.value());
    if (!pid.isValid() || !pid.value() || !uid.isValid() || uid.value()!=uint(getuid())) return;
    addItem(service,path,owner.value(),pid.value());
}
void TrayBackend::addItem(const QString &service,const QString &path,const QString &owner,uint pid)
{
    const QString key=service+path;
    if (m_items.contains(key)) return;
    Item r;
    r.service=service;r.path=path;r.owner=owner;r.pid=pid;r.generation=++m_generation;
    // One registration per unique endpoint prevents duplicate signal hooks.
    for (const auto &item:m_items)
        if (item.owner==r.owner && item.path==r.path) return;
    if (!subscribe(r)) {
        qWarning()<<"UNITYQT_TRAY_SUBSCRIBE_FAILED"<<key;
        return;
    }
    m_items.insert(key,r);
    m_watcher.addWatchedService(r.owner);
    fetch(key);
}
void TrayBackend::remove(const QString &key)
{
    auto it=m_items.find(key);
    if (it==m_items.end()) return;
    const bool registered=it->registered;
    const QString owner=it->owner;
    unsubscribe(*it);
    m_items.erase(it);
    bool stillUsed=false;
    for (const auto &r:m_items) if (r.owner==owner) stillUsed=true;
    if (!stillUsed && owner!=m_externalOwner) m_watcher.removeWatchedService(owner);
    if (registered) {
        emit StatusNotifierItemUnregistered(key);
        emit itemsChanged();
        qInfo()<<"UNITYQT_TRAY_REMOVED"<<key;
    }
}
const TrayBackend::Item *TrayBackend::visibleItem(const QString &key) const
{
    const auto it=m_items.constFind(key);
    if ((!m_owned && m_externalOwner.isEmpty()) || it==m_items.cend() || !it->registered) return nullptr;
    const auto status=it->model.value("status").toString();
    return status=="Active" || status=="NeedsAttention" ? &it.value() : nullptr;
}
QVariantMap TrayBackend::menuEndpoint(const QString &key) const
{
    const auto *item=visibleItem(key);
    if (!item) return {};
    const auto path=item->model.value("menuPath").toString();
    if (path.isEmpty() || path=="/" || path=="/NO_DBUSMENU") return {};
    return {{"service",item->owner},{"path",path},{"generation",item->generation}};
}
bool TrayBackend::activate(const QString &key,int x,int y)
{
    const auto *item=visibleItem(key);
    return item && !item->model.value("menuOnly").toBool() &&
        dispatch(key,QStringLiteral("Activate"),{x,y});
}
bool TrayBackend::secondary(const QString &key,int x,int y)
{
    const auto *item=visibleItem(key);
    return item && !item->model.value("menuOnly").toBool() &&
        dispatch(key,QStringLiteral("SecondaryActivate"),{x,y});
}
bool TrayBackend::context(const QString &key,int x,int y)
{
    return dispatch(key,QStringLiteral("ContextMenu"),{x,y});
}
bool TrayBackend::scroll(const QString &key,int delta,const QString &orientation)
{
    if (delta==0 || delta < -12000 || delta > 12000 ||
        (orientation!="vertical" && orientation!="horizontal")) return false;
    return dispatch(key,QStringLiteral("Scroll"),{delta,orientation});
}
bool TrayBackend::dispatch(const QString &key,const QString &method,const QVariantList &args)
{
    const auto *item=visibleItem(key);
    if (!item) return false;
    auto msg=QDBusMessage::createMethodCall(item->owner,item->path,itemInterface,method);
    msg.setArguments(args);
    const int generation=item->generation;
    auto *watcher=new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(msg,1500),this);
    connect(watcher,&QDBusPendingCallWatcher::finished,this,[this,key,generation,method](QDBusPendingCallWatcher *w){
        const auto reply=w->reply();w->deleteLater();
        const auto *current=visibleItem(key);
        if (!current || current->generation!=generation) return;
        if (method=="Activate") {
            if (reply.type()==QDBusMessage::ReplyMessage)
                qInfo()<<"UNITYQT_TRAY_ACTIVATION_REPLY"<<key;
            else qWarning()<<"UNITYQT_TRAY_ACTIVATION_FAILED"<<key<<reply.errorMessage();
        } else if (reply.type()==QDBusMessage::ReplyMessage)
            qInfo()<<"UNITYQT_TRAY_ACTION_REPLY"<<method<<key;
        else qWarning()<<"UNITYQT_TRAY_ACTION_FAILED"<<method<<key<<reply.errorMessage();
    });
    return true;
}
bool TrayBackend::subscribe(const Item &item)
{
    auto bus=QDBusConnection::sessionBus();
    // Native KDE v6.29 signals plus the standard NewTitle signal. Match
    // the authenticated unique owner and exact object path.
    for (const auto &name:QStringList{"NewIcon","NewTitle","NewToolTip","NewMenu",
                                    "NewOverlayIcon","NewAttentionIcon"}) {
        if (!bus.connect(item.owner,item.path,itemInterface,name,
                         this,SLOT(itemChanged(QDBusMessage)))) {
            unsubscribe(item);
            return false;
        }
    }
    if (!bus.connect(item.owner,item.path,itemInterface,"NewStatus",
                     this,SLOT(itemStatusChanged(QString,QDBusMessage)))) {
        unsubscribe(item);
        return false;
    }
    return true;
}
void TrayBackend::unsubscribe(const Item &item)
{
    auto bus=QDBusConnection::sessionBus();
    for (const auto &name:QStringList{"NewIcon","NewTitle","NewToolTip","NewMenu",
                                    "NewOverlayIcon","NewAttentionIcon"})
        bus.disconnect(item.owner,item.path,itemInterface,name,
                       this,SLOT(itemChanged(QDBusMessage)));
    bus.disconnect(item.owner,item.path,itemInterface,"NewStatus",
                   this,SLOT(itemStatusChanged(QString,QDBusMessage)));
}
void TrayBackend::itemChanged(const QDBusMessage &message)
{
    for (auto it=m_items.begin();it!=m_items.end();++it) {
        if (it->owner!=message.service() || it->path!=message.path()) continue;
        qInfo()<<"UNITYQT_TRAY_SIGNAL"<<message.member()<<it.key();
        it->dirty=true;
        schedule(it.key());
        return;
    }
}
void TrayBackend::itemStatusChanged(const QString &status,const QDBusMessage &message)
{
    Q_UNUSED(status)
    itemChanged(message);
}
void TrayBackend::schedule(const QString &key)
{
    auto it=m_items.find(key);
    if (it==m_items.end() || it->pending || it->scheduled || !it->dirty) return;
    it->scheduled=true;
    const int generation=it->generation;
    // Coalesce bursts; if a signal arrives during GetAll, a trailing
    // refresh is scheduled when the request finishes.
    QTimer::singleShot(50,this,[this,key,generation]{
        auto it=m_items.find(key);
        if (it==m_items.end() || it->generation!=generation) return;
        it->scheduled=false;
        if (it->dirty) fetch(key);
    });
}
void TrayBackend::fetch(const QString &key)
{
    auto it=m_items.find(key);
    if (it==m_items.end() || it->pending) return;
    auto msg=QDBusMessage::createMethodCall(it->owner,it->path,
        "org.freedesktop.DBus.Properties","GetAll");
    msg<<itemInterface;
    const int generation=it->generation;
    it->pending=true;
    it->dirty=false;
    qInfo()<<"UNITYQT_TRAY_FETCH"<<key;
    auto *watcher=new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(msg,1500),this);
    connect(watcher,&QDBusPendingCallWatcher::finished,this,[this,key,generation](QDBusPendingCallWatcher *w){
        const auto reply=w->reply();w->deleteLater();
        auto it=m_items.find(key);
        if (it==m_items.end() || it->generation!=generation) return;
        it->pending=false;
        if (it->dirty) schedule(key);
        if (reply.type()!=QDBusMessage::ReplyMessage || reply.arguments().size()!=1) {
            qWarning()<<"UNITYQT_TRAY_PROPERTIES_FAILED"<<key<<reply.errorMessage();
            if (!it->registered) remove(key);
            return;
        }
        const auto props=qdbus_cast<QVariantMap>(reply.arguments().first());
        const QString status=props.value("Status").toString();
        if (status!="Active" && status!="Passive" && status!="NeedsAttention") {
            qWarning()<<"UNITYQT_TRAY_INVALID_STATUS"<<key<<status<<props.keys();
            if (!it->registered) remove(key);
            return;
        }
        QImage image=decodeIcon(props.value("IconPixmap"));
        QByteArray png;
        if (!image.isNull()) {
            QBuffer buffer(&png);buffer.open(QIODevice::WriteOnly);
            if (!image.save(&buffer,"PNG")) png.clear();
        }
        QString tooltipTitle,tooltipText;
        const auto tip=props.value("ToolTip");
        if (tip.userType()==qMetaTypeId<QDBusArgument>()) {
            const auto arg=tip.value<QDBusArgument>();
            if (arg.currentSignature()==QStringLiteral("(sa(iiay)ss)")) {
                QString icon;arg.beginStructure();arg>>icon;
                // Skip the optional image list: the panel already has its icon.
                arg.beginArray();
                while (!arg.atEnd()) {
                    int w,h;QByteArray bytes;
                    arg.beginStructure();arg>>w>>h>>bytes;arg.endStructure();
                }
                arg.endArray();arg>>tooltipTitle>>tooltipText;arg.endStructure();
            }
        }
        const auto menuPath=props.value("Menu").value<QDBusObjectPath>().path();
        const QVariantMap model{{"key",key},{"pid",it->pid},{"title",props.value("Title").toString()},
            {"menuPath",menuPath},{"tooltipTitle",tooltipTitle.left(512)},{"tooltipText",tooltipText.left(2048)},
            {"status",status},{"iconName",props.value("IconName").toString()},
            {"menuOnly",props.value("ItemIsMenu",false).toBool()},
            {"source",png.isEmpty()?QString():QStringLiteral("data:image/png;base64,")+QString::fromLatin1(png.toBase64())},
            {"iconWidth",image.width()},{"iconHeight",image.height()},
            {"iconCenter",image.isNull()?QString():image.pixelColor(image.width()/2,image.height()/2).name()}};
        const bool initial=!it->registered;
        const bool different=model!=it->model;
        it->registered=true;it->model=model;
        if (initial) {
            emit StatusNotifierItemRegistered(key);
            qInfo()<<"UNITYQT_TRAY_REGISTERED"<<key<<it->pid<<image.size()
                   <<"status"<<status<<"iconName"<<props.value("IconName")
                   <<"pixmap type"<<props.value("IconPixmap").typeName();
        }
        if (initial || different) emit itemsChanged();
    });
}
