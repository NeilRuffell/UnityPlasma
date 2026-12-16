#pragma once
#include <QObject>
#include <QVariantList>
#include <QRect>
#include <memory>
#include <map>
#include "unity-window-protocol.h"

class QSocketNotifier;

// A direct client of KWin's desktop-shell protocol, not libtaskmanager.
// One connection shared by all independent panel and launcher views.
class WindowBackend final : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList entries READ entries NOTIFY entriesChanged)
    // True only when the session's KWin exposes the UnityQt anchored-move plugin.
    Q_PROPERTY(bool panelDragAvailable READ panelDragAvailable NOTIFY panelDragAvailableChanged)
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
signals:
    void entriesChanged();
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
        QRect geometry;
        uint32_t state=0,pid=0;
        bool initial=false,unmapped=false,transient=false;
    };
    void addWindow(const char *uuid);
    void flush();
    void fail();
    void changed();
    void probePanelDrag();
    wl_display *display=nullptr;
    wl_registry *registry=nullptr;
    org_kde_plasma_window_management *manager=nullptr;
    uint32_t managerName=0;
    int nextKey=1;
    int nextSpread=1;
    bool m_nativeActions=false;
    bool m_panelDrag=false;
    bool m_panelMovePending=false;
    bool failed=false;
    QSocketNotifier *reader=nullptr,*writer=nullptr;
    std::map<int,std::unique_ptr<Row>> rows;
};
