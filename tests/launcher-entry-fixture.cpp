// Minimal com.canonical.Unity.LauncherEntry exporter for the physical launcher
// popup qualification (qualify-standalone-launcher-popups.sh). It behaves like a
// libunity application: it publishes a D-BusMenu quicklist for DESKTOP_ID and
// logs the items the shell activates. Nothing is launched; clicking the toggle
// flips its checkmark and announces LayoutUpdated, as dynamic exporters do.
// Args: DESKTOP_ID STOP_FILE. Exits (dropping its bus name, which removes the
// entry) when STOP_FILE exists or after 15 minutes.
#include <QCoreApplication>
#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusMetaType>
#include <QDBusVariant>
#include <QDBusVirtualObject>
#include <QDateTime>
#include <QFileInfo>
#include <QTimer>
#include <cstdio>

struct MenuNode {
    int id=0;
    QVariantMap properties;
    QList<QDBusVariant> children;
};
Q_DECLARE_METATYPE(MenuNode)
QDBusArgument &operator<<(QDBusArgument &arg,const MenuNode &node)
{
    arg.beginStructure();
    arg<<node.id<<node.properties;
    arg.beginArray(qMetaTypeId<QDBusVariant>());
    for (const auto &c:node.children) arg<<c;
    arg.endArray();
    arg.endStructure();
    return arg;
}
const QDBusArgument &operator>>(const QDBusArgument &arg,MenuNode &node)
{
    arg.beginStructure();
    arg>>node.id>>node.properties;
    arg.beginArray();
    while (!arg.atEnd()) {QDBusVariant v;arg>>v;node.children.append(v);}
    arg.endArray();
    arg.endStructure();
    return arg;
}

namespace {
void log(const QString &line)
{
    std::printf("%s %s\n",qPrintable(QDateTime::currentDateTime().toString(Qt::ISODateWithMs)),qPrintable(line));
    std::fflush(stdout);
}
}

class Exporter final : public QDBusVirtualObject {
public:
    uint revision=1;
    bool toggled=false;
    QList<QVariantMap> rows() const
    {
        return {{{"id",1},{"label","UnityQt Test Action"}},
                {{"id",2},{"type","separator"}},
                {{"id",3},{"label","UnityQt Test Toggle"},{"toggle-type","checkmark"},{"toggle-state",toggled ? 1 : 0}},
                {{"id",4},{"label","UnityQt Test Disabled"},{"enabled",false}},
                {{"id",5},{"label","UnityQt Test Hidden"},{"visible",false}}};
    }
    QString introspect(const QString &) const override { return {}; }
    bool handleMessage(const QDBusMessage &message,const QDBusConnection &connection) override
    {
        if (message.interface()!=QStringLiteral("com.canonical.dbusmenu")) return false;
        if (message.member()==QStringLiteral("GetLayout")) {
            MenuNode root;
            root.properties.insert("children-display","submenu");
            for (const auto &row:rows()) {
                MenuNode child;
                child.id=row.value("id").toInt();
                child.properties=row;
                child.properties.remove("id");
                root.children.append(QDBusVariant(QVariant::fromValue(child)));
            }
            connection.send(message.createReply({QVariant::fromValue(revision),QVariant::fromValue(root)}));
            return true;
        }
        if (message.member()==QStringLiteral("Event")) {
            const auto args=message.arguments();
            connection.send(message.createReply());
            if (args.size()!=4 || args.at(1).toString()!=QStringLiteral("clicked")) return true;
            const int id=args.at(0).toInt();
            log(QStringLiteral("UNITYQT_LAUNCHER_ENTRY_FIXTURE_EVENT %1").arg(id));
            if (id==3) {
                toggled=!toggled;
                ++revision;
                auto s=QDBusMessage::createSignal("/org/unityqt/LauncherEntryFixture/menu","com.canonical.dbusmenu","LayoutUpdated");
                s<<revision<<0;
                connection.send(s);
                log(QStringLiteral("UNITYQT_LAUNCHER_ENTRY_FIXTURE_TOGGLE %1").arg(toggled ? 1 : 0));
            }
            return true;
        }
        if (message.member()==QStringLiteral("AboutToShow")) {
            connection.send(message.createReply(QVariantList{false}));
            return true;
        }
        return false;
    }
};

int main(int argc,char **argv)
{
    QCoreApplication app(argc,argv);
    const auto args=app.arguments();
    if (args.size()!=3 || !args.at(1).endsWith(QStringLiteral(".desktop"))) return 2;
    qDBusRegisterMetaType<MenuNode>();
    auto bus=QDBusConnection::sessionBus();
    Exporter exporter;
    const QString path=QStringLiteral("/org/unityqt/LauncherEntryFixture/menu");
    if (!bus.isConnected() || !bus.registerVirtualObject(path,&exporter)) return 3;
    auto update=QDBusMessage::createSignal("/org/unityqt/LauncherEntryFixture","com.canonical.Unity.LauncherEntry","Update");
    update<<QStringLiteral("application://")+args.at(1)<<QVariantMap{{"quicklist",QVariant::fromValue(QDBusObjectPath(path))}};
    if (!bus.send(update)) return 4;
    log(QStringLiteral("UNITYQT_LAUNCHER_ENTRY_FIXTURE_READY %1 %2").arg(args.at(1),bus.baseService()));
    QTimer stop;
    QObject::connect(&stop,&QTimer::timeout,&app,[&]{if (QFileInfo::exists(args.at(2))) app.quit();});
    stop.start(250);
    QTimer::singleShot(15*60*1000,&app,&QCoreApplication::quit);
    return app.exec();
}
