#pragma once
#include <QObject>
#include <QVariantList>
#include <QAbstractListModel>
#include <QStringList>
#include <QHash>
#include <QSet>
#include <QPointer>
#include <QUrl>
#include <QImage>
#include <QRectF>
#include <KFileItem>
class DesktopEntryModel;
class KDirLister;
class KDirModel;
class QQuickView;
class QMenu;
class KNewFileMenu;
class KJob;
class WallpaperController;

// One icon view on the primary output. The wallpaper remains on every output.
class DesktopFiles final : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList entries READ entries NOTIFY entriesChanged)
    Q_PROPERTY(QAbstractItemModel* entryModel READ entryModel CONSTANT)
    Q_PROPERTY(QStringList selection READ selection NOTIFY selectionChanged)
    Q_PROPERTY(int lastSlot READ lastSlot NOTIFY entriesChanged)
    Q_PROPERTY(int iconSize READ iconSize NOTIFY appearanceChanged)
    Q_PROPERTY(QString current READ current NOTIFY selectionChanged)
    Q_PROPERTY(QStringList cutPaths READ cutPaths NOTIFY clipboardChanged)
    Q_PROPERTY(bool showHidden READ showHidden NOTIFY appearanceChanged)
public:
    DesktopFiles(QQuickView *window, WallpaperController *wallpaper, const QString &directory);
    ~DesktopFiles() override;
    QVariantList entries() const { return m_entries; }
    QAbstractItemModel *entryModel() const;
    QStringList selection() const { return m_selection; }
    int lastSlot() const;
    int iconSize() const { return m_iconSize; }
    QString current() const { return m_current; }
    QStringList cutPaths() const;
    bool showHidden() const { return m_showHidden; }
    Q_INVOKABLE void setIconSize(int size);
    Q_INVOKABLE void setShowHidden(bool show);
    Q_INVOKABLE void refreshView();
    Q_INVOKABLE void duplicate();
    Q_INVOKABLE void properties();
    Q_INVOKABLE void undo();
    Q_INVOKABLE void beginBand(bool extend);
    Q_INVOKABLE void updateBand(int left,int top,int right,int bottom,int columns);
    Q_INVOKABLE void endBand();
    Q_INVOKABLE void selectByName(const QString &text);
    Q_INVOKABLE void keyboardMenu();
    Q_INVOKABLE void select(const QString &path, int modifiers);
    Q_INVOKABLE void selectSlots(int left, int top, int right, int bottom, int columns, bool extend);
    Q_INVOKABLE void clearSelection();
    Q_INVOKABLE void selectAll();
    Q_INVOKABLE void open();
    Q_INVOKABLE void cutOrCopy(bool cut);
    Q_INVOKABLE void paste();
    Q_INVOKABLE void rename();
    Q_INVOKABLE bool renameInline(const QString &path,const QString &name);
    Q_INVOKABLE void setGrid(int columns,int rows);
    Q_INVOKABLE void trash();
    Q_INVOKABLE void trashUrls(const QList<QUrl> &items);
    Q_INVOKABLE bool lightWallpaperRegion(const QUrl &source,const QRectF &normalized);
    Q_INVOKABLE void createFolder();
    Q_INVOKABLE void arrange(int mode);
    Q_INVOKABLE void menu(int x, int y, const QString &path);
    Q_INVOKABLE void startDrag(const QString &path);
    Q_INVOKABLE void navigate(int delta, bool extend);
    void reposition(const QStringList &paths, int slot);
signals:
    void entriesChanged();
    void selectionChanged();
    void clipboardChanged();
    void appearanceChanged();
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
    void duplicateInto(const QList<QUrl> &sources,const QUrl &dir);
    void trackTransfer(KJob *job);
    int availableSlot(const QSet<int> &used) const;
    void normalizePositions(const QStringList &ordered);
    void configureJob(KJob *job);
    QString pathAtSlot(int slot) const;
    QQuickView *m_window;
    WallpaperController *m_wallpaper;
    QUrl m_directory;
    QUrl m_labelWallpaper;
    QImage m_labelSample;
    DesktopEntryModel *m_entryModel;
    KDirModel *m_dirModel;
    KDirLister *m_lister;
    KNewFileMenu *m_newMenu;
    QPointer<QMenu> m_menu;
    QHash<QString,KFileItem> m_items;
    QHash<QString,int> m_positions;
    QVariantList m_entries;
    QStringList m_selection;
    QString m_anchor;
    QString m_current;
    QStringList m_bandBase;
    int m_columns=0,m_rows=0,m_positionColumns=0;
    int m_iconSize=64;
    bool m_showHidden=false;
    bool m_showPreviews=true;
    QHash<QString,int> m_previewVersions;
    QSet<QString> m_previewRequested;
    QStringList m_dragPaths;
};
