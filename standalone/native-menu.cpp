#include "native-menu.h"
#include "menu-backend.h"
#include "tray-backend.h"
#include <QTimer>
#include <QMenu>
#include <QAction>
#include <QActionGroup>
#include <QIcon>
#include <QWindow>
#include <QScreen>
#include <QApplication>
#include <QStyle>
#include <QDebug>
#include <QSet>
#include <QHash>
#ifdef UNITYQT_RELEASE_RUNTIME
#include <KAuthorized>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusReply>
#include <QDBusPendingCallWatcher>
#include <QRegularExpression>
#endif

namespace {
QString mnemonic(const QString &label)
{
    QString result;
    for (qsizetype i=0;i<label.size();++i) {
        const auto ch=label.at(i);
        if (ch==u'&') result+=QStringLiteral("&&");
        else if (ch==u'_') {
            if (i+1<label.size() && label.at(i+1)==u'_') {result+=u'_';++i;}
            else if (i+1<label.size()) result+=u'&';
            else result+=u'_';
        } else result+=ch;
    }
    return result;
}
}
NativeMenu::NativeMenu(MenuBackend *backend,QWindow *panel):QObject(panel),m_backend(backend),m_panel(panel)
{
    connect(backend,&MenuBackend::changed,this,&NativeMenu::update);
}
NativeMenu::~NativeMenu() {delete m_root.data();}
QMenu *NativeMenu::root() const {return m_root.data();}
void NativeMenu::setPopupVisible(bool visible)
{
    if (m_popupVisible==visible) return;
    m_popupVisible=visible;
    emit popupStateChanged();
}
void NativeMenu::dismiss()
{
    if (m_root) m_root->close();
    setPopupVisible(false);
}
bool NativeMenu::openAt(int key,int menuId,int x)
{
    const int generation=m_backend->generation();
    const QList<int> path{menuId};
    const auto row=m_backend->node(key,generation,path);
    if (row.isEmpty() || !row.value("submenu").toBool() || !m_panel->isVisible()) return false;
    if (m_root && m_root->isVisible() && key==m_key && menuId==m_top && generation==m_generation) {
        dismiss();return true;
    }
    if (m_root) {m_root->close();m_root->deleteLater();}
    m_key=key;m_generation=generation;m_top=menuId;
    auto *menu=new QMenu;
    m_root=menu;
    menu->setScreen(m_panel->screen());
    menu->winId();
    menu->windowHandle()->setTransientParent(m_panel);
    bindMenu(menu,path);
    connect(menu,&QMenu::aboutToShow,this,[this,menu]{
        if (m_root==menu) setPopupVisible(true);
    });
    connect(menu,&QMenu::aboutToHide,this,[this,menu]{
        if (m_root==menu) setPopupVisible(false);
    });
    syncMenu(menu,row.value("children").toList(),path);
    menu->popup(m_panel->mapToGlobal(QPoint(x,m_panel->height())));
    qInfo()<<"UNITYQT_NATIVE_MENU_STYLE"<<menu->style()->objectName()<<menu->metaObject()->className()
           <<"platform"<<QGuiApplication::platformName()<<"screen"<<m_panel->screen()->name();
    const bool visible=menu->isVisible();
    setPopupVisible(visible);
    if (visible && m_backend->isGlobalMenu())
        qInfo()<<"UNITYQT_GLOBAL_MENU_OPEN"<<key<<menuId;
    return visible;
}
void NativeMenu::bindMenu(QMenu *menu,const QList<int> &path)
{
    const int key=m_key,generation=m_generation;
    connect(menu,&QMenu::aboutToShow,this,[this,key,generation,path]{
        m_backend->preparePath(key,generation,path);
    });
    connect(menu,&QMenu::aboutToHide,this,[this,key,generation,path]{
        m_backend->closePath(key,generation,path);
    });
}
void NativeMenu::syncMenu(QMenu *menu,const QVariantList &rows,const QList<int> &path)
{
    // Keep existing native objects and selection across property refreshes.
    QHash<int,QAction*> previous;
    for (auto *a:menu->actions()) previous.insert(a->data().toInt(),a);
    QSet<int> seen;
    QActionGroup *radioGroup=nullptr;
    const int key=m_key,generation=m_generation;
    QList<QAction*> order;
    for (const auto &v:rows) {
        const auto row=v.toMap();
        const int id=row.value("id").toInt();
        if (seen.contains(id)) continue;
        seen.insert(id);
        const bool submenu=row.value("submenu").toBool(), separator=row.value("separator").toBool();
        QList<int> actionPath=path;actionPath.append(id);
        QAction *action=previous.take(id);
        if (action && (bool(action->menu())!=submenu || action->isSeparator()!=separator)) {
            menu->removeAction(action);
            if (action->menu()) {action->menu()->close();action->menu()->deleteLater();}
            else action->deleteLater();
            action=nullptr;
        }
        if (!action) {
            if (submenu) {
                auto *sub=new QMenu(menu);
                bindMenu(sub,actionPath);
                action=sub->menuAction();
            } else {
                action=new QAction(menu);
                if (!separator) connect(action,&QAction::triggered,this,[this,key,generation,actionPath]{
                    m_backend->clickPath(key,generation,actionPath);
                });
            }
            action->setData(id);
            menu->addAction(action);
        }
        action->setSeparator(separator);
        action->setText(mnemonic(row.value("label").toString()));
        action->setVisible(row.value("visible").toBool());
        action->setEnabled(row.value("enabled").toBool());
        const QString toggle=row.value("toggleType").toString();
        const bool radio=toggle==QStringLiteral("radio");
        const bool check=radio || toggle==QStringLiteral("checkmark");
        if (radio) {
            if (!radioGroup) {
                radioGroup=action->actionGroup();
                if (!radioGroup) radioGroup=new QActionGroup(menu);
                radioGroup->setExclusive(true);
            }
            if (action->actionGroup()!=radioGroup) radioGroup->addAction(action);
        } else {
            radioGroup=nullptr;
            if (auto *group=action->actionGroup()) group->removeAction(action);
        }
        action->setCheckable(check);
        if (check) action->setChecked(row.value("toggleState").toInt()==1);
        const QString iconName=row.value("iconName").toString();
        const QIcon icon=iconName.isEmpty()?QIcon():QIcon::fromTheme(iconName);
        if (action->icon().name()!=icon.name()) action->setIcon(icon);
        if (submenu) syncMenu(action->menu(),row.value("children").toList(),actionPath);
        order.append(action);
    }
    for (auto *action:previous) {
        menu->removeAction(action);
        if (action->menu()) {action->menu()->close();action->menu()->deleteLater();}
        else action->deleteLater();
    }
    if (menu->actions()!=order)
        for (auto *action:order) {menu->removeAction(action);menu->addAction(action);}
}
void NativeMenu::update()
{
    if (!m_root || !m_root->isVisible()) return;
    const QList<int> path{m_top};
    const auto row=m_backend->node(m_key,m_generation,path);
    if (row.isEmpty() || !row.value("submenu").toBool()) {dismiss();return;}
    syncMenu(m_root,row.value("children").toList(),path);
}

