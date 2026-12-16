#include "desktop-files.h"
#include "wallpaper-controller.h"
#include <KDirLister>
#include <KDirModel>
#include <KDesktopFile>
#include <KFileUtils>
#include <KUrlMimeData>
#include <KIO/RenameFileDialog>
#include <KIO/FileUndoManager>
#include <KIO/PreviewJob>
#include <QActionGroup>
#include <QCollator>
#include <QProgressDialog>
#include <QKeySequence>
#include <climits>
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
#include <QImageReader>
#include <cmath>
#include <QIcon>
#include <QDialog>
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

// Slot metadata adapter only; KDE's KDirModel owns the actual file model and
// decoration data. Incremental Qt model updates avoid resetting every icon
// and its hover/focus state whenever a file or preview changes.
class DesktopEntryModel final : public QAbstractListModel {
public:
    explicit DesktopEntryModel(QObject *parent):QAbstractListModel(parent) {}
    int rowCount(const QModelIndex &parent={}) const override {return parent.isValid()?0:m_rows.size();}
    QVariant data(const QModelIndex &idx,int role) const override {
        return idx.isValid() && idx.row()<m_rows.size() && role==Qt::UserRole+1 ? m_rows.at(idx.row()) : QVariant{};
    }
    QHash<int,QByteArray> roleNames() const override {return {{Qt::UserRole+1,"entry"}};}
    void sync(const QVariantList &rows) {
        QSet<QString> desired;
        for(const auto &row:rows)desired.insert(row.toMap().value("path").toString());
        for(int i=m_rows.size()-1;i>=0;--i)if(!desired.contains(m_rows.at(i).toMap().value("path").toString())) {
            beginRemoveRows({},i,i);m_rows.removeAt(i);endRemoveRows();
        }
        for(int i=0;i<rows.size();++i) {
            const auto key=rows.at(i).toMap().value("path").toString();
            int found=-1;
            for(int j=i;j<m_rows.size();++j)if(m_rows.at(j).toMap().value("path").toString()==key){found=j;break;}
            if(found<0) {beginInsertRows({},i,i);m_rows.insert(i,rows.at(i));endInsertRows();}
            else {
                if(found!=i) {beginMoveRows({},found,found,{},i);m_rows.move(found,i);endMoveRows();}
                if(m_rows.at(i)!=rows.at(i)) {m_rows[i]=rows.at(i);emit dataChanged(index(i),index(i),{Qt::UserRole+1});}
            }
        }
    }
private:
    QVariantList m_rows;
};

