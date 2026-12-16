#include "desktop-files.h"
#include "wallpaper-controller.h"
#include <KDirLister>
#include <KFileItemActions>
#include <KFileItemListProperties>
#include <KNewFileMenu>
#include <KPropertiesDialog>
#include <KIO/CopyJob>
#include <KIO/DropJob>
#include <KIO/JobUiDelegateFactory>
#include <KIO/OpenUrlJob>
#include <KIO/PasteJob>
#include <KIO/Paste>
#include <KJobWindows>
#include <QApplication>
#include <QClipboard>
#include <QDir>
#include <QDrag>
#include <QDropEvent>
#include <QFileInfo>
#include <QFileSystemWatcher>
#include <QStyle>
#include <QIcon>
#include <QInputDialog>
#include <QLineEdit>
#include <QDebug>
#include <QMenu>
#include <QMessageBox>
#include <QMimeData>
#include <QQuickImageProvider>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickView>
#include <QSettings>
#include <QStandardPaths>
#include <QTimer>
#include <QSet>
#include <algorithm>

namespace {
QString settingsPath() {
    return QDir(QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation))
        .filePath("unityqt-desktop-icons.ini");
}
class ThemeIcons final : public QQuickImageProvider {
public:
    ThemeIcons():QQuickImageProvider(QQuickImageProvider::Pixmap) {}
    QPixmap requestPixmap(const QString &id,QSize *size,const QSize &requested) override {
        const auto name=QUrl::fromPercentEncoding(id.toUtf8());
        const bool directory=name=="inode-directory" || name.startsWith("folder");
        const auto fallback=QApplication::style()->standardIcon(directory?QStyle::SP_DirIcon:QStyle::SP_FileIcon);
        const auto pix=QIcon::fromTheme(name,fallback)
            .pixmap(requested.isValid()?requested:QSize(96,96));
        if(size) *size=pix.size();
        return pix;
    }
};
bool canPaste() {
    const auto *data=QApplication::clipboard()->mimeData();
    return data && (data->hasUrls() || KIO::canPasteMimeData(data));
}
bool isShortcut(const KFileItem &item) {
    return item.url().fileName().endsWith(".desktop",Qt::CaseInsensitive)
        || item.mimetype()=="application/x-desktop";
}
}