TrayMenu::TrayMenu(TrayBackend *tray,QWindow *panel):QObject(panel),m_tray(tray),m_panel(panel),
    m_backend(new MenuBackend(nullptr,this)),m_native(new NativeMenu(m_backend,panel))
{
    m_native->setParent(this);
    connect(m_backend,&MenuBackend::changed,this,&TrayMenu::update);
    connect(m_tray,&TrayBackend::itemsChanged,this,[this]{
        if (!m_key.isEmpty() && m_tray->menuEndpoint(m_key)!=m_endpoint) reset();
    });
}
TrayMenu::~TrayMenu() {delete m_native;}
QMenu *TrayMenu::root() const {return m_native->root();}
void TrayMenu::reset()
{
    m_waiting=false;m_key.clear();m_endpoint.clear();
    m_native->dismiss();
    m_backend->selectEndpoint(-1,QString(),QString());
}
bool TrayMenu::openAt(const QString &key,int x)
{
    const auto endpoint=m_tray->menuEndpoint(key);
    if (key==m_key && (m_waiting || (root() && root()->isVisible()))) {reset();return true;}
    reset();
    if (endpoint.isEmpty()) {
        const auto pos=m_panel->mapToGlobal(QPoint(x,m_panel->height()));
        // Exporters without D-BusMenu own their own ContextMenu presentation.
        return m_tray->context(key,pos.x(),pos.y());
    }
    m_key=key;m_endpoint=endpoint;m_anchor=x;m_waiting=true;
    m_backend->selectEndpoint(endpoint.value("generation").toInt(),
        endpoint.value("service").toString(),endpoint.value("path").toString());
    const int generation=m_backend->generation();
    QTimer::singleShot(1800,this,[this,generation]{
        if (m_waiting && m_backend->generation()==generation) {
            qWarning()<<"UNITYQT_TRAY_MENU_TIMEOUT";reset();
        }
    });
    return true;
}
void TrayMenu::update()
{
    if (!m_waiting || m_backend->menus().isEmpty()) return;
    if (m_tray->menuEndpoint(m_key)!=m_endpoint) {reset();return;}
    m_waiting=false;
    const int generation=m_backend->generation();
    if (!m_native->openAt(m_endpoint.value("generation").toInt(),0,m_anchor)) {
        reset();return;
    }
    connect(root(),&QMenu::aboutToHide,this,[this,generation]{
        // QMenu may emit aboutToHide before QAction::triggered. Do not
        // invalidate the exporter until native action delivery completes.
        QTimer::singleShot(0,this,[this,generation]{
            if (generation==m_backend->generation() && (!root() || !root()->isVisible())) reset();
        });
    });
    qInfo()<<"UNITYQT_TRAY_NATIVE_MENU_OPEN"<<m_key;
}

