#pragma once
#include <QObject>
#include <QPointer>
#include <QVariantMap>
#include <QList>
class QMenu;
class QWindow;
class MenuBackend;
class TrayBackend;

// Native application-style QMenu; Unity owns only anchor and exporter routing.
class NativeMenu final : public QObject {
    Q_OBJECT
public:
    NativeMenu(MenuBackend *backend,QWindow *panel);
    ~NativeMenu() override;
    Q_INVOKABLE bool openAt(int key,int menuId,int x);
    QMenu *root() const;
    int key() const {return m_key;}
    int generation() const {return m_generation;}
    void dismiss();
private:
    void bindMenu(QMenu *menu,const QList<int> &path);
    void syncMenu(QMenu *menu,const QVariantList &rows,const QList<int> &path);
    void update();
    MenuBackend *m_backend;
    QWindow *m_panel;
    QPointer<QMenu> m_root;
    int m_key=-1,m_generation=-1,m_top=-1;
};

// A selected tray endpoint uses the SAME importer and native QMenu as global menus.
class TrayMenu final : public QObject {
    Q_OBJECT
public:
    TrayMenu(TrayBackend *tray,QWindow *panel);
    ~TrayMenu() override;
    Q_INVOKABLE bool openAt(const QString &key,int x);
    QMenu *root() const;
private:
    void reset();
    void update();
    TrayBackend *m_tray;
    QWindow *m_panel;
    MenuBackend *m_backend;
    NativeMenu *m_native;
    QString m_key;
    QVariantMap m_endpoint;
    int m_anchor=0;
    bool m_waiting=false;
};
