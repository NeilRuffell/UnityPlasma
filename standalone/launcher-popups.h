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
};
// ApplicationLauncherIcon::GetMenus order: exporter items, desktop actions,
// separator, bold identity, separator, windows (two or more), separator,
// Lock/Unlock, Quit. Separators only between non-empty groups.
QList<UnityPopup::Item> buildQuicklist(const QuicklistInput &input);

class LauncherPopupHost final : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool tooltipVisible READ tooltipVisible NOTIFY stateChanged)
    Q_PROPERTY(bool quicklistVisible READ quicklistVisible NOTIFY stateChanged)
    Q_PROPERTY(QString quicklistIdentity READ quicklistIdentity NOTIFY stateChanged)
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
    // app: {name, desktopId, pinned, running, windows:[{key,caption,active}]}
    Q_INVOKABLE bool openQuicklist(const QString &identity,const QVariantMap &app,int anchorX,int anchorY);
    Q_INVOKABLE void closeQuicklist();
    Q_INVOKABLE QVariantMap evidence() const;
    UnityPopup::Tooltip *tooltip() const { return m_tooltip; }
    UnityPopup::Quicklist *quicklist() const { return m_quicklist; }
signals:
    void stateChanged();
    void windowRequested(int key);
    void applicationRequested(const QString &identity);
    void pinRequested(const QString &desktopId,bool pinned);
    void quitRequested(const QString &identity);
private:
    void showTooltip();
    void hideTooltip();
    void resetTooltips();
    void activated(const QString &key);
    QList<UnityPopup::Item> currentItems() const;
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
};
