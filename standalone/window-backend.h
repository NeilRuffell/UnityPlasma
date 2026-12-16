#pragma once
#include <QObject>
#include <QIcon>
#include <QVariantList>
#include <QRect>
#include <QStringList>
#include <QVariantMap>
#include <memory>
#include <map>
#include "unity-window-protocol.h"
#include "unity-desktop-protocol.h"

class QSocketNotifier;

// A direct client of KWin's desktop-shell protocol, not libtaskmanager.
// One connection shared by all independent panel and launcher views.
class WindowBackend final : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList entries READ entries NOTIFY entriesChanged)
    // True only when the session's KWin exposes the UnityQt anchored-move plugin.
    Q_PROPERTY(bool panelDragAvailable READ panelDragAvailable NOTIFY panelDragAvailableChanged)
    // KWin's own virtual desktop state, from org_kde_plasma_virtual_desktop_management
    // on this same connection, published atomically at each protocol "done".
    // outputDesktops: output name -> id of the desktop active on that output
    // (protocol v4 output_entered; per-output desktops in KWin 6.7).
    // activeDesktop: the desktop KWin reports as active (its active output's).
    // Both are empty when KWin offers no virtual desktop state.
    Q_PROPERTY(QVariantMap outputDesktops READ outputDesktops NOTIFY desktopStateChanged)
    Q_PROPERTY(QString activeDesktop READ activeDesktop NOTIFY desktopStateChanged)
    // Each entry also carries "desktops" (KWin's desktop ids for the window) and
    // "onAllDesktops" (on_all_desktops state, or no membership, which KWin uses
    // to mean all desktops). The launcher filters by these; the panel does not.
public:
    explicit WindowBackend(QObject *parent=nullptr,bool nativeActions=false);
    ~WindowBackend() override;
    bool start();
    QVariantList entries() const;
    Q_INVOKABLE bool request(int key,const QString &action);
    Q_INVOKABLE int spread(const QVariantList &keys);
    bool panelDragAvailable() const { return m_panelDrag; }
    // Ask KWin to begin its native pointer-anchored move of an active maximized
    // window. Returns true only when the request was dispatched.
    Q_INVOKABLE bool beginPanelMove(int key);
    QVariantMap outputDesktops() const { return m_outputDesktops; }
    QString activeDesktop() const { return m_activeDesktop; }
signals:
    void entriesChanged();
    void desktopStateChanged();
    void panelDragAvailableChanged();
    void panelMoveFinished(int key,const QString &result);
    void spreadFinished(int requestId,bool accepted);
    void connectionFailed();
private:
    struct Row {
        WindowBackend *owner=nullptr;
        org_kde_plasma_window *proxy=nullptr;
        int key=0;
        QString uuid,title,appId,icon,menuService,menuPath;
        QIcon windowIcon;
        quint64 iconGeneration=0;
        QRect geometry;
        QStringList desktops;
        uint32_t state=0,pid=0;
        bool initial=false,unmapped=false,transient=false;
    };
    void addWindow(const char *uuid);
    void flush();
    void fail();
    void changed();
    void emitEntries();
    void probePanelDrag();
    struct Desktop {
        WindowBackend *owner=nullptr;
        org_kde_plasma_virtual_desktop *proxy=nullptr;
        QString id;
        bool active=false,removed=false;
    };
    void bindDesktops(wl_registry *registry,uint32_t name,uint32_t version);
    void addDesktop(const char *id);
    void removeDesktop(const QString &id);
    void publishDesktops();
    wl_display *display=nullptr;
    wl_registry *registry=nullptr;
    org_kde_plasma_window_management *manager=nullptr;
    uint32_t managerName=0;
    org_kde_plasma_virtual_desktop_management *desktopManager=nullptr;
    uint32_t desktopManagerName=0;
    std::map<QString,std::unique_ptr<Desktop>> desktops;
    QMap<QString,QString> liveOutputDesktops; // last output_entered per output
    QVariantMap m_outputDesktops;
    QString m_activeDesktop;
    bool entriesDirty=false;
    int nextKey=1;
    int nextSpread=1;
    bool m_nativeActions=false;
    bool m_panelDrag=false;
    bool m_panelMovePending=false;
    bool failed=false;
    QSocketNotifier *reader=nullptr,*writer=nullptr;
    std::map<int,std::unique_ptr<Row>> rows;
};
