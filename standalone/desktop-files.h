#pragma once
#include <QObject>
#include <QVariantList>
#include <QStringList>
#include <QHash>
#include <QPointer>
#include <QUrl>
#include <KFileItem>
class KDirLister;
class QQuickView;
class QMenu;
class KNewFileMenu;
class KJob;
class WallpaperController;

// One icon view on the primary output. The wallpaper remains on every output.
class DesktopFiles final : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList entries READ entries NOTIFY entriesChanged)
    Q_PROPERTY(QStringList selection READ selection NOTIFY selectionChanged)
    Q_PROPERTY(int lastSlot READ lastSlot NOTIFY entriesChanged)
public:
    DesktopFiles(QQuickView *window, WallpaperController *wallpaper, const QString &directory);
    ~DesktopFiles() override;
    QVariantList entries() const { return m_entries; }
    QStringList selection() const { return m_selection; }
    int lastSlot() const;
    Q_INVOKABLE void select(const QString &path, int modifiers);
    Q_INVOKABLE void selectSlots(int left, int top, int right, int bottom, int columns, bool extend);
    Q_INVOKABLE void clearSelection();
    Q_INVOKABLE void selectAll();
    Q_INVOKABLE void open();
    Q_INVOKABLE void cutOrCopy(bool cut);
    Q_INVOKABLE void paste();
    Q_INVOKABLE void rename();
    Q_INVOKABLE void trash();
    Q_INVOKABLE void createFolder();
    Q_INVOKABLE void arrange(int mode);
    Q_INVOKABLE void menu(int x, int y, const QString &path);
    Q_INVOKABLE void startDrag(const QString &path);
    Q_INVOKABLE void navigate(int delta, bool extend);
    void reposition(const QStringList &paths, int slot);
signals:
    void entriesChanged();
    void selectionChanged();
protected:
    bool eventFilter(QObject *object, QEvent *event) override;
private:
    void refresh();
    void persist();
    void rebuild();
    void setSelection(const QStringList &paths);
    QList<QUrl> urls() const;
    KFileItemList selectedItems() const;
    void openUrl(const QUrl &url);
    void pasteInto(const QUrl &dir);
    void configureJob(KJob *job);
    QString pathAtSlot(int slot) const;
    QQuickView *m_window;
    WallpaperController *m_wallpaper;
    QUrl m_directory;
    KDirLister *m_lister;
    KNewFileMenu *m_newMenu;
    QPointer<QMenu> m_menu;
    QHash<QString,KFileItem> m_items;
    QHash<QString,int> m_positions;
    QVariantList m_entries;
    QStringList m_selection;
    QString m_anchor;
    QStringList m_dragPaths;
};
