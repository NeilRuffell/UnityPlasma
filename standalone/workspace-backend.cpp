#include "workspace-backend.h"
#include <QDBusConnection>
#include <QDBusArgument>
#include <QDBusVariant>
#include <QDBusPendingCallWatcher>
#include <QVariantMap>
#include <QSet>
#include <QMenu>
#include <QActionGroup>
#include <QAction>
#include <QStringList>
#include <QWindow>
#include <QScreen>
#include <QDebug>
#include <algorithm>

namespace {
const QString service=QStringLiteral("org.kde.KWin");
const QString path=QStringLiteral("/VirtualDesktopManager");
const QString interface=QStringLiteral("org.kde.KWin.VirtualDesktopManager");
const QString properties=QStringLiteral("org.freedesktop.DBus.Properties");
QVariant unwrap(const QVariant &value)
{
    return value.userType()==qMetaTypeId<QDBusVariant>() ? value.value<QDBusVariant>().variant() : value;
}
QVariantList decodeDesktops(const QVariant &value)
{
    const auto raw=unwrap(value);
    if (raw.userType()!=qMetaTypeId<QDBusArgument>()) return {};
    const auto arg=raw.value<QDBusArgument>();
    const auto signature=arg.currentSignature();
    const bool unsignedPosition=signature==QStringLiteral("a(uss)");
    if (!unsignedPosition && signature!=QStringLiteral("a(iss)")) {
        qWarning()<<"UNITYQT_WORKSPACE_SIGNATURE_UNSUPPORTED"<<signature;
        return {};
    }
    QVariantList result;
    QSet<QString> ids;
    arg.beginArray();
    while (!arg.atEnd()) {
        int position=-1;
        QString id,name;
        arg.beginStructure();
        if (unsignedPosition) {
            uint value=0;
            arg>>value;
            if (value<64) position=int(value);
        } else arg>>position;
        arg>>id>>name;
        arg.endStructure();
        if (position<0 || position>=64 || id.isEmpty() || ids.contains(id) || result.size()>=64) return {};
        ids.insert(id);
        result.append(QVariantMap{{"position",position},{"id",id},{"name",name}});
    }
    arg.endArray();
    std::sort(result.begin(),result.end(),[](const QVariant &a,const QVariant &b){
        return a.toMap().value("position").toInt()<b.toMap().value("position").toInt();
    });
    return result;
}
}
WorkspaceBackend::WorkspaceBackend(QObject *parent):QObject(parent)
{
    m_timer.setSingleShot(true);
    m_timer.setInterval(50);
    connect(&m_timer,&QTimer::timeout,this,&WorkspaceBackend::refresh);
    auto bus=QDBusConnection::sessionBus();
    for (const auto &name:QStringList{"currentChanged","countChanged","desktopDataChanged","desktopCreated","desktopRemoved","navigationWrappingAroundChanged"})
        if (!bus.connect(service,path,interface,name,this,SLOT(signalReceived(QDBusMessage))))
            qWarning()<<"UNITYQT_WORKSPACE_SIGNAL_UNAVAILABLE"<<name;
    schedule();
}
void WorkspaceBackend::signalReceived(const QDBusMessage &message)
{
    // Close transient shell UI promptly on the native switch signal, rather than
    // wait for the debounced snapshot or depend on the input method used.
    if (message.member()==QStringLiteral("currentChanged")) emit currentDesktopChanged();
    schedule();
}
void WorkspaceBackend::schedule()
{
    m_dirty=true;
    if (!m_pending && !m_timer.isActive()) m_timer.start();
}
void WorkspaceBackend::refresh()
{
    if (m_pending || !m_dirty) return;
    m_pending=true;m_dirty=false;
    auto msg=QDBusMessage::createMethodCall(service,path,properties,"GetAll");
    msg.setAutoStartService(false);
    msg<<interface;
    auto *watcher=new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(msg,1500),this);
    connect(watcher,&QDBusPendingCallWatcher::finished,this,[this](QDBusPendingCallWatcher *w){
        const auto reply=w->reply();w->deleteLater();m_pending=false;
        QVariantList next;
        QString current;
        bool wrap=false;
        if (reply.type()==QDBusMessage::ReplyMessage && reply.arguments().size()==1) {
            const auto map=qdbus_cast<QVariantMap>(reply.arguments().first());
            next=decodeDesktops(map.value("desktops"));
            current=unwrap(map.value("current")).toString();
            wrap=unwrap(map.value("navigationWrappingAround")).toBool();
            if (std::none_of(next.begin(),next.end(),[&](const QVariant &row){
                return row.toMap().value("id").toString()==current;
            })) {
                qWarning()<<"UNITYQT_WORKSPACE_DATA_INVALID";
                next.clear();current.clear();
            }
        } else qWarning()<<"UNITYQT_WORKSPACE_READ_FAILED"<<reply.errorMessage();
        if (!m_mutating && m_queued.isEmpty()) m_navTarget.clear();
        if (wrap!=m_wrap) {
            m_wrap=wrap;
            qInfo()<<"UNITYQT_WORKSPACE_WRAP"<<m_wrap;
            emit changed();
        }
        if (next!=m_desktops || current!=m_current) {
            const bool switched=!m_current.isEmpty() && !current.isEmpty() && current!=m_current;
            m_desktops=next;m_current=current;
            if (switched) emit currentDesktopChanged();
            qInfo()<<"UNITYQT_WORKSPACE_STATE"<<m_desktops.size()<<currentNumber();
            emit changed();
        }
        if (m_dirty && !m_timer.isActive()) m_timer.start();
    });
}
int WorkspaceBackend::currentNumber() const
{
    for (const auto &v:m_desktops) {
        const auto row=v.toMap();
        if (row.value("id").toString()==m_current) return row.value("position").toInt()+1;
    }
    return 0;
}
QString WorkspaceBackend::currentName() const
{
    for (const auto &v:m_desktops) {
        const auto row=v.toMap();
        if (row.value("id").toString()==m_current) return row.value("name").toString();
    }
    return {};
}
void WorkspaceBackend::mutate(QDBusMessage message,const QString &operation)
{
    if (m_mutating || !available()) return;
    m_mutating=true;
    message.setAutoStartService(false);
    auto *watcher=new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(message,1500),this);
    connect(watcher,&QDBusPendingCallWatcher::finished,this,[this,operation](QDBusPendingCallWatcher *w){
        const auto reply=w->reply();w->deleteLater();m_mutating=false;
        if (reply.type()==QDBusMessage::ReplyMessage)
            qInfo()<<"UNITYQT_WORKSPACE_ACTION"<<operation;
        else {
            qWarning()<<"UNITYQT_WORKSPACE_ACTION_FAILED"<<operation<<reply.errorMessage();
            m_queued.clear();m_navTarget.clear();
        }
        if (!m_queued.isEmpty()) {
            const auto id=m_queued;m_queued.clear();
            requestSwitch(id);
        }
        schedule();
    });
}
void WorkspaceBackend::select(const QString &id)
{
    if (id==m_current || std::none_of(m_desktops.begin(),m_desktops.end(),[&](const QVariant &v){
        return v.toMap().value("id").toString()==id;
    })) return;
    requestSwitch(id);
}
void WorkspaceBackend::requestSwitch(const QString &id)
{
    auto msg=QDBusMessage::createMethodCall(service,path,properties,"Set");
    msg<<interface<<QStringLiteral("current")<<QVariant::fromValue(QDBusVariant(id));
    mutate(msg,QStringLiteral("switch"));
}
QString WorkspaceBackend::navigationTarget(const QVariantList &desktops,const QString &from,int step,bool wrap)
{
    const int count=desktops.size();
    if (count<2 || step==0) return {};
    int index=-1;
    for (int i=0;i<count;++i)
        if (desktops.at(i).toMap().value("id").toString()==from) {index=i;break;}
    if (index<0) return {};
    int target=index+(step>0?1:-1);
    if (target<0 || target>=count) {
        if (!wrap) return {};
        target=(target+count)%count;
    }
    return desktops.at(target).toMap().value("id").toString();
}
void WorkspaceBackend::navigate(int step)
{
    const auto from=m_navTarget.isEmpty()?m_current:m_navTarget;
    const auto target=navigationTarget(m_desktops,from,step,m_wrap);
    if (target.isEmpty()) {
        qInfo()<<"UNITYQT_WORKSPACE_NAVIGATE"<<step<<"none"<<m_desktops.size()<<m_wrap;
        return;
    }
    qInfo()<<"UNITYQT_WORKSPACE_NAVIGATE"<<step<<"to"<<target;
    m_navTarget=target;
    if (m_mutating) m_queued=target;
    else requestSwitch(target);
}
void WorkspaceBackend::add()
{
    if (!canAdd()) return;
    auto msg=QDBusMessage::createMethodCall(service,path,interface,"createDesktop");
    msg<<uint(m_desktops.size())<<QString();
    mutate(msg,QStringLiteral("add"));
}
WorkspaceMenu::WorkspaceMenu(WorkspaceBackend *backend,QWindow *launcher)
    :QObject(launcher),m_backend(backend),m_launcher(launcher)
{
    connect(backend,&WorkspaceBackend::changed,this,[this]{if (m_menu) m_menu->close();});
}
WorkspaceMenu::~WorkspaceMenu() {delete m_menu.data();}
bool WorkspaceMenu::openAt(int y)
{
    if (!m_backend->available() || !m_launcher->isVisible()) return false;
    if (m_menu && m_menu->isVisible()) {m_menu->close();return true;}
    delete m_menu.data();
    auto *menu=new QMenu;
    m_menu=menu;
    menu->setScreen(m_launcher->screen());
    menu->winId();
    menu->windowHandle()->setTransientParent(m_launcher);
    auto *group=new QActionGroup(menu);
    group->setExclusive(true);
    for (const auto &v:m_backend->desktops()) {
        const auto row=v.toMap();
        const auto id=row.value("id").toString();
        const int number=row.value("position").toInt()+1;
        QString name=row.value("name").toString();
        if (name.isEmpty()) name=tr("Workspace %1").arg(number);
        name.replace(u'&',QStringLiteral("&&"));
        auto *action=menu->addAction(name);
        action->setCheckable(true);
        action->setChecked(id==m_backend->current());
        group->addAction(action);
        connect(action,&QAction::triggered,this,[this,id]{m_backend->select(id);});
    }
    menu->addSeparator();
    auto *add=menu->addAction(tr("Add Workspace"));
    add->setEnabled(m_backend->canAdd());
    connect(add,&QAction::triggered,m_backend,&WorkspaceBackend::add);
    menu->popup(m_launcher->mapToGlobal(QPoint(m_launcher->width(),y)));
    return menu->isVisible();
}