namespace {
struct SessionAction {const char *id;const char *label;const char *icon;};
constexpr SessionAction sessionActions[]={
    {"lock","Lock Screen","system-lock-screen"},
    {"switch","Switch User…","system-switch-user"},
    {"logout","Log Out…","system-log-out"},
    {"suspend","Suspend","system-suspend"},
    {"restart","Restart…","system-reboot"},
    {"shutdown","Shut Down…","system-shutdown"}
};
}
SessionMenu::SessionMenu(QWindow *panel,const QStringList &available,bool qualification,bool nativeActions)
    :QObject(panel),m_panel(panel),m_available(available),m_qualification(qualification),m_nativeActions(nativeActions)
{}
SessionMenu::~SessionMenu() {delete m_menu.data();}
QMenu *SessionMenu::root() const {return m_menu.data();}
#ifdef UNITYQT_RELEASE_RUNTIME
namespace {
bool serviceKnown(const QDBusConnection &bus,const QString &name)
{
    auto *iface=bus.interface();
    if (!iface) return false;
    const QDBusReply<bool> registered=iface->isServiceRegistered(name);
    if (registered.isValid() && registered.value()) return true;
    auto message=QDBusMessage::createMethodCall("org.freedesktop.DBus","/org/freedesktop/DBus",
                                               "org.freedesktop.DBus","ListActivatableNames");
    const QDBusReply<QStringList> activatable=bus.call(message,QDBus::Block,500);
    return activatable.isValid() && activatable.value().contains(name);
}
bool logindCan(const QString &method)
{
    auto bus=QDBusConnection::systemBus();
    auto message=QDBusMessage::createMethodCall("org.freedesktop.login1","/org/freedesktop/login1",
                                               "org.freedesktop.login1.Manager",method);
    const QDBusReply<QString> reply=bus.call(message,QDBus::Block,500);
    // Conservative subset of KDE's policy: unavailable/inhibited is disabled.
    return reply.isValid() && (reply.value()=="yes" || reply.value()=="challenge");
}
bool nativeAllowed(const QString &id)
{
    const auto bus=QDBusConnection::sessionBus();
    if (id=="lock" || id=="switch") {
        if (!KAuthorized::authorizeAction("lock_screen") || !serviceKnown(bus,"org.freedesktop.ScreenSaver")) return false;
        if (id=="lock") return true;
        const auto seat=qEnvironmentVariable("XDG_SEAT_PATH");
        return KAuthorized::authorizeAction("start_new_session") &&
            QRegularExpression("^/org/freedesktop/DisplayManager/Seat[A-Za-z0-9_]+$").match(seat).hasMatch() &&
            serviceKnown(QDBusConnection::systemBus(),"org.freedesktop.DisplayManager");
    }
    if (id=="suspend") return logindCan("CanSuspend");
    if (id!="logout" && id!="restart" && id!="shutdown") return false;
    if (!KAuthorized::authorizeAction("logout") || !KAuthorized::authorize("logout") ||
        !serviceKnown(bus,"org.kde.LogoutPrompt")) return false;
    return id=="logout" || logindCan(id=="restart"?"CanReboot":"CanPowerOff");
}
}
#endif
bool SessionMenu::request(const QString &id)
{
#ifdef UNITYQT_RELEASE_RUNTIME
    if (m_nativeActions) {
        if (!nativeAllowed(id)) return false;
        auto bus=QDBusConnection::sessionBus();
        QDBusMessage message;
        if (id=="lock" || id=="switch")
            message=QDBusMessage::createMethodCall("org.freedesktop.ScreenSaver","/ScreenSaver","org.freedesktop.ScreenSaver","Lock");
        else if (id=="suspend") {
            bus=QDBusConnection::systemBus();
            message=QDBusMessage::createMethodCall("org.freedesktop.login1","/org/freedesktop/login1","org.freedesktop.login1.Manager","Suspend");
            message<<true;
        } else {
            // Always use KDE confirmation prompts; never send raw reboot/poweroff.
            const QString method=id=="logout"?"promptLogout":id=="restart"?"promptReboot":"promptShutDown";
            message=QDBusMessage::createMethodCall("org.kde.LogoutPrompt","/LogoutPrompt","org.kde.LogoutPrompt",method);
        }
        auto *watcher=new QDBusPendingCallWatcher(bus.asyncCall(message,5000),this);
        connect(watcher,&QDBusPendingCallWatcher::finished,this,[id](QDBusPendingCallWatcher *w){
            const bool ok=!w->isError();
            if (!ok) qWarning()<<"UNITYQT_SESSION_NATIVE_FAILED"<<id<<w->error().message();
            w->deleteLater();
            if (ok && id=="switch") {
                auto message=QDBusMessage::createMethodCall("org.freedesktop.DisplayManager",
                    qEnvironmentVariable("XDG_SEAT_PATH"),"org.freedesktop.DisplayManager.Seat","SwitchToGreeter");
                QDBusConnection::systemBus().asyncCall(message,5000);
            }
        });
        return true;
    }
#endif
    if (!m_qualification || !m_available.contains(id) ||
        qgetenv("DBUS_SESSION_BUS_ADDRESS").isEmpty() ||
        qgetenv("DBUS_SESSION_BUS_ADDRESS")==qgetenv("UNITY_HOST_BUS") ||
        !qEnvironmentVariableIsSet("UNITY_HOST_BUS") ||
        qEnvironmentVariable("UNITYQT_SESSION_CONTROLS_GATE")!="1") return false;
    for (const auto &action:sessionActions) {
        if (id==QLatin1String(action.id)) {
            m_dispatched.append(id);
            qInfo()<<"UNITYQT_SESSION_INTERCEPTED"<<id;
            return true;
        }
    }
    return false;
}
bool SessionMenu::openAt(int x)
{
    if (!m_panel->isVisible()) return false;
#ifndef UNITYQT_RELEASE_RUNTIME
    if (!m_qualification) return false;
#endif
    if (m_menu && m_menu->isVisible()) {m_menu->close();return true;}
    if (m_menu) m_menu->deleteLater();
    auto *menu=new QMenu;
    m_menu=menu;
    menu->setScreen(m_panel->screen());
    menu->winId();
    menu->windowHandle()->setTransientParent(m_panel);
    for (const auto &entry:sessionActions) {
        const QString id=QString::fromLatin1(entry.id);
        auto *action=menu->addAction(QIcon::fromTheme(QString::fromLatin1(entry.icon)),tr(entry.label));
        action->setData(id);
        bool enabled=m_available.contains(id);
#ifdef UNITYQT_RELEASE_RUNTIME
        enabled=m_nativeActions && nativeAllowed(id);
#endif
        action->setEnabled(enabled);
        connect(action,&QAction::triggered,this,[this,id]{request(id);});
    }
    menu->popup(m_panel->mapToGlobal(QPoint(x,m_panel->height())));
    return menu->isVisible();
}
