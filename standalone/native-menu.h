#pragma once
#include <QObject>
#include <QPointer>
#include <QVariantMap>
#include <QList>
#include <QStringList>
class QMenu;
class QWindow;
class MenuBackend;
class TrayBackend;

// Native application-style QMenu; Unity owns only anchor and exporter routing.
class NativeMenu final : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool popupVisible READ popupVisible NOTIFY popupStateChanged)
    Q_PROPERTY(int openMenuId READ openMenuId NOTIFY popupStateChanged)
public:
    NativeMenu(MenuBackend *backend,QWindow *panel);
    ~NativeMenu() override;
    Q_INVOKABLE bool openAt(int key,int menuId,int x);
    QMenu *root() const;
    int key() const {return m_key;}
    int generation() const {return m_generation;}
    void dismiss();
    bool popupVisible() const {return m_popupVisible;}
    int openMenuId() const {return m_popupVisible ? m_top : -1;}
signals:
    void popupStateChanged();
private:
    void setPopupVisible(bool visible);
    void bindMenu(QMenu *menu,const QList<int> &path);
    void syncMenu(QMenu *menu,const QVariantList &rows,const QList<int> &path);
    void update();
    MenuBackend *m_backend;
    QWindow *m_panel;
    QPointer<QMenu> m_root;
    int m_key=-1,m_generation=-1,m_top=-1;
    bool m_popupVisible=false;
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

 // Native session-menu presentation. Qualification exposes ONLY the
 // explicit log-only adapter; real login integration must supply capabilities
 // and a separate authorized backend before enabling production actions.
class SessionMenu final : public QObject {
    Q_OBJECT
public:
    SessionMenu(QWindow *panel,const QStringList &available,bool qualification,bool nativeActions=false);
    ~SessionMenu() override;
    Q_INVOKABLE bool openAt(int x);
    bool request(const QString &id);
    QMenu *root() const;
    QStringList dispatched() const {return m_dispatched;}
private:
    QWindow *m_panel;
    QPointer<QMenu> m_menu;
    QStringList m_available,m_dispatched;
    bool m_qualification,m_nativeActions;
};
