#include "tray-backend.h"
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusArgument>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusReply>
#include <QImage>
#include <QBuffer>
#include <QtEndian>
#include <QDebug>
#include <QRegularExpression>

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
    });
    connect(&m_timer,&QTimer::timeout,this,&TrayBackend::refresh);
}
TrayBackend::~TrayBackend()
{
    m_timer.stop();
    if (m_owned) {
        auto bus=QDBusConnection::sessionBus();
        bus.unregisterService(watcherName);
        bus.unregisterObject(watcherPath);
    }
}
bool TrayBackend::start()
{
    const auto address=qgetenv("DBUS_SESSION_BUS_ADDRESS");
    if (address.isEmpty() || !qEnvironmentVariableIsSet("UNITY_HOST_BUS")
        || address==qgetenv("UNITY_HOST_BUS")) return false;
    auto bus=QDBusConnection::sessionBus();
    auto *iface=bus.interface();
    if (!iface) return false;
    const QDBusReply<bool> owned=iface->isServiceRegistered(watcherName);
    if (!owned.isValid() || owned.value()) return false;
    if (!bus.registerObject(watcherPath,this,QDBusConnection::ExportScriptableSlots|
        QDBusConnection::ExportScriptableSignals|QDBusConnection::ExportScriptableProperties)) return false;
    if (!bus.registerService(watcherName)) {
        bus.unregisterObject(watcherPath);return false;
    }
    m_owned=true;
    emit StatusNotifierHostRegistered();
    // Qualification-only refresh while items exist; production signals pending.
    m_timer.start(500);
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
    const QString key=service+path;
    if (m_items.contains(key)) return;
    Item r;
    r.service=service;r.path=path;r.owner=owner.value();r.pid=pid.value();r.generation=++m_generation;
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
    m_items.erase(it);
    bool stillUsed=false;
    for (const auto &r:m_items) if (r.owner==owner) stillUsed=true;
    if (!stillUsed) m_watcher.removeWatchedService(owner);
    if (registered) {
        emit StatusNotifierItemUnregistered(key);
        emit itemsChanged();
        qInfo()<<"UNITYQT_TRAY_REMOVED"<<key;
    }
}
bool TrayBackend::activate(const QString &key,int x,int y)
{
    // Resolve only an existing, registered, visible item. Never accept a
    // caller-supplied D-Bus destination or retarget a reused well-known name.
    const auto it=m_items.constFind(key);
    if (!m_owned || it==m_items.cend() || !it->registered ||
        it->model.value("menuOnly").toBool()) return false;
    const auto status=it->model.value("status").toString();
    if (status!="Active" && status!="NeedsAttention") return false;
    auto msg=QDBusMessage::createMethodCall(it->owner,it->path,itemInterface,
        QStringLiteral("Activate"));
    msg<<x<<y;
    auto *watcher=new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(msg,1500),this);
    connect(watcher,&QDBusPendingCallWatcher::finished,this,[key](QDBusPendingCallWatcher *w){
        const auto reply=w->reply();w->deleteLater();
        if (reply.type()==QDBusMessage::ReplyMessage)
            qInfo()<<"UNITYQT_TRAY_ACTIVATION_REPLY"<<key;
        else qWarning()<<"UNITYQT_TRAY_ACTIVATION_FAILED"<<key<<reply.errorMessage();
    });
    return true;
}
void TrayBackend::refresh()
{
    for (const auto &key:m_items.keys()) fetch(key);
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
    auto *watcher=new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(msg,1500),this);
    connect(watcher,&QDBusPendingCallWatcher::finished,this,[this,key,generation](QDBusPendingCallWatcher *w){
        const auto reply=w->reply();w->deleteLater();
        auto it=m_items.find(key);
        if (it==m_items.end() || it->generation!=generation) return;
        it->pending=false;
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
        const QVariantMap model{{"key",key},{"pid",it->pid},{"title",props.value("Title").toString()},
            {"status",status},{"iconName",props.value("IconName").toString()},
            {"menuOnly",props.value("ItemIsMenu",false).toBool()},
            {"source",png.isEmpty()?QString():QStringLiteral("data:image/png;base64,")+QString::fromLatin1(png.toBase64())},
            {"iconWidth",image.width()},{"iconHeight",image.height()}};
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
