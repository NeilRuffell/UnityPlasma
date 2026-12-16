#pragma once
#include <QObject>
#include <QDBusContext>
#include <QHash>
#include <QVariantList>
#include <QDBusMessage>
#include <QDBusServiceWatcher>

// Standalone watcher and host in the same process. No Plasma tray applet.
class TrayBackend final : public QObject, protected QDBusContext {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface","org.kde.StatusNotifierWatcher")
    Q_PROPERTY(QStringList RegisteredStatusNotifierItems READ registeredItems)
    Q_PROPERTY(bool IsStatusNotifierHostRegistered READ hostRegistered)
    Q_PROPERTY(int ProtocolVersion READ protocolVersion)
public:
    explicit TrayBackend(QObject *parent=nullptr);
    ~TrayBackend() override;
    bool start(bool privateSession=true);
    QStringList registeredItems() const;
    bool hostRegistered() const {return m_owned;}
    int protocolVersion() const {return 0;}
    QVariantList items() const;
    bool activate(const QString &key,int x,int y);
    bool secondary(const QString &key,int x,int y);
    bool context(const QString &key,int x,int y);
    bool scroll(const QString &key,int delta,const QString &orientation);
    QVariantMap menuEndpoint(const QString &key) const;
public slots:
    Q_SCRIPTABLE void RegisterStatusNotifierItem(const QString &serviceOrPath);
    Q_SCRIPTABLE void RegisterStatusNotifierHost(const QString &service);
signals:
    Q_SCRIPTABLE void StatusNotifierItemRegistered(const QString &service);
    Q_SCRIPTABLE void StatusNotifierItemUnregistered(const QString &service);
    Q_SCRIPTABLE void StatusNotifierHostRegistered();
    Q_SCRIPTABLE void StatusNotifierHostUnregistered();
    void itemsChanged();
private slots:
    void externalItemRegistered(const QString &key,const QDBusMessage &message);
    void externalItemUnregistered(const QString &key,const QDBusMessage &message);
    void itemChanged(const QDBusMessage &message);
    void itemStatusChanged(const QString &status,const QDBusMessage &message);
private:
    struct Item {
        QString service,path,owner;
        uint pid=0;
        int generation=0;
        bool pending=false,registered=false,dirty=false,scheduled=false;
        QVariantMap model;
    };
    const Item *visibleItem(const QString &key) const;
    bool dispatch(const QString &key,const QString &method,const QVariantList &args);
    bool subscribe(const Item &item);
    void unsubscribe(const Item &item);
    void schedule(const QString &key);
    void fetch(const QString &key);
    void remove(const QString &key);
    bool startExternal(const QString &owner);
    void importExternal(const QString &key);
    void addItem(const QString &service,const QString &path,const QString &owner,uint pid);
    QString m_externalOwner,m_externalHost;
    QHash<QString,Item> m_items;
    QDBusServiceWatcher m_watcher;
    bool m_owned=false;
    int m_generation=0;
};

 // Separate QML-facing object: no exported D-Bus slots or private watcher
 // properties are exposed to the panel. QML can read this scriptable property.
class TrayModel final : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList items READ items NOTIFY itemsChanged)
public:
    explicit TrayModel(TrayBackend *backend,QObject *parent=nullptr)
        :QObject(parent),m_backend(backend) {
        connect(m_backend,&TrayBackend::itemsChanged,this,&TrayModel::itemsChanged);
    }
    QVariantList items() const {return m_backend->items();}
    Q_INVOKABLE bool activate(const QString &key,int x,int y) {return m_backend->activate(key,x,y);}
    Q_INVOKABLE bool secondary(const QString &key,int x,int y) {return m_backend->secondary(key,x,y);}
    Q_INVOKABLE bool scroll(const QString &key,int delta,const QString &orientation) {return m_backend->scroll(key,delta,orientation);}
signals:
    void itemsChanged();
private:
    TrayBackend *m_backend;
};
