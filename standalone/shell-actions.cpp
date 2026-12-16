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
#endif

ShellActions::ShellActions(std::function<bool()> toggle,QObject *parent)
    :QObject(parent),m_toggle(std::move(toggle))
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
    // Respect every existing shortcut. Register only a free key under our
    // own component, never steal the Plasma or KWin launcher shortcut.
    const QString component=QStringLiteral("unityqt-shell");
    m_action=new QAction(tr("Open UnityQt Dash"),this);
    m_action->setObjectName(QStringLiteral("ToggleDash"));
    m_action->setProperty("componentName",component);
    m_action->setProperty("componentDisplayName",QStringLiteral("UnityQt"));
    connect(m_action,&QAction::triggered,this,[this]{this->toggle("shortcut");});
    const QList<QKeySequence> candidates{
        QKeySequence(Qt::Key_Meta),
        QKeySequence(Qt::META | Qt::Key_Space),
        QKeySequence(Qt::META | Qt::ALT | Qt::Key_Space)
    };
    auto *accel=KGlobalAccel::self();
    for (const auto &sequence:candidates) {
        if (!KGlobalAccel::isGlobalShortcutAvailable(sequence,component)) continue;
        if (accel->setShortcut(m_action,{sequence},KGlobalAccel::NoAutoloading) &&
            accel->shortcut(m_action).contains(sequence)) {
            m_shortcut=sequence==candidates.front() ? QStringLiteral("Meta") : sequence.toString(QKeySequence::PortableText);
            break;
        }
    }
    if (m_shortcut.isEmpty()) {
        accel->removeAllShortcuts(m_action);
        qWarning()<<"UNITYQT_DASH_SHORTCUT_UNAVAILABLE";
    } else qInfo()<<"UNITYQT_DASH_SHORTCUT"<<m_shortcut;
#else
    qWarning()<<"UNITYQT_DASH_SHORTCUT_SDK_UNAVAILABLE";
#endif
}

ShellActions::~ShellActions()
{
#ifdef UNITYQT_HAVE_GLOBAL_ACCEL
    if (m_action && !m_shortcut.isEmpty()) KGlobalAccel::self()->removeAllShortcuts(m_action);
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
