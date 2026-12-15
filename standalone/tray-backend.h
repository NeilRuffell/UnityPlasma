#pragma once
#include <QObject>
#include <QDBusContext>
#include <QHash>
#include <QVariantList>
#include <QTimer>
#include <QDBusServiceWatcher>

// Standalone watcher and host in the same process. No Plasma tray applet.
class TrayBackend final : public QObject, protected QDBusContext {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface","org.kde.StatusNotifierWatcher")
    Q_PROPERTY(QStringList RegisteredStatusNotifierItems READ registeredItems)
    Q_PROPERTY(bool IsStatusNotifierHostRegistered READ hostRegistered)
    Q_PROPERTY(int ProtocolVersion READ protocolVersion)
    Q_PROPERTY(QVariantList items READ items NOTIFY itemsChanged SCRIPTABLE false)
public:
    explicit TrayBackend(QObject *parent=nullptr);
    ~TrayBackend() override;
    bool start();
    QStringList registeredItems() const;
    bool hostRegistered() const {return m_owned;}
    int protocolVersion() const {return 0;}
    QVariantList items() const;
public slots:
    Q_SCRIPTABLE void RegisterStatusNotifierItem(const QString &serviceOrPath);
    Q_SCRIPTABLE void RegisterStatusNotifierHost(const QString &service);
signals:
    Q_SCRIPTABLE void StatusNotifierItemRegistered(const QString &service);
    Q_SCRIPTABLE void StatusNotifierItemUnregistered(const QString &service);
    Q_SCRIPTABLE void StatusNotifierHostRegistered();
    Q_SCRIPTABLE void StatusNotifierHostUnregistered();
    void itemsChanged();
private:
    struct Item {
        QString service,path,owner;
        uint pid=0;
        int generation=0;
        bool pending=false,registered=false;
        QVariantMap model;
    };
    void refresh();
    void fetch(const QString &key);
    void remove(const QString &key);
    QHash<QString,Item> m_items;
    QDBusServiceWatcher m_watcher;
    QTimer m_timer;
    bool m_owned=false;
    int m_generation=0;
};
