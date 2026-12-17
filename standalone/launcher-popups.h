#pragma once
// Launcher tooltip and quicklist controller (Unity 7.4.5 TooltipManager,
// LauncherIcon::OpenQuicklist, ApplicationLauncherIcon::GetMenus) and the
// com.canonical.Unity.LauncherEntry dynamic quicklist model
// (LauncherEntryRemoteModel / LauncherEntryRemote).
#include <QDBusConnection>
#include <QHash>
#include <QObject>
#include <QPointer>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>
#include <QUrl>
#include <memory>
#include "unity-popup.h"

class ApplicationCatalog;
class QDBusMessage;


class LauncherEntryModel final : public QObject {
    Q_OBJECT
public:
    explicit LauncherEntryModel(const QDBusConnection &bus=QDBusConnection::sessionBus(),QObject *parent=nullptr);
    // Visible top-level D-BusMenu rows of the entry's quicklist, exporter order.
    QVariantList quicklist(const QString &desktopId) const;
    QVariantMap properties(const QString &desktopId) const;
    QStringList desktopIds() const { return m_entries.keys(); }
    bool activate(const QString &desktopId,int itemId);
    void aboutToShow(const QString &desktopId);
    // application://foo.desktop -> foo.desktop
    static QString desktopIdFromUri(const QString &uri);
    // Top-level rows of a GetLayout reply's root node.
    static QVariantList decodeLayout(const QVariant &layout);
signals:
    void changed(const QString &desktopId);
private slots:
    void entryUpdate(const QDBusMessage &message);
    void nameOwnerChanged(const QString &name,const QString &oldOwner,const QString &newOwner);
    void menuSignal(const QDBusMessage &message);
private:
    struct Entry {
        QString service,menuPath;
        QVariantMap properties;
        QVariantList rows;
        int generation=0;
        bool pending=false,dirty=false;
    };
    void setMenu(const QString &desktopId,Entry &entry,const QString &path);
    void subscribe(const Entry &entry,bool on);
    void fetch(const QString &desktopId);
    void removeEntry(const QString &desktopId);
    QDBusConnection m_bus;
    QHash<QString,Entry> m_entries;
    int m_generation=0;
};

struct QuicklistInput {
    QString name;                 // application identity (bold row)
    QString desktopId;            // catalog identity, empty if unresolved
    bool pinned=false;
    bool running=false;
    QVariantList windows;         // {key,caption,active} on the current desktop
    QVariantList remoteRows;      // LauncherEntryModel::quicklist
    QVariantList desktopActions;  // ApplicationCatalog::desktopActions
    // Generic Plasma application actions (application-actions.h).
    bool newInstance=false;       // TaskManager CanLaunchNewInstance
    QVariantList places;          // [{title, groupStart}] file managers only
    int morePlaces=0;             // Plasma "N more Places…"
    QVariantList recents;         // [{title}] activity-manager resources
    QString recentTitle,forgetTitle;
    QVariantMap media;            // MPRIS PlayerContainer state; empty = none
    int audio=-1;                 // -1 no stream, 0 playing audible, 1 all muted
};
// ApplicationLauncherIcon::GetMenus order: exporter items, desktop actions
// (then Plasma's "Open New Window"), separator, Plasma places or recent
// documents, separator, Plasma media controls and Mute, separator, bold
// identity, separator, windows (two or more), separator, Lock/Unlock, Quit.
// Separators only between non-empty groups.
QList<UnityPopup::Item> buildQuicklist(const QuicklistInput &input);
// TrashLauncherIcon::GetMenus: one "Empty Trash…" row, always visible, enabled
// only when the Trash has contents (and, here, no Empty Trash job is running).
// No identity row, no file-manager window rows (deviation: KDE exposes no
// public per-window location API comparable to Nautilus').
QList<UnityPopup::Item> buildTrashQuicklist(bool empty,bool emptying);

class LauncherPopupHost final : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool tooltipVisible READ tooltipVisible NOTIFY stateChanged)
    Q_PROPERTY(bool quicklistVisible READ quicklistVisible NOTIFY stateChanged)
    Q_PROPERTY(QString quicklistIdentity READ quicklistIdentity NOTIFY stateChanged)
    // Plasma's own MPRIS model, loaded by the launcher when installed
    // (LauncherMediaPlayers.qml): playerFor(desktopId,pid) -> PlayerContainer.
    Q_PROPERTY(QObject *mediaPlayers MEMBER m_mediaPlayers NOTIFY servicesChanged)
public:
    LauncherPopupHost(QWindow *launcher,ApplicationCatalog *catalog,LauncherEntryModel *entries);
    ~LauncherPopupHost() override;
    bool tooltipVisible() const;
    bool quicklistVisible() const;
    QString quicklistIdentity() const { return quicklistVisible() ? m_identity : QString(); }
    // TooltipManager: icon under the pointer (empty id = none). Anchor in
    // launcher surface coordinates (Unity GetTipPosition).
    Q_INVOKABLE void hoverIcon(const QString &id,const QString &text,int anchorX,int anchorY,bool suppressed=false);
    Q_INVOKABLE void launcherHovered(bool hovered);
    Q_INVOKABLE void iconClicked();
    // app: {name, desktopId, pinned, running, windows:[{key,caption,active,pid}]}
    //   or, for the Trash icon: {kind:"trash", empty, emptying}
    Q_INVOKABLE bool openQuicklist(const QString &identity,const QVariantMap &app,int anchorX,int anchorY);
    Q_INVOKABLE void closeQuicklist();
    Q_INVOKABLE QVariantMap evidence() const;
    UnityPopup::Tooltip *tooltip() const { return m_tooltip; }
    UnityPopup::Quicklist *quicklist() const { return m_quicklist; }
signals:
    void stateChanged();
    void servicesChanged();
    void windowRequested(int key);
    void applicationRequested(const QString &identity);
    void pinRequested(const QString &desktopId,bool pinned);
    void quitRequested(const QString &identity);
    void trashEmptyRequested();
private slots:
    void refreshQuicklist();
    void reloadApplicationActions();
private:
    void showTooltip();
    void hideTooltip();
    void resetTooltips();
    void activated(const QString &key);
    QList<UnityPopup::Item> currentItems() const;
    void collectApplicationActions();
    void watch(QObject *object,const QList<const char *> &properties);
    void activateApplicationAction(const QString &key,const QString &desktopId);
    QPointer<QWindow> m_launcher;
    QPointer<ApplicationCatalog> m_catalog;
    QPointer<LauncherEntryModel> m_entries;
    UnityPopup::Tooltip *m_tooltip=nullptr;
    UnityPopup::Quicklist *m_quicklist=nullptr;
    QTimer m_hoverTimer;
    QString m_tipId,m_tipText;
    QPoint m_tipAnchor;
    bool m_skipTimeout=false;
    QString m_identity;
    QVariantMap m_app;
    // Application-action snapshot taken when the quicklist opens (Plasma
    // builds its context menu the same way).
    QObject *m_mediaPlayers=nullptr;
    bool m_showAllPlaces=false,m_newInstance=false;
    QVariantList m_placeRows;
    QList<QUrl> m_placeUrls;
    int m_morePlaces=0;
    QList<QPair<QUrl,QString>> m_recents;
    QString m_recentAgent,m_recentTitle,m_forgetTitle;
    QPointer<QObject> m_player;
    QList<QPointer<QObject>> m_streams;
    QList<QMetaObject::Connection> m_watches;
    QPoint m_anchor;
};
