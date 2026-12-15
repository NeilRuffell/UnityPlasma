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
public:
    explicit MenuBackend(WindowBackend *windows,QObject *parent=nullptr);
    ~MenuBackend() override;
    QVariantList menus() const { return m_menus; }
    int windowKey() const { return m_key; }
    QVariantMap evidence() const;
    bool fixtureClick(uint pid);
    Q_INVOKABLE bool prepareMenu(int windowKey,int menuId);
    Q_INVOKABLE bool clickItem(int windowKey,int menuId,int itemId);
    Q_INVOKABLE void closeMenu(int windowKey,int menuId);
    Q_INVOKABLE bool prepareSubmenu(int windowKey,int menuId,int submenuId);
    Q_INVOKABLE bool clickSubItem(int windowKey,int menuId,int submenuId,int itemId);
    Q_INVOKABLE void closeSubmenu(int windowKey,int menuId,int submenuId);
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
    QVariantMap topMenu(int windowKey,int menuId) const;
    QVariantMap subMenu(int windowKey,int menuId,int submenuId) const;
    bool prepareNode(int id);
    bool clickLeaf(const QVariantMap &parent,int windowKey,int menuId,int itemId);
    bool sendEvent(int id,const QString &event);
    WindowBackend *m_windows;
    QTimer m_debounce,m_fallback;
    QString m_reason;
    QVariantList m_menus;
    QString m_service,m_path,m_caption;
    int m_key=-1;
    uint m_pid=0;
    int m_generation=0;
    bool m_pending=false,m_clicked=false,m_dirty=false,m_subscribed=false;
};

// Native, non-exclusive popup layer; never consumes application work area.
class QQuickView;
class MenuPopupPositioner final : public QObject {
    Q_OBJECT
public:
    explicit MenuPopupPositioner(QQuickView *view);
    Q_INVOKABLE bool showAt(int x,int height);
    Q_INVOKABLE bool showColumnsAt(int x,int height,int columns);
    Q_INVOKABLE void dismiss();
private:
    QQuickView *m_view;
};
