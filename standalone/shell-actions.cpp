#include "shell-actions.h"
#include <QAction>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusReply>
#include <QDebug>
#include <QKeySequence>
#include <QVariant>
#include <QList>
#include <utility>
#ifdef UNITYQT_HAVE_GLOBAL_ACCEL
#include <KGlobalAccel>
#include <KConfig>
#include <KConfigGroup>
#include <QStringList>
#endif

ShellActions::ShellActions(std::function<bool()> toggle,std::function<bool()> hud,QObject *parent)
    :QObject(parent),m_toggle(std::move(toggle)),m_hud(std::move(hud))
{
    auto bus=QDBusConnection::sessionBus();
    const QString service=QStringLiteral("org.unityqt.Shell");
    const QString path=QStringLiteral("/Shell");
    if (bus.registerService(service)) {
        m_dbusRegistered=bus.registerObject(path,this,QDBusConnection::ExportScriptableSlots);
        if (!m_dbusRegistered) bus.unregisterService(service);
    }
    qInfo()<<"UNITYQT_DASH_DBUS"<<m_dbusRegistered;
#ifdef UNITYQT_HAVE_GLOBAL_ACCEL
    auto *interface=bus.interface();
    const QDBusReply<bool> serviceReady=interface ? interface->isServiceRegistered(QStringLiteral("org.kde.kglobalaccel")) : QDBusReply<bool>();
    if (!serviceReady.isValid() || !serviceReady.value()) {
        qWarning()<<"UNITYQT_DASH_SHORTCUT_SERVICE_UNAVAILABLE";
        return;
    }
    // UnityQt replaces the desktop shell only in the selected native session.
    // Reuse the normal Plasma launcher action, not a second shortcut identity.
    const QDBusReply<bool> plasmaPresent=interface->isServiceRegistered(QStringLiteral("org.kde.plasmashell"));
    if (!plasmaPresent.isValid() || plasmaPresent.value()) {
        qWarning()<<"UNITYQT_DASH_SHORTCUT_PLASMA_PRESENT";
        return;
    }
    const QString component=QStringLiteral("plasmashell");
    const QString actionId=QStringLiteral("activate application launcher");
    // Retain the existing component and action display names, including localization.
    KConfig config(QStringLiteral("kglobalshortcutsrc"),KConfig::NoGlobals);
    const KConfigGroup group(&config,component);
    const auto entry=group.readEntry(actionId,QStringList{});
    const auto label=entry.size()>=3 && !entry.at(2).isEmpty()
        ? entry.at(2) : QStringLiteral("Activate Application Launcher");
    m_action=new QAction(label,this);
    m_action->setObjectName(actionId);
    m_action->setProperty("componentName",component);
    m_action->setProperty("componentDisplayName",group.readEntry("_k_friendly_name",QStringLiteral("Plasma")));
    m_action->setAutoRepeat(false);
    connect(m_action,&QAction::triggered,this,[this]{this->toggle("shortcut");});
    const QList<QKeySequence> defaults{
        QKeySequence(Qt::Key_Meta),
        QKeySequence(Qt::ALT | Qt::Key_F1)
    };
    auto *accel=KGlobalAccel::self();
    // Autoloading preserves any saved user assignment (including disabled).
    // Do not unregister the inherited action, steal a key or edit kwinrc.
    const bool registered=group.hasKey(actionId)
        ? accel->setShortcut(m_action,defaults,KGlobalAccel::Autoloading)
        : KGlobalAccel::setGlobalShortcut(m_action,defaults);
    if (registered) {
        const auto assigned=accel->shortcut(m_action);
        QStringList names;
        for (const auto &sequence:assigned) {
            if (sequence.isEmpty()) continue;
            names<<(sequence==defaults.front() ? QStringLiteral("Meta") : sequence.toString(QKeySequence::PortableText));
        }
        m_shortcut=names.contains(QStringLiteral("Meta")) ? QStringLiteral("Meta") : names.value(0);
        qInfo()<<"UNITYQT_DASH_SHORTCUT_NATIVE_ACTION"<<component<<actionId<<names;
    }
    if (m_shortcut.isEmpty()) qWarning()<<"UNITYQT_DASH_SHORTCUT_UNAVAILABLE";
    else qInfo()<<"UNITYQT_DASH_SHORTCUT"<<m_shortcut;
    // HUD is a new action, with its own standard configurable KDE shortcut.
    // A tap of Alt is requested only when available; never steal an existing key.
    const QString hudComponent=QStringLiteral("unityqt-shell");
    const QString hudId=QStringLiteral("SearchApplicationMenus");
    const QKeySequence alt(Qt::Key_Alt);
    const QList<QKeySequence> hudDefault=KGlobalAccel::isGlobalShortcutAvailable(alt,hudComponent)
        ? QList<QKeySequence>{alt} : QList<QKeySequence>{};
    m_hudAction=new QAction(tr("Search Application Menus"),this);
    m_hudAction->setObjectName(hudId);
    m_hudAction->setProperty("componentName",hudComponent);
    m_hudAction->setProperty("componentDisplayName",QStringLiteral("UnityQt"));
    m_hudAction->setAutoRepeat(false);
    connect(m_hudAction,&QAction::triggered,this,[this]{toggleHud("shortcut");});
    if (accel->setShortcut(m_hudAction,hudDefault,KGlobalAccel::Autoloading)) {
        const auto configured=accel->shortcut(m_hudAction);
        if (!configured.isEmpty() && !configured.front().isEmpty())
            m_hudShortcut=configured.front()==alt ? QStringLiteral("Alt") : configured.front().toString(QKeySequence::PortableText);
    }
    qInfo()<<"UNITYQT_HUD_SHORTCUT"<<m_hudShortcut;

#else
    qWarning()<<"UNITYQT_DASH_SHORTCUT_SDK_UNAVAILABLE";
#endif
}

ShellActions::~ShellActions()
{
#ifdef UNITYQT_HAVE_GLOBAL_ACCEL
    // QAction destruction marks the existing launcher action inactive.
    // removeAllShortcuts would erase the user's persistent Plasma binding.
    delete m_action;
    m_action=nullptr;
    delete m_hudAction;
    m_hudAction=nullptr;
#endif
    if (m_dbusRegistered) {
        auto bus=QDBusConnection::sessionBus();
        bus.unregisterObject(QStringLiteral("/Shell"));
        bus.unregisterService(QStringLiteral("org.unityqt.Shell"));
    }
}

bool ShellActions::toggle(const char *origin)
{
    const bool changed=m_toggle && m_toggle();
    qInfo()<<"UNITYQT_DASH_TOGGLE"<<origin<<changed;
    return changed;
}

bool ShellActions::ToggleDash() {return toggle("dbus");}

bool ShellActions::toggleHud(const char *origin)
{
    const bool changed=m_hud && m_hud();
    qInfo()<<"UNITYQT_HUD_TOGGLE"<<origin<<changed;
    return changed;
}
bool ShellActions::ToggleHud() {return toggleHud("dbus");}
