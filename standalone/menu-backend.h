#pragma once
#include <QObject>
#include <QVariantList>
#include <QVariantMap>
#include <QTimer>
#include <QDBusMessage>
class WindowBackend;

// Direct D-BusMenu importer with endpoint-scoped notifications and a
// compatibility fallback for exporters which omit property-change signals.
class MenuBackend final : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList menus READ menus NOTIFY changed)
    Q_PROPERTY(int windowKey READ windowKey NOTIFY changed)
    Q_PROPERTY(bool hudActive READ hudActive NOTIFY changed)
    Q_PROPERTY(QVariantList hudActions READ hudActions NOTIFY changed)
public:
    explicit MenuBackend(WindowBackend *windows,QObject *parent=nullptr);
    ~MenuBackend() override;
    QVariantList menus() const { return m_menus; }
    int windowKey() const { return m_key; }
    QVariantMap evidence() const;
    bool fixtureClick(uint pid);
    int generation() const {return m_generation;}
    bool hudActive() const {return m_hudActive;}
    QVariantList hudActions() const;
    bool beginHud();
    Q_INVOKABLE void endHud();
    Q_INVOKABLE bool activateHud(const QVariantList &path,const QString &label);
    bool isGlobalMenu() const {return m_windows!=nullptr;}
    void selectEndpoint(int key,const QString &service,const QString &path);
    QVariantMap node(int key,int generation,const QList<int> &path) const;
    bool preparePath(int key,int generation,const QList<int> &path);
    bool clickPath(int key,int generation,const QList<int> &path);
    void closePath(int key,int generation,const QList<int> &path);
signals:
    void changed();
private slots:
    void menuSignal(const QDBusMessage &message);
private:
    void syncActive();
    void schedule(const QString &reason);
    void refresh();
    void unsubscribe();
    bool subscribe();
    bool hasEndpoint() const;
    bool prepareNode(int id);
    bool sendEvent(int id,const QString &event);
    WindowBackend *m_windows;
    QTimer m_debounce,m_fallback;
    QString m_reason;
    QVariantList m_menus;
    QString m_service,m_path,m_caption;
    int m_key=-1;
    uint m_pid=0;
    int m_generation=0;
    bool m_pending=false,m_clicked=false,m_dirty=false,m_subscribed=false,m_hudActive=false;
};