namespace {
QString settingsPath() {
    return QDir(QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation))
        .filePath("unityqt-desktop-icons.ini");
}
// KDirModel is the same public KDE directory/decoration model used by Folder
// View. In particular it resolves custom icons and native overlay emblems.
class NativeIcons final : public QQuickImageProvider {
public:
    explicit NativeIcons(KDirModel *model):QQuickImageProvider(QQuickImageProvider::Pixmap),m_model(model) {}
    QPixmap requestPixmap(const QString &id,QSize *size,const QSize &requested) override {
        const auto path=QString::fromUtf8(QByteArray::fromBase64(id.section('/',0,0).toLatin1(),QByteArray::Base64UrlEncoding));
        QIcon icon;
        if(m_model) {
            const auto index=m_model->indexForUrl(QUrl::fromLocalFile(path));
            if(index.isValid()) icon=qvariant_cast<QIcon>(index.data(Qt::DecorationRole));
        }
        if(icon.isNull()) icon=QApplication::style()->standardIcon(QFileInfo(path).isDir()?QStyle::SP_DirIcon:QStyle::SP_FileIcon);
        const auto pix=icon.pixmap(requested.isValid()?requested:QSize(96,96));
        if(size) *size=pix.size();
        return pix;
    }
private:
    QPointer<KDirModel> m_model;
};
QString displayName(const KFileItem &item) {
    // Only present an application's trusted display name; untrusted shortcuts
    // retain their actual filename and KDirModel's trust warning overlay.
    if(item.isDesktopFile() && KDesktopFile::isAuthorizedDesktopFile(item.localPath())) {
        const KDesktopFile file(item.localPath());
        const auto name=file.readName();
        if(!name.isEmpty()) return name;
    }
    return item.text();
}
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
      m_entryModel(new DesktopEntryModel(this)),m_dirModel(new KDirModel(this)),m_lister(m_dirModel->dirLister()),m_newMenu(new KNewFileMenu(this))
{
    QSettings settings(settingsPath(),QSettings::IniFormat);
    m_iconSize=qBound(32,settings.value("IconSize",64).toInt(),96);
    m_showHidden=settings.value("ShowHidden",false).toBool();
    m_showPreviews=settings.value("ShowPreviews",true).toBool();
    m_lister->setShowHiddenFiles(m_showHidden);
    connect(QApplication::clipboard(),&QClipboard::dataChanged,this,&DesktopFiles::clipboardChanged);
    if(settings.value("Directory").toString()==m_directory.toLocalFile()) {
        m_positionColumns=qMax(0,settings.value("PositionColumns",0).toInt());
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
    window->engine()->addImageProvider("desktopicon",new NativeIcons(m_dirModel));
    window->installEventFilter(this);
    m_newMenu->setWorkingDirectory(m_directory);
    m_lister->setAutoUpdate(true);
    connect(m_lister,&KDirLister::itemsAdded,this,[this]{QTimer::singleShot(0,this,&DesktopFiles::refresh);});
    connect(m_lister,&KDirLister::itemsDeleted,this,[this]{QTimer::singleShot(0,this,&DesktopFiles::refresh);});
    connect(m_lister,&KDirLister::completed,this,[this]{refresh();});
    connect(m_lister,&KDirLister::refreshItems,this,[this](const QList<QPair<KFileItem,KFileItem>> &pairs){
        for(const auto &pair:pairs) {
            const auto old=pair.first.url().toLocalFile(), next=pair.second.url().toLocalFile();
            m_previewRequested.remove(old);m_previewRequested.remove(next);
            ++m_previewVersions[next];
            if(old!=next && m_positions.contains(old) && !m_positions.contains(next)) {
                m_positions.insert(next,m_positions.take(old));
                for(auto &selected:m_selection) if(selected==old)selected=next;
                if(m_current==old)m_current=next;
                if(m_anchor==old)m_anchor=next;
                emit selectionChanged();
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
QAbstractItemModel *DesktopFiles::entryModel() const {return m_entryModel;}
int DesktopFiles::lastSlot() const {
    int slot=-1; for(const auto &entry:m_entries) slot=qMax(slot,entry.toMap().value("slot").toInt()); return slot;
}
void DesktopFiles::persist() {
    QVariantMap positions;
    for(auto it=m_positions.begin();it!=m_positions.end();++it) positions.insert(it.key(),it.value());
    QSettings settings(settingsPath(),QSettings::IniFormat);
    settings.setValue("Directory",m_directory.toLocalFile());
    settings.setValue("IconSize",m_iconSize);
    settings.setValue("ShowHidden",m_showHidden);
    settings.setValue("ShowPreviews",m_showPreviews);
    settings.setValue("Positions",positions);
    settings.setValue("PositionColumns",m_positionColumns);
    settings.sync();
    if(settings.status()!=QSettings::NoError) qWarning("UNITYQT_DESKTOP_POSITION_SAVE_FAILED");
}
void DesktopFiles::refresh() {
    // Wait for the actual output grid and complete listing before migrating
    // saved positions; a partially listed directory must not compact slots.
    if(!m_columns || !m_rows || !m_lister->isFinished())return;
    m_items.clear();
    for(const auto &item:m_lister->items()) {
        const auto path=item.url().toLocalFile();
        if(!path.isEmpty() && (QFileInfo::exists(path) || QFileInfo(path).isSymLink())) m_items.insert(path,item);
    }
    for(auto it=m_previewRequested.begin();it!=m_previewRequested.end();) {
        if(!m_items.contains(*it)) it=m_previewRequested.erase(it); else ++it;
    }
    // Initial listing can arrive in batches. Retain stored slots until listing
    // completes; only discard absent entries once the lister is finished.
    if(m_lister->isFinished()) {
        for(auto it=m_positions.begin();it!=m_positions.end();) {
            if(!m_items.contains(it.key()) && !QFileInfo::exists(it.key()) && !QFileInfo(it.key()).isSymLink()) it=m_positions.erase(it); else ++it;
        }
    }
    auto keys=m_items.keys();
    std::sort(keys.begin(),keys.end(),[this](const auto &a,const auto &b){
        QCollator collator;collator.setNumericMode(true);collator.setCaseSensitivity(Qt::CaseInsensitive);
        return collator.compare(displayName(m_items.value(a)),displayName(m_items.value(b)))<0;
    });
    normalizePositions(keys);
    // KDE's asynchronous preview worker, respecting its plugin and size policy.
    KFileItemList previews;
    if(m_showPreviews && m_lister->isFinished() && !m_items.isEmpty()) {
        for(const auto &path:keys) {
            const auto item=m_items.value(path);
            if(!item.isDir() && item.mimetype().startsWith("image/") && !m_previewRequested.contains(path)) {
                previews.append(item);m_previewRequested.insert(path);
            }
        }
        if(!previews.isEmpty() && !KIO::PreviewJob::defaultPlugins().isEmpty()) {
            auto *job=KIO::filePreview(previews,QSize(192,192));
            connect(job,&KIO::PreviewJob::gotPreview,this,[this](const KFileItem &item,const QPixmap &pix){
                const auto path=item.localPath();
                if(!m_showPreviews || !m_items.contains(path) || m_items.value(path).time(KFileItem::ModificationTime)!=item.time(KFileItem::ModificationTime))return;
                const auto idx=m_dirModel->indexForUrl(item.url());
                if(idx.isValid()) {
                    m_dirModel->setData(idx,QIcon(pix),Qt::DecorationRole);
                    ++m_previewVersions[path];rebuild();
                }
            });
        }
    }
    if(!m_items.contains(m_current))m_current.clear();
    setSelection(m_selection);
    rebuild();
    if(m_lister->isFinished()) persist();
}
void DesktopFiles::rebuild() {
    QVariantList entries;
    for(auto it=m_items.begin();it!=m_items.end();++it) {
        const auto &item=it.value();
        entries.append(QVariantMap{{"path",it.key()},{"name",displayName(item)},
            {"fileName",item.text()},{"type",item.mimeComment()},{"hidden",item.isHidden()},
            {"icon",QString::fromLatin1(it.key().toUtf8().toBase64(QByteArray::Base64UrlEncoding|QByteArray::OmitTrailingEquals))+"/"+QString::number(m_previewVersions.value(it.key()))},
            {"slot",m_positions.value(it.key())},{"folder",item.isDir()}});
    }
    std::sort(entries.begin(),entries.end(),[](const auto &a,const auto &b){
        return a.toMap().value("slot").toInt()<b.toMap().value("slot").toInt();
    });
    if(entries!=m_entries) {m_entries=entries;m_entryModel->sync(entries); emit entriesChanged();}
}
void DesktopFiles::setSelection(const QStringList &paths) {
    QStringList result;
    for(const auto &path:paths) if(m_items.contains(path) && !result.contains(path)) result.append(path);
    if(result!=m_selection) {m_selection=result; emit selectionChanged();}
}
void DesktopFiles::clearSelection() {m_anchor.clear();m_current.clear();setSelection({});emit selectionChanged();}
void DesktopFiles::selectAll() {setSelection(m_items.keys());}
void DesktopFiles::select(const QString &path,int modifiers) {
    if(!m_items.contains(path)) return;
    m_current=path;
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
    emit selectionChanged();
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
    if(!m_items.contains(m_current)) {
        select(m_entries.first().toMap().value("path").toString(),0);
        return;
    }
    const int cols=qMax(1,m_window->rootObject()->property("iconColumns").toInt());
    const int origin=m_positions.value(m_current);
    QString best;
    int bestPrimary=INT_MAX,bestSecondary=INT_MAX;
    for(auto it=m_items.begin();it!=m_items.end();++it) {
        const int slot=m_positions.value(it.key());
        const int dx=slot%cols-origin%cols,dy=slot/cols-origin/cols;
        const bool horizontal=qAbs(delta)==1;
        const int primary=(horizontal?dx:dy)*(delta<0?-1:1);
        const int secondary=qAbs(horizontal?dy:dx);
        if(primary>0 && (secondary<bestSecondary || (secondary==bestSecondary && primary<bestPrimary))) {
            best=it.key();bestPrimary=primary;bestSecondary=secondary;
        }
    }
    if(!best.isEmpty())select(best,extend?Qt::ShiftModifier:Qt::NoModifier);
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
    const KFileItemListProperties props(selectedItems());
    if(cut ? !props.supportsMoving() : !props.supportsReading())return;
    auto *data=new QMimeData;
    KUrlMimeData::setUrls(urls(),urls(),data);
    if(QGuiApplication::platformName().startsWith("wayland")) KUrlMimeData::exportUrlsToPortal(data);
    KIO::setClipboardDataCut(data,cut);
    QApplication::clipboard()->setMimeData(data);
}
// Show native Qt progress only for sustained transfers, and never while a
// naming/conflict dialog is waiting for input. The KIO job remains cancellable.
void DesktopFiles::trackTransfer(KJob *job) {
    if(!job)return;
    auto *timer=new QTimer(job);
    timer->setInterval(1200);
    auto create=[this,job,timer]() {
        if(QApplication::activeModalWidget())return;
        for(auto *widget:QApplication::topLevelWidgets())
            if(widget->isVisible() && qobject_cast<QDialog*>(widget))return;
        timer->stop();
        auto *progress=new QProgressDialog(tr("Transferring files…"),tr("Cancel"),0,100);
        progress->setWindowTitle(tr("File Transfer"));
        progress->setAttribute(Qt::WA_DeleteOnClose);
        progress->setWindowModality(Qt::NonModal);
        progress->setMinimumDuration(0);
        progress->setAutoClose(false);
        progress->setAutoReset(false);
        progress->setValue(int(job->percent()));
        progress->winId();
        progress->windowHandle()->setTransientParent(m_window);
        connect(job,&KJob::percentChanged,progress,[progress](KJob *,unsigned long p){progress->setValue(int(p));});
        connect(job,&KJob::finished,progress,[job,progress]{
            QObject::disconnect(progress,nullptr,job,nullptr);progress->close();
        });
        connect(progress,&QProgressDialog::canceled,job,[job]{job->kill(KJob::EmitResult);});
        progress->show();
    };
    connect(timer,&QTimer::timeout,this,create);timer->start();
}
void DesktopFiles::duplicateInto(const QList<QUrl> &sources,const QUrl &dir) {
    for(const auto &src:sources) {
        const auto name=KFileUtils::suggestName(dir,src.fileName());
        const auto dest=QUrl::fromLocalFile(QDir(dir.toLocalFile()).filePath(name));
        auto *job=KIO::copyAs(src,dest,KIO::HideProgressInfo);
        job->setAutoRename(true); // race-safe: a concurrent new file must not be overwritten.
        configureJob(job);
        KIO::FileUndoManager::self()->recordJob(KIO::FileUndoManager::Copy,{src},dir,job);
        trackTransfer(job);
    }
}
void DesktopFiles::duplicate() {duplicateInto(urls(),m_directory);}
void DesktopFiles::pasteInto(const QUrl &dir) {
    if(!QFileInfo(dir.toLocalFile()).isDir()) return;
    const auto *data=QApplication::clipboard()->mimeData();
    if(!data || !canPaste())return;
    if(data->hasUrls()) {
        const auto source=KUrlMimeData::urlsFromMimeData(data,KUrlMimeData::PreferLocalUrls);
        bool cut=KIO::isClipboardDataCut(data);
        QList<QUrl> same,other;
        const auto dest=QFileInfo(dir.toLocalFile()).canonicalFilePath();
        for(const auto &url:source) {
            if(url.isLocalFile() && QFileInfo(url.toLocalFile()).absoluteDir().canonicalPath()==dest) same.append(url);
            else other.append(url);
        }
        if(!cut && !same.isEmpty())duplicateInto(same,dir);
        if(other.isEmpty())return; // cut/paste in its own directory is a no-op
        // Native KIO PasteJob retains clipboard updates and undo semantics.
        // Use it unchanged for the ordinary case; mixed clipboard entries
        // exclude the already-handled same-directory items.
        if(same.isEmpty()) {
            auto *job=KIO::paste(data,dir,KIO::HideProgressInfo);
            configureJob(job);
            connect(job,&KIO::PasteJob::copyJobStarted,this,[this](KIO::CopyJob *copy){trackTransfer(copy);});
        } else {
            // PasteJob stores a pointer to the mime data until its asynchronous start.
            auto *jobData=new QMimeData;
            KUrlMimeData::setUrls(other,other,jobData);KIO::setClipboardDataCut(jobData,cut);
            auto *job=KIO::paste(jobData,dir,KIO::HideProgressInfo);
            jobData->setParent(job);
            configureJob(job);
            connect(job,&KIO::PasteJob::copyJobStarted,this,[this](KIO::CopyJob *copy){trackTransfer(copy);});
        }
    } else {
        configureJob(KIO::paste(data,dir,KIO::HideProgressInfo));
    }
}
void DesktopFiles::paste() {pasteInto(m_directory);}
void DesktopFiles::rename() {
    const auto items=selectedItems();
    if(items.isEmpty() || !KFileItemListProperties(items).supportsMoving())return;
    auto *dialog=new KIO::RenameFileDialog(items,nullptr);
    dialog->winId();dialog->windowHandle()->setTransientParent(m_window);
    dialog->show();
}
bool DesktopFiles::renameInline(const QString &path,const QString &name) {
    if(m_selection!=QStringList{path} || !m_items.contains(path) ||
       !KFileItemListProperties(selectedItems()).supportsMoving())return false;
    if(name==QFileInfo(path).fileName())return true;
    if(name.isEmpty() || name=="." || name==".." || name.contains('/') || name.contains(QChar(u'\0'))) {
        QMessageBox::warning(nullptr,tr("Rename"),tr("Enter a valid filename."));
        return false;
    }
    const auto source=m_items.value(path).url();
    const auto target=QUrl::fromLocalFile(QFileInfo(path).absoluteDir().filePath(name));
    if(QFileInfo::exists(target.toLocalFile()) || QFileInfo(target.toLocalFile()).isSymLink()) {
        QMessageBox::warning(nullptr,tr("Rename"),tr("A file or folder with that name already exists."));
        return false;
    }
    auto *job=KIO::moveAs(source,target,KIO::HideProgressInfo);
    configureJob(job);
    KIO::FileUndoManager::self()->recordJob(KIO::FileUndoManager::Rename,{source},target,job);
    const int oldSlot=m_positions.value(path,-1);
    connect(job,&KJob::result,this,[this,path,target,oldSlot](KJob *finished) {
        if(finished->error() || oldSlot<0)return;
        const auto next=target.toLocalFile();
        // KDirLister may already have processed the rename notification.
        const auto occupant=pathAtSlot(oldSlot);
        if(occupant.isEmpty() || occupant==path || occupant==next) {
            m_positions.remove(path);m_positions.insert(next,oldSlot);
        }
        QTimer::singleShot(0,this,&DesktopFiles::refresh);
    });
    return true;
}
void DesktopFiles::properties() {
    const auto items=selectedItems();
    if(!items.isEmpty()) KPropertiesDialog::showDialog(items,nullptr,false);
}
void DesktopFiles::undo() {
    auto *manager=KIO::FileUndoManager::self();
    if(manager->isUndoAvailable())manager->undo();
}
// Only label contrast uses this small cached sample. Wallpaper selection,
// persistence and the existing tint remain entirely unchanged.
bool DesktopFiles::lightWallpaperRegion(const QUrl &source,const QRectF &normalized) {
    if(m_labelWallpaper!=source) {
        m_labelWallpaper=source;m_labelSample=QImage();
        if(source.isLocalFile()) {
            QImageReader reader(source.toLocalFile());reader.setAutoTransform(true);
            const auto size=reader.size();
            if(size.isValid() && qint64(size.width())*size.height()<=48000000) {
                reader.setScaledSize(QSize(128,128));
                m_labelSample=reader.read().convertToFormat(QImage::Format_ARGB32);
            }
        }
    }
    if(m_labelSample.isNull() || !normalized.isValid())return false;
    const int w=m_labelSample.width(),h=m_labelSample.height();
    const int left=qBound(0,int(std::floor(normalized.left()*w)),w-1);
    const int right=qBound(left,int(std::ceil(normalized.right()*w)),w-1);
    const int top=qBound(0,int(std::floor(normalized.top()*h)),h-1);
    const int bottom=qBound(top,int(std::ceil(normalized.bottom()*h)),h-1);
    const auto linear=[](double channel){return channel<=0.04045?channel/12.92:std::pow((channel+0.055)/1.055,2.4);};
    double luminance=0;
    int count=0;
    for(int y=top;y<=bottom;++y)for(int x=left;x<=right;++x) {
        const auto p=m_labelSample.pixel(x,y);
        // Composite transparency against the actual solid fallback.
        const double a=qAlpha(p)/255.0;
        const double r=(qRed(p)*a+48*(1-a))/255.0;
        const double g=(qGreen(p)*a+36*(1-a))/255.0;
        const double b=(qBlue(p)*a+45*(1-a))/255.0;
        luminance+=0.2126*linear(r)+0.7152*linear(g)+0.0722*linear(b);++count;
    }
    return count && luminance/count>0.179; // higher contrast of black vs white
}
void DesktopFiles::trash() {
    if(!KFileItemListProperties(selectedItems()).supportsDeleting())return;
    trashUrls(urls());
}
void DesktopFiles::trashUrls(const QList<QUrl> &items) {
    QList<QUrl> selected;
    KFileItemList fileItems;
    for(const auto &url:items) {
        // A launcher drop must contain real local file URLs, not a remote
        // service, trash:/ entry, executable command or filesystem root.
        if(!url.isLocalFile() || QDir::cleanPath(url.toLocalFile())=="/" ||
           (!QFileInfo::exists(url.toLocalFile()) && !QFileInfo(url.toLocalFile()).isSymLink()))return;
        if(selected.contains(url))continue;
        selected.append(url);
        fileItems.append(KFileItem(url));
    }
    if(selected.isEmpty() || !KFileItemListProperties(fileItems).supportsDeleting())return;
    if(QMessageBox::question(nullptr,tr("Move to Trash"),tr("Move %n selected item(s) to Trash?",nullptr,selected.size()),
        QMessageBox::Yes|QMessageBox::Cancel,QMessageBox::Cancel)!=QMessageBox::Yes)return;
    // Deliberately no DeleteOrTrashJob: that class can offer permanent deletion
    // if no Trash exists. This operation must only ever trash.
    auto *job=KIO::trash(selected,KIO::HideProgressInfo);
    configureJob(job);
    KIO::FileUndoManager::self()->recordJob(KIO::FileUndoManager::Trash,selected,QUrl("trash:/"),job);
    trackTransfer(job);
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
        QCollator collator;collator.setNumericMode(true);collator.setCaseSensitivity(Qt::CaseInsensitive);
        const int cmp=collator.compare(displayName(first),displayName(second));
        return cmp==0?a<b:cmp<0;
    });
    if(!m_columns || !m_rows)return;
    m_positions.clear();
    QSet<int> occupied;
    for(const auto &key:keys) {const int slot=availableSlot(occupied);occupied.insert(slot);m_positions.insert(key,slot);}
    persist();rebuild();
}
void DesktopFiles::setGrid(int columns,int rows) {
    if(columns<1 || rows<1 || (columns==m_columns && rows==m_rows))return;
    m_columns=columns;m_rows=rows;
    refresh();
}
int DesktopFiles::availableSlot(const QSet<int> &used) const {
    const int capacity=m_columns*m_rows;
    // Fill each page down the left column before advancing right or to
    // another page. No arbitrary off-screen slot or sparse overflow.
    for(int page=0;;++page)
        for(int col=0;col<m_columns;++col)
            for(int row=0;row<m_rows;++row) {
                const int slot=page*capacity+row*m_columns+col;
                if(!used.contains(slot))return slot;
            }
}
void DesktopFiles::normalizePositions(const QStringList &ordered) {
    const int capacity=m_columns*m_rows;
    const int limit=((ordered.size()+capacity-1)/capacity)*capacity;
    const int oldCols=m_positionColumns>0?m_positionColumns:m_columns;
    QSet<int> used;
    QStringList displaced;
    for(const auto &path:ordered) {
        const int old=m_positions.value(path,-1);
        const int col=old<0?-1:old%oldCols;
        const qint64 slot=old<0?-1:qint64(old/oldCols)*m_columns+col;
        if(col>=0 && col<m_columns && slot>=0 && slot<limit && !used.contains(int(slot))) {
            m_positions[path]=int(slot);used.insert(int(slot));
        } else displaced.append(path);
    }
    for(const auto &path:displaced) {
        const int slot=availableSlot(used);m_positions[path]=slot;used.insert(slot);
    }
    m_positionColumns=m_columns;
}
void DesktopFiles::setIconSize(int size) {
    if(size<32 || size>96 || m_iconSize==size)return;
    m_iconSize=size;persist();emit appearanceChanged();
}
void DesktopFiles::setShowHidden(bool show) {
    if(m_showHidden==show)return;
    m_showHidden=show;m_lister->setShowHiddenFiles(show);m_lister->emitChanges();persist();emit appearanceChanged();
}
void DesktopFiles::refreshView(){m_lister->updateDirectory(m_directory);}
QStringList DesktopFiles::cutPaths() const {
    QStringList paths;const auto *data=QApplication::clipboard()->mimeData();
    if(data && KIO::isClipboardDataCut(data))for(const auto &url:data->urls())if(url.isLocalFile())paths.append(url.toLocalFile());
    return paths;
}
void DesktopFiles::beginBand(bool extend) {m_bandBase=extend?m_selection:QStringList{};if(!extend)clearSelection();}
void DesktopFiles::updateBand(int left,int top,int right,int bottom,int columns) {
    if(columns<=0)return;
    QStringList paths=m_bandBase;
    for(auto it=m_items.begin();it!=m_items.end();++it) {
        const int slot=m_positions.value(it.key());
        if(slot%columns>=left && slot%columns<=right && slot/columns>=top && slot/columns<=bottom)
            paths.append(it.key());
    }
    setSelection(paths);
}
void DesktopFiles::endBand(){m_bandBase.clear();if(!m_selection.isEmpty() && !m_selection.contains(m_current)) {m_current=m_selection.first();m_anchor=m_current;emit selectionChanged();}}
void DesktopFiles::selectByName(const QString &text) {
    if(text.isEmpty())return;
    for(const auto &entry:m_entries) {
        auto row=entry.toMap();
        if(row.value("name").toString().startsWith(text,Qt::CaseInsensitive)) {
            select(row.value("path").toString(),0);return;
        }
    }
}
void DesktopFiles::keyboardMenu() {
    const auto root=m_window->rootObject();if(!root)return;
    const int cols=qMax(1,root->property("iconColumns").toInt());
    const int slot=m_positions.value(m_current,0);
    const int x=root->property("usableLeft").toInt(),y=root->property("usableTop").toInt();
    const int capacity=cols*qMax(1,root->property("iconRows").toInt());
    if(!m_selection.contains(m_current) || slot/capacity!=root->property("currentPage").toInt()) {
        menu(x+16,y+16,{});return;
    }
    menu(x+slot%cols*root->property("cellWidth").toInt()+16,
         y+slot/cols*root->property("cellHeight").toInt()-int(root->property("iconScroll").toReal())+16,m_current);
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
        menu->addAction(QIcon::fromTheme("folder-new"),tr("Create Folder…"),this,&DesktopFiles::createFolder,QKeySequence("Ctrl+Shift+N"));
        m_newMenu->checkUpToDate();
        // Native KDE templates, including any user-installed XDG templates.
        auto *templates=menu->addAction(QIcon::fromTheme("document-new"),tr("Create New"));
        templates->setMenu(m_newMenu->menu());
        templates->setEnabled(QFileInfo(m_directory.toLocalFile()).isDir());
        auto *pasteAction=menu->addAction(QIcon::fromTheme("edit-paste"),tr("Paste"),this,&DesktopFiles::paste,QKeySequence::Paste);
        pasteAction->setEnabled(canPaste());
        auto *undoAction=menu->addAction(QIcon::fromTheme("edit-undo"),tr("Undo"),this,&DesktopFiles::undo,QKeySequence::Undo);
        undoAction->setEnabled(KIO::FileUndoManager::self()->isUndoAvailable());
        menu->addSeparator();
        auto *sizeMenu=menu->addMenu(tr("Icon Size"));
        auto *sizes=new QActionGroup(sizeMenu);sizes->setExclusive(true);
        for(const auto size:{32,48,64,96}) {
            auto *action=sizeMenu->addAction(tr("%1 px").arg(size),this,[this,size]{setIconSize(size);});
            sizes->addAction(action);action->setCheckable(true);action->setChecked(m_iconSize==size);
        }
        auto *hidden=menu->addAction(tr("Show Hidden Files"),this,[this]{setShowHidden(!m_showHidden);},QKeySequence("Ctrl+H"));
        hidden->setCheckable(true);hidden->setChecked(m_showHidden);
        auto *previews=menu->addAction(tr("Show Previews"),this,[this]{
            m_showPreviews=!m_showPreviews;m_previewRequested.clear();
            m_dirModel->clearAllPreviews();for(auto &version:m_previewVersions)++version;
            persist();refresh();
        });
        previews->setCheckable(true);previews->setChecked(m_showPreviews);
        auto *sort=menu->addMenu(tr("Arrange Icons"));
        sort->addAction(tr("By Name"),this,[this]{arrange(0);});
        sort->addAction(tr("Folders First"),this,[this]{arrange(1);});
        sort->addAction(tr("By Type"),this,[this]{arrange(2);});
        menu->addAction(tr("Refresh"),this,&DesktopFiles::refreshView,QKeySequence::Refresh);
        menu->addAction(QIcon::fromTheme("folder-open"),tr("Open Desktop Folder"),this,[this]{openUrl(m_directory);});
        if(m_wallpaper) {
            menu->addSeparator();
            menu->addAction(tr("Change Desktop Background…"),m_wallpaper,&WallpaperController::choose);
            auto *clear=menu->addAction(tr("Clear Background"),m_wallpaper,&WallpaperController::clear);
            clear->setEnabled(!m_wallpaper->wallpaper().isEmpty());
        }
    } else {
        menu->addAction(QIcon::fromTheme("document-open"),tr("Open"),this,&DesktopFiles::open);
        const auto items=selectedItems();
        const KFileItemListProperties props(items);
        bool safeOpenWith=!items.isEmpty();
        for(const auto &item:items) if(item.isDir() || isShortcut(item))safeOpenWith=false;
        if(safeOpenWith) {
            auto *actions=new KFileItemActions(menu);
            actions->setItemListProperties(KFileItemListProperties(items));
            actions->insertOpenWithActionsTo(nullptr,menu,{});
        }
        menu->addSeparator();
        menu->addAction(QIcon::fromTheme("edit-cut"),tr("Cut"),this,[this]{cutOrCopy(true);},QKeySequence::Cut)->setEnabled(props.supportsMoving());
        menu->addAction(QIcon::fromTheme("edit-copy"),tr("Copy"),this,[this]{cutOrCopy(false);},QKeySequence::Copy)->setEnabled(props.supportsReading());
        menu->addAction(tr("Duplicate"),this,&DesktopFiles::duplicate,QKeySequence("Ctrl+D"))->setEnabled(props.supportsReading());
        if(items.size()==1 && items.first().isDir()) {
            auto *pasteAction=menu->addAction(tr("Paste"),this,[this,url=items.first().url()]{pasteInto(url);});
            pasteAction->setEnabled(canPaste());
        }
        menu->addAction(tr("Rename…"),this,&DesktopFiles::rename,QKeySequence(Qt::Key_F2))->setEnabled(props.supportsMoving());
        menu->addAction(QIcon::fromTheme("user-trash"),tr("Move to Trash"),this,&DesktopFiles::trash,QKeySequence(Qt::Key_Delete))->setEnabled(props.supportsDeleting());
        menu->addSeparator();
        if(!items.isEmpty()) {
            auto *nativeActions=new KFileItemActions(menu);
            nativeActions->setItemListProperties(props);
            nativeActions->addActionsTo(menu,KFileItemActions::MenuActionSource::Services);
        }
        menu->addAction(tr("Properties"),this,&DesktopFiles::properties,QKeySequence("Alt+Return"));
    }
    menu->popup(m_window->mapToGlobal(QPoint(x,y)));
    if(menu->isVisible()) qInfo(path.isEmpty()?"UNITYQT_WALLPAPER_MENU":"UNITYQT_DESKTOP_ITEM_MENU");
}
void DesktopFiles::reposition(const QStringList &paths,int slot) {
    if(paths.isEmpty() || !m_columns || !m_rows || slot<0)return;
    const int capacity=m_columns*m_rows;
    const int pages=qMax(1,(int(m_items.size())+capacity-1)/capacity);
    if(slot>=pages*capacity)return;
    const int page=slot/capacity, first=page*capacity, end=first+capacity;
    QStringList moving;
    QSet<int> used;
    for(const auto &path:paths) if(m_items.contains(path) && !moving.contains(path))moving.append(path);
    if(moving.isEmpty())return;
    for(auto it=m_items.begin();it!=m_items.end();++it)
        if(!moving.contains(it.key()))used.insert(m_positions.value(it.key()));
    const int anchor=m_positions.value(moving.first(),slot);
    QHash<QString,int> proposed;
    bool fits=true;
    for(const auto &path:moving) {
        const int original=m_positions.value(path);
        const int x=slot%m_columns+original%m_columns-anchor%m_columns;
        const int y=slot/m_columns+original/m_columns-anchor/m_columns;
        const int dest=y*m_columns+x;
        if(x<0 || x>=m_columns || dest<first || dest>=end || used.contains(dest)) {fits=false;break;}
        proposed.insert(path,dest);
    }
    if(!fits) {
        proposed.clear();
        // Keep the entire group on the target page. If it cannot fit, do
        // not move any of it; in particular do not create a phantom page.
        for(const auto &path:moving) {
            int free=-1;
            for(int offset=0;offset<capacity;++offset) {
                const int candidate=first+(slot-first+offset)%capacity;
                if(!used.contains(candidate)) {free=candidate;break;}
            }
            if(free<0)return;
            proposed.insert(path,free);used.insert(free);
        }
    }
    for(auto it=proposed.begin();it!=proposed.end();++it)m_positions.insert(it.key(),it.value());
    persist();rebuild();
}
void DesktopFiles::startDrag(const QString &path) {
    if(!m_items.contains(path) || !m_dragPaths.isEmpty())return;
    if(!m_selection.contains(path))select(path,0);
    m_dragPaths=m_selection;
    m_dragPaths.removeOne(path);m_dragPaths.prepend(path);
    auto *drag=new QDrag(m_window);
    auto *mime=new QMimeData;
    KUrlMimeData::setUrls(urls(),urls(),mime);
    drag->setMimeData(mime);
    drag->setPixmap(qvariant_cast<QIcon>(m_dirModel->indexForUrl(QUrl::fromLocalFile(path)).data(Qt::DecorationRole)).pixmap(m_iconSize,m_iconSize));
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
    const qreal left=root->property("usableLeft").toReal(),top=root->property("usableTop").toReal();
    const qreal w=root->property("usableWidth").toReal(),h=root->property("usableHeight").toReal();
    if(pos.x()<left || pos.y()<top || pos.x()>=left+w || pos.y()>=top+h || !m_columns || !m_rows)return false;
    const int column=qBound(0,int((pos.x()-left)/root->property("cellWidth").toReal()),m_columns-1);
    const int page=root->property("currentPage").toInt();
    const int row=qBound(0,int((pos.y()-top)/root->property("cellHeight").toReal()),m_rows-1);
    const int slot=(page*m_rows+row)*m_columns+column;
    if(type!=QEvent::Drop) {drop->acceptProposedAction();return true;}
    const auto path=pathAtSlot(slot);
    const bool folder=m_items.contains(path) && m_items.value(path).isDir() && !m_dragPaths.contains(path);
    if(!m_dragPaths.isEmpty() && !folder) {
        if(drop->modifiers()&Qt::ControlModifier) {
            duplicateInto(drop->mimeData()->urls(),m_directory);
            drop->setDropAction(Qt::CopyAction);drop->accept();return true;
        }
        reposition(m_dragPaths,slot);
        drop->setDropAction(Qt::MoveAction);drop->accept();return true;
    }
    const auto dest=folder?m_items.value(path).url():m_directory;
    if(!QFileInfo(dest.toLocalFile()).isDir())return false;
    auto *job=KIO::drop(drop,dest,KIO::HideProgressInfo);
    connect(job,&KIO::DropJob::copyJobStarted,this,[this](KIO::CopyJob *copy){trackTransfer(copy);});
    configureJob(job);
    drop->acceptProposedAction();return true;
}