DesktopFiles::DesktopFiles(QQuickView *window,WallpaperController *wallpaper,const QString &directory)
    :QObject(window),m_window(window),m_wallpaper(wallpaper),
      m_directory(QUrl::fromLocalFile(QDir(directory).absolutePath())),
      m_lister(new KDirLister(this)),m_newMenu(new KNewFileMenu(this))
{
    QSettings settings(settingsPath(),QSettings::IniFormat);
    if(settings.value("Directory").toString()==m_directory.toLocalFile()) {
        const auto positions=settings.value("Positions").toMap();
        QSet<int> occupied;
        for(auto it=positions.begin();it!=positions.end();++it) {
            bool valid=false;
            const int slot=it.value().toInt(&valid);
            if(valid && slot>=0 && slot<100000 && !occupied.contains(slot)) {
                m_positions.insert(it.key(),slot); occupied.insert(slot);
            }
        }
    }
    window->engine()->addImageProvider("desktopicon",new ThemeIcons);
    window->installEventFilter(this);
    m_newMenu->setWorkingDirectory(m_directory);
    m_lister->setAutoUpdate(true);
    connect(m_lister,&KDirLister::itemsAdded,this,[this]{QTimer::singleShot(0,this,&DesktopFiles::refresh);});
    connect(m_lister,&KDirLister::itemsDeleted,this,[this]{QTimer::singleShot(0,this,&DesktopFiles::refresh);});
    connect(m_lister,&KDirLister::completed,this,[this]{refresh();});
    connect(m_lister,&KDirLister::refreshItems,this,[this](const QList<QPair<KFileItem,KFileItem>> &pairs){
        for(const auto &pair:pairs) {
            const auto old=pair.first.url().toLocalFile(), next=pair.second.url().toLocalFile();
            if(old!=next && m_positions.contains(old) && !m_positions.contains(next)) {
                m_positions.insert(next,m_positions.take(old));
                for(auto &selected:m_selection) if(selected==old)selected=next;
            }
        }
        QTimer::singleShot(0,this,&DesktopFiles::refresh);
    });
    // Never create or rewrite the user's XDG configuration. An absent desktop
    // directory is created only when the user explicitly requests it.
    auto *watcher=new QFileSystemWatcher(this);
    auto *refreshTimer=new QTimer(this);
    refreshTimer->setSingleShot(true);refreshTimer->setInterval(200);
    const auto parent=QFileInfo(directory).absolutePath();
    if(parent!=directory && QFileInfo(parent).isDir()) watcher->addPath(parent);
    if(QFileInfo(directory).isDir()) {
        watcher->addPath(directory);m_lister->openUrl(m_directory);
    }
    connect(watcher,&QFileSystemWatcher::directoryChanged,refreshTimer,[refreshTimer]{refreshTimer->start();});
    connect(refreshTimer,&QTimer::timeout,this,[this,watcher,directory]{
        if(QFileInfo(directory).isDir()) {
            if(!watcher->directories().contains(directory)) {
                watcher->addPath(directory);m_lister->openUrl(m_directory);
            } else m_lister->updateDirectory(m_directory);
        } else {
            m_items.clear();setSelection({});rebuild();
        }
    });
    qInfo("UNITYQT_DESKTOP_FILES_READY");
}
DesktopFiles::~DesktopFiles() { delete m_menu.data(); }
int DesktopFiles::lastSlot() const {
    int slot=-1; for(const auto &entry:m_entries) slot=qMax(slot,entry.toMap().value("slot").toInt()); return slot;
}
void DesktopFiles::persist() {
    QVariantMap positions;
    for(auto it=m_positions.begin();it!=m_positions.end();++it) positions.insert(it.key(),it.value());
    QSettings settings(settingsPath(),QSettings::IniFormat);
    settings.setValue("Directory",m_directory.toLocalFile());
    settings.setValue("Positions",positions);
    settings.sync();
    if(settings.status()!=QSettings::NoError) qWarning("UNITYQT_DESKTOP_POSITION_SAVE_FAILED");
}
void DesktopFiles::refresh() {
    m_items.clear();
    for(const auto &item:m_lister->items()) {
        const auto path=item.url().toLocalFile();
        if(!path.isEmpty() && (QFileInfo::exists(path) || QFileInfo(path).isSymLink())) m_items.insert(path,item);
    }
    // Initial listing can arrive in batches. Retain stored slots until listing
    // completes; only discard absent entries once the lister is finished.
    if(m_lister->isFinished()) {
        for(auto it=m_positions.begin();it!=m_positions.end();) {
            if(!m_items.contains(it.key())) it=m_positions.erase(it); else ++it;
        }
    }
    auto keys=m_items.keys();
    std::sort(keys.begin(),keys.end(),[this](const auto &a,const auto &b){
        return QString::localeAwareCompare(m_items.value(a).text(),m_items.value(b).text())<0;
    });
    QSet<int> used;
    for(int slot:m_positions) used.insert(slot);
    int slot=0;
    for(const auto &path:keys) if(!m_positions.contains(path)) {
        while(used.contains(slot)) ++slot;
        m_positions.insert(path,slot); used.insert(slot++);
    }
    setSelection(m_selection);
    rebuild();
    if(m_lister->isFinished()) persist();
}
void DesktopFiles::rebuild() {
    QVariantList entries;
    for(auto it=m_items.begin();it!=m_items.end();++it) {
        const auto &item=it.value();
        entries.append(QVariantMap{{"path",it.key()},{"name",item.text()},
            {"icon",QString::fromLatin1(QUrl::toPercentEncoding(item.iconName()))},
            {"slot",m_positions.value(it.key())},{"folder",item.isDir()}});
    }
    std::sort(entries.begin(),entries.end(),[](const auto &a,const auto &b){
        return a.toMap().value("slot").toInt()<b.toMap().value("slot").toInt();
    });
    if(entries!=m_entries) {m_entries=entries; emit entriesChanged();}
}
void DesktopFiles::setSelection(const QStringList &paths) {
    QStringList result;
    for(const auto &path:paths) if(m_items.contains(path) && !result.contains(path)) result.append(path);
    if(result!=m_selection) {m_selection=result; emit selectionChanged();}
}
void DesktopFiles::clearSelection() {setSelection({});m_anchor.clear();}
void DesktopFiles::selectAll() {setSelection(m_items.keys());}
void DesktopFiles::select(const QString &path,int modifiers) {
    if(!m_items.contains(path)) return;
    if((modifiers&Qt::ShiftModifier) && m_items.contains(m_anchor)) {
        const int first=qMin(m_positions.value(path),m_positions.value(m_anchor));
        const int last=qMax(m_positions.value(path),m_positions.value(m_anchor));
        QStringList paths=(modifiers&Qt::ControlModifier)?m_selection:QStringList{};
        for(auto it=m_items.begin();it!=m_items.end();++it)
            if(m_positions.value(it.key())>=first && m_positions.value(it.key())<=last) paths.append(it.key());
        setSelection(paths);
    } else if(modifiers&Qt::ControlModifier) {
        auto paths=m_selection;
        if(!paths.removeOne(path)) paths.append(path);
        setSelection(paths); m_anchor=path;
    } else {setSelection({path});m_anchor=path;}
}
void DesktopFiles::selectSlots(int left,int top,int right,int bottom,int columns,bool extend) {
    if(columns<=0)return;
    QStringList paths=extend?m_selection:QStringList{};
    for(auto it=m_items.begin();it!=m_items.end();++it) {
        const int slot=m_positions.value(it.key());
        if(slot%columns>=left && slot%columns<=right && slot/columns>=top && slot/columns<=bottom)
            paths.append(it.key());
    }
    setSelection(paths);
}
QString DesktopFiles::pathAtSlot(int slot) const {
    for(auto it=m_items.begin();it!=m_items.end();++it) if(m_positions.value(it.key())==slot)return it.key();
    return {};
}
void DesktopFiles::navigate(int delta,bool extend) {
    if(m_entries.isEmpty())return;
    int slot=m_selection.isEmpty()?m_entries.first().toMap().value("slot").toInt():m_positions.value(m_selection.last())+delta;
    slot=qBound(0,slot,lastSlot());
    auto path=pathAtSlot(slot);
    while(path.isEmpty() && slot>=0 && slot<=lastSlot()) {slot+=delta<0?-1:1;path=pathAtSlot(slot);}
    if(!path.isEmpty()) select(path,extend?Qt::ShiftModifier:Qt::NoModifier);
}
QList<QUrl> DesktopFiles::urls() const {
    QList<QUrl> result;
    for(const auto &path:m_selection) if(m_items.contains(path)) result.append(m_items.value(path).url());
    return result;
}
KFileItemList DesktopFiles::selectedItems() const {
    KFileItemList result;
    for(const auto &path:m_selection) if(m_items.contains(path)) result.append(m_items.value(path));
    return result;
}
void DesktopFiles::configureJob(KJob *job) {
    job->setUiDelegate(KIO::createDefaultJobUiDelegate(KJobUiDelegate::AutoHandlingEnabled,nullptr));
    KJobWindows::setWindow(job,m_window);
}
void DesktopFiles::openUrl(const QUrl &url) {
    auto *job=new KIO::OpenUrlJob(url);
    configureJob(job);
    job->setRunExecutables(false);
    job->setShowOpenOrExecuteDialog(true);
    job->start();
}
void DesktopFiles::open() {for(const auto &url:urls()) openUrl(url);}
void DesktopFiles::cutOrCopy(bool cut) {
    if(urls().isEmpty())return;
    auto *data=new QMimeData;
    data->setUrls(urls());
    KIO::setClipboardDataCut(data,cut);
    QApplication::clipboard()->setMimeData(data);
}
void DesktopFiles::pasteInto(const QUrl &dir) {
    if(!QFileInfo(dir.toLocalFile()).isDir()) return;
    const auto *data=QApplication::clipboard()->mimeData();
    if(data && canPaste()) configureJob(KIO::paste(data,dir));
}
void DesktopFiles::paste() {pasteInto(m_directory);}
void DesktopFiles::rename() {
    const auto items=selectedItems();
    if(items.size()!=1)return;
    const auto item=items.first();
    bool ok=false;
    const auto name=QInputDialog::getText(nullptr,tr("Rename"),tr("New name:"),QLineEdit::Normal,item.name(),&ok);
    if(!ok || name==item.name())return;
    if(name.isEmpty() || name=="." || name==".." || name.contains('/') || name.contains(QChar::Null)) {
        QMessageBox::warning(nullptr,tr("Rename"),tr("Not a valid file name."));return;
    }
    const auto target=QUrl::fromLocalFile(QDir(m_directory.toLocalFile()).filePath(name));
    if(QFileInfo::exists(target.toLocalFile()) || QFileInfo(target.toLocalFile()).isSymLink()) {
        QMessageBox::warning(nullptr,tr("Rename"),tr("An item with that name already exists."));return;
    }
    configureJob(KIO::moveAs(item.url(),target));
}
void DesktopFiles::trash() {
    const auto selected=urls(); if(selected.isEmpty())return;
    if(QMessageBox::question(nullptr,tr("Move to Trash"),tr("Move %n selected item(s) to Trash?",nullptr,selected.size()),
        QMessageBox::Yes|QMessageBox::Cancel,QMessageBox::Cancel)!=QMessageBox::Yes)return;
    // Deliberately no DeleteOrTrashJob: that class can offer permanent deletion
    // if no Trash exists. This operation must only ever trash.
    configureJob(KIO::trash(selected));
}
void DesktopFiles::createFolder() {
    if(!QFileInfo(m_directory.toLocalFile()).isDir()) {
        if(QMessageBox::question(nullptr,tr("Desktop Folder"),tr("Create the configured Desktop directory?"))!=QMessageBox::Yes)return;
        if(!QDir().mkpath(m_directory.toLocalFile())) {QMessageBox::warning(nullptr,tr("Desktop Folder"),tr("Could not create the directory."));return;}
        m_lister->openUrl(m_directory);
    }
    m_newMenu->createDirectory();
}
void DesktopFiles::arrange(int mode) {
    auto keys=m_items.keys();
    std::sort(keys.begin(),keys.end(),[this,mode](const QString &a,const QString &b){
        const auto first=m_items.value(a),second=m_items.value(b);
        if(mode==1 && first.isDir()!=second.isDir())return first.isDir();
        if(mode==2 && first.mimetype()!=second.mimetype())return first.mimetype()<second.mimetype();
        const int cmp=QString::localeAwareCompare(first.text(),second.text());
        return cmp==0?a<b:cmp<0;
    });
    m_positions.clear();
    for(int i=0;i<keys.size();++i)m_positions.insert(keys[i],i);
    persist();rebuild();
}
void DesktopFiles::menu(int x,int y,const QString &path) {
    if(!path.isEmpty() && !m_selection.contains(path))select(path,0);
    if(path.isEmpty())clearSelection();
    delete m_menu.data();
    auto *menu=new QMenu;
    m_menu=menu;
    menu->setScreen(m_window->screen());menu->winId();
    menu->windowHandle()->setTransientParent(m_window);
    if(path.isEmpty()) {
        menu->addAction(tr("Create Folder…"),this,&DesktopFiles::createFolder);
        m_newMenu->checkUpToDate();
        // Native KDE templates, including any user-installed XDG templates.
        auto *templates=menu->addAction(tr("Create Document"));
        templates->setMenu(m_newMenu->menu());
        templates->setEnabled(QFileInfo(m_directory.toLocalFile()).isDir());
        auto *pasteAction=menu->addAction(tr("Paste"),this,&DesktopFiles::paste);
        pasteAction->setEnabled(canPaste());
        auto *sort=menu->addMenu(tr("Arrange Icons"));
        sort->addAction(tr("By Name"),this,[this]{arrange(0);});
        sort->addAction(tr("Folders First"),this,[this]{arrange(1);});
        sort->addAction(tr("By Type"),this,[this]{arrange(2);});
        menu->addAction(tr("Open Desktop Folder"),this,[this]{openUrl(m_directory);});
        if(m_wallpaper) {
            menu->addSeparator();
            menu->addAction(tr("Change Desktop Background…"),m_wallpaper,&WallpaperController::choose);
            auto *clear=menu->addAction(tr("Clear Background"),m_wallpaper,&WallpaperController::clear);
            clear->setEnabled(!m_wallpaper->wallpaper().isEmpty());
        }
    } else {
        menu->addAction(tr("Open"),this,&DesktopFiles::open);
        const auto items=selectedItems();
        bool safeOpenWith=!items.isEmpty();
        for(const auto &item:items) if(item.isDir() || isShortcut(item))safeOpenWith=false;
        if(safeOpenWith) {
            auto *actions=new KFileItemActions(menu);
            actions->setItemListProperties(KFileItemListProperties(items));
            actions->insertOpenWithActionsTo(nullptr,menu,{});
        }
        menu->addSeparator();
        menu->addAction(tr("Cut"),this,[this]{cutOrCopy(true);});
        menu->addAction(tr("Copy"),this,[this]{cutOrCopy(false);});
        if(items.size()==1 && items.first().isDir()) {
            auto *pasteAction=menu->addAction(tr("Paste"),this,[this,url=items.first().url()]{pasteInto(url);});
            pasteAction->setEnabled(canPaste());
        }
        menu->addAction(tr("Rename…"),this,&DesktopFiles::rename)->setEnabled(items.size()==1);
        menu->addAction(tr("Move to Trash"),this,&DesktopFiles::trash);
        menu->addSeparator();
        menu->addAction(tr("Properties"),this,[this]{KPropertiesDialog::showDialog(selectedItems(),nullptr,false);});
    }
    menu->popup(m_window->mapToGlobal(QPoint(x,y)));
    if(menu->isVisible()) qInfo(path.isEmpty()?"UNITYQT_WALLPAPER_MENU":"UNITYQT_DESKTOP_ITEM_MENU");
}
void DesktopFiles::reposition(const QStringList &paths,int slot) {
    if(paths.isEmpty() || slot<0 || slot>=100000)return;
    // Keep the group together and never overlap another icon. If needed, find the
    // next free slot for each dragged item.
    QSet<int> used;
    for(auto it=m_positions.begin();it!=m_positions.end();++it) if(!paths.contains(it.key()))used.insert(it.value());
    for(const auto &path:paths) if(m_items.contains(path)) {
        while(used.contains(slot))++slot;
        m_positions.insert(path,slot);used.insert(slot++);
    }
    persist();rebuild();
}
void DesktopFiles::startDrag(const QString &path) {
    if(!m_items.contains(path) || !m_dragPaths.isEmpty())return;
    if(!m_selection.contains(path))select(path,0);
    m_dragPaths=m_selection;
    m_dragPaths.removeOne(path);m_dragPaths.prepend(path);
    auto *drag=new QDrag(m_window);
    auto *mime=new QMimeData;
    mime->setUrls(urls());
    drag->setMimeData(mime);
    drag->setPixmap(QIcon::fromTheme(m_items.value(path).iconName()).pixmap(48,48));
    drag->exec(Qt::CopyAction|Qt::MoveAction|Qt::LinkAction,Qt::MoveAction);
    drag->deleteLater();
    m_dragPaths.clear();
}
bool DesktopFiles::eventFilter(QObject *object,QEvent *event) {
    if(object!=m_window || !m_window->rootObject())return false;
    const auto type=event->type();
    if(type!=QEvent::DragEnter && type!=QEvent::DragMove && type!=QEvent::Drop)return false;
    auto *drop=static_cast<QDropEvent*>(event);
    if(!drop->mimeData()->hasUrls())return false;
    const auto root=m_window->rootObject();
    const auto pos=drop->position();
    if(pos.x()<64 || pos.y()<24)return false;
    const int columns=root->property("iconColumns").toInt();
    if(columns<=0)return false;
    const int column=qBound(0,int((pos.x()-64)/root->property("cellWidth").toInt()),columns-1);
    const int row=int((pos.y()-24+root->property("iconScroll").toReal())/root->property("cellHeight").toInt());
    const int slot=row*columns+column;
    if(type!=QEvent::Drop) {drop->acceptProposedAction();return true;}
    const auto path=pathAtSlot(slot);
    const bool folder=m_items.contains(path) && m_items.value(path).isDir() && !m_dragPaths.contains(path);
    if(!m_dragPaths.isEmpty() && !folder) {
        reposition(m_dragPaths,slot);
        drop->setDropAction(Qt::MoveAction);drop->accept();return true;
    }
    const auto dest=folder?m_items.value(path).url():m_directory;
    if(!QFileInfo(dest.toLocalFile()).isDir())return false;
    auto *job=KIO::drop(drop,dest);
    configureJob(job);
    drop->acceptProposedAction();return true;
}
