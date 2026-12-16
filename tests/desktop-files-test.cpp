// Disposable desktop fixture, never uses the user's XDG Desktop.
#include "../standalone/desktop-files.h"
#include <QApplication>
#include <QClipboard>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QImage>
#include <QMenu>
#include <QDialog>
#include <QProgressDialog>
#include <KFileUtils>
#include "../standalone/wallpaper-controller.h"
#include <QMimeData>
#include <QQmlContext>
#include <QQuickItem>
#include <QQuickView>
#include <QSignalSpy>
#include <QStyleHints>
#include <QTemporaryDir>
#include <QTest>
#include <KIO/Paste>
#include <functional>
#include <iostream>

static bool waitFor(const std::function<bool()> &condition) {
    QElapsedTimer t;t.start();
    while(!condition() && t.elapsed()<8000) QTest::qWait(30);
    return condition();
}
static bool write(const QString &path) {
    QFile f(path);return f.open(QIODevice::WriteOnly|QIODevice::NewOnly) && f.write("UnityQt test\n")==13;
}
static QQuickItem *findLabel(QQuickItem *item,const QString &name) {
    if(item->objectName()=="desktopFilename" && item->property("text").toString()==name)return item;
    for(auto *child:item->childItems())if(auto *label=findLabel(child,name))return label;
    return nullptr;
}
static QQuickItem *visibleItem(QQuickItem *item,const QString &name) {
    if(item->isVisible() && item->objectName()==name)return item;
    for(auto *child:item->childItems())if(auto *match=visibleItem(child,name))return match;
    return nullptr;
}
static void visibleBounds(QQuickItem *item,const QRectF &area,int &icons,int &labels,bool &ok) {
    if(!item->isVisible())return;
    if(item->objectName()=="desktopIconImage" || item->objectName()=="desktopFilename") {
        const auto b=item->mapRectToScene(QRectF(0,0,item->width(),item->height()));
        ok=ok && area.adjusted(-0.01,-0.01,0.01,0.01).contains(b);
        if(item->objectName()=="desktopIconImage")++icons;else ++labels;
    }
    for(auto *child:item->childItems())visibleBounds(child,area,icons,labels,ok);
}
static int slot(DesktopFiles *files,const QString &path) {
    for(const auto &entry:files->entries()) {
        auto row=entry.toMap();if(row.value("path")==path)return row.value("slot").toInt();
    }
    return -1;
}
int main(int argc,char **argv) {
    QTemporaryDir temp;
    if(!temp.isValid())return 2;
    const auto base=temp.path(), dir=base+"/not-default-desktop", external=base+"/outside";
    QDir().mkpath(dir);QDir().mkpath(external);
    qputenv("XDG_CONFIG_HOME",(base+"/config").toUtf8());
    qputenv("XDG_DATA_HOME",(base+"/data").toUtf8());
    qputenv("XDG_CACHE_HOME",(base+"/cache").toUtf8());
    QApplication app(argc,argv);
    if(argc!=2)return 2;
    int fail=0,pass=0;
    auto check=[&](bool ok,const char *what){std::cout<<(ok?"PASS ":"FAIL ")<<what<<std::endl;ok?++pass:++fail;};
    const auto a=dir+"/alpha.txt", b=dir+"/beta", renamed=dir+"/renamed.txt",
               incoming=dir+"/new.txt", outside=external+"/paste.txt";
    check(write(a)&&QDir().mkdir(b)&&write(outside),"seed disposable files");
    QImage wallpaper(32,32,QImage::Format_RGB32);wallpaper.fill(QColor("#617288"));
    const auto wallpaperPath=base+"/wallpaper.png";
    check(wallpaper.save(wallpaperPath),"seed wallpaper image");
    auto setup=[&](QQuickView &view){
        auto *files=new DesktopFiles(&view,nullptr,dir);
        view.rootContext()->setContextProperty("unityDesktopFiles",files);
        view.rootContext()->setContextProperty("unityWallpaperController",static_cast<QObject*>(nullptr));
        view.rootContext()->setContextProperty("unityWallpaperMenu",static_cast<QObject*>(nullptr));
        view.rootContext()->setContextProperty("unityWallpaper",QUrl::fromLocalFile(wallpaperPath));
        view.setResizeMode(QQuickView::SizeRootObjectToView);
        view.resize(640,480);
        view.setSource(QUrl::fromLocalFile(QString::fromLocal8Bit(argv[1])));
        if(view.rootObject()) view.rootObject()->setProperty("singleClickActivation",false);
        view.show();
        return files;
    };
    int persistedSlot=-1;
    {
        QQuickView view;
        auto *files=setup(view);
        check(view.status()==QQuickView::Ready,"desktop QML loaded");
        check(waitFor([&]{return view.rootObject() && view.rootObject()->property("wallpaperReady").toBool();}),"wallpaper image loaded");
        check(waitFor([&]{return slot(files,a)>=0 && slot(files,b)>=0;}),"list initial file and folder");
        if(view.status()!=QQuickView::Ready || slot(files,a)<0)return 1;
        files->arrange(0);
        const auto root=view.rootObject();
        const int cols=root->property("iconColumns").toInt();
        const int cw=root->property("cellWidth").toInt(), ch=root->property("cellHeight").toInt();
        auto point=[&](int index){return QPoint(64+index%cols*cw+cw/2,24+index/cols*ch+ch/3);};
        QTest::mouseClick(&view,Qt::LeftButton,Qt::NoModifier,point(slot(files,a)));
        check(files->selection()==QStringList{a},"pointer selects file");
        auto labelClick=[&](const QString &name) {
            auto *label=findLabel(root,name);
            if(label)QTest::mouseClick(&view,Qt::LeftButton,Qt::NoModifier,label->mapToScene(QPointF(label->width()/2,label->height()/2)).toPoint());
        };
        const int renameDelay=QGuiApplication::styleHints()->mouseDoubleClickInterval()+150;
        QTest::qWait(renameDelay);
        check(!visibleItem(root,"desktopRenameEditor"),"initial selection does not rename");
        labelClick("alpha.txt");
        check(!visibleItem(root,"desktopRenameEditor"),"rename is delayed");
        check(waitFor([&]{return visibleItem(root,"desktopRenameEditor");}),"selected filename click enters inline rename");
        auto *shortEditor=visibleItem(root,"desktopRenameEditor");
        check(shortEditor && shortEditor->property("selectedText").toString()=="alpha","native editor selects basename but not extension");
        auto *control=shortEditor;
        while(control && control->objectName()!="desktopTileControl")control=control->parentItem();
        auto *selectionBackground=control?qvariant_cast<QQuickItem*>(control->property("background")):nullptr;
        check(control && !control->property("highlighted").toBool() &&
            selectionBackground && !selectionBackground->isVisible(),"icon-cell background suppressed during editing");

        QTest::keyClick(&view,Qt::Key_Escape);
        check(!visibleItem(root,"desktopRenameEditor") && QFile::exists(a),"Escape cancels rename");
        labelClick("alpha.txt");
        files->select(b,0);
        QTest::qWait(renameDelay);
        check(!visibleItem(root,"desktopRenameEditor"),"selection change cancels delayed rename");
        files->select(a,0);
        labelClick("alpha.txt");
        check(waitFor([&]{return visibleItem(root,"desktopRenameEditor");}),"inline editor can reopen");
        QTest::keyClick(&view,Qt::Key_A,Qt::ControlModifier);
        if(auto *editor=visibleItem(root,"desktopRenameEditor"))editor->setProperty("text","alpha-inline.txt");
        QTest::keyClick(&view,Qt::Key_Return);
        const auto inlinePath=dir+"/alpha-inline.txt";
        check(waitFor([&]{return slot(files,inlinePath)>=0 && !QFile::exists(a);}),"inline rename commits through KIO");
        files->select(inlinePath,0);
        check(files->renameInline(inlinePath,"alpha.txt") &&
            waitFor([&]{return slot(files,a)>=0 && !QFile::exists(inlinePath);}),"rename back through native job");
        files->select(a,0);

        QTest::mouseClick(&view,Qt::LeftButton,Qt::ControlModifier,point(slot(files,b)));
        check(files->selection().size()==2,"control selects multiple");
        files->clearSelection();
        files->selectSlots(0,0,cols-1,root->property("iconRows").toInt()-1,cols,false);
        check(files->selection().size()==2,"rubber-band cell selection");
        files->beginBand(false);files->updateBand(0,0,0,0,cols);
        check(files->selection().size()==1,"live rubber band selects first icon");
        files->updateBand(0,0,0,1,cols);
        check(files->selection().size()==2,"live rubber band extends");
        files->updateBand(0,0,0,0,cols);
        check(files->selection().size()==1,"live rubber band shrinks");
        files->endBand();
        files->selectByName("bet");
        check(files->selection()==QStringList{b},"type-ahead selects matching file");
        files->select(a,0);files->navigate(2,false);
        check(files->current()==b,"keyboard vertical navigation follows layout");
        files->menu(320,250,{});
        QMenu *popup=nullptr;
        for(auto *widget:QApplication::topLevelWidgets()) if(auto *m=qobject_cast<QMenu*>(widget);m && m->isVisible()) {popup=m;break;}
        bool folderAction=false,sortAction=false;
        if(popup) {
            for(auto *action:popup->actions()) {
                if(action->text().contains("Create Folder"))folderAction=true;
                if(action->text().contains("Arrange Icons"))sortAction=true;
            }
            popup->close();
        }
        check(folderAction && sortAction,"native context menu actions");
        files->select(a,0);files->cutOrCopy(true);
        const auto *mime=QApplication::clipboard()->mimeData();
        check(mime && mime->urls()==QList<QUrl>{QUrl::fromLocalFile(a)} && KIO::isClipboardDataCut(mime),"native cut clipboard");
        files->cutOrCopy(false);
        check(!KIO::isClipboardDataCut(QApplication::clipboard()->mimeData()),"native copy clipboard");
        check(files->cutPaths().isEmpty(),"cut marking cleared by copy");
        auto dialogOpen=[] {
            for(auto *w:QApplication::topLevelWidgets())
                if(w->isVisible() && qobject_cast<QDialog*>(w))return true;
            return false;
        };
        const auto original=QUrl::fromLocalFile(dir);
        const auto copy1=dir+"/"+KFileUtils::suggestName(original,"alpha.txt");
        files->paste();
        check(waitFor([&]{return slot(files,copy1)>=0;}) && !dialogOpen(),"same desktop paste auto-names without dialog");
        const auto copy2=dir+"/"+KFileUtils::suggestName(original,"alpha.txt");
        files->paste();
        check(waitFor([&]{return slot(files,copy2)>=0;}) && copy1!=copy2 && !dialogOpen(),"repeated duplicate allocates new name");
        QFile originalFile(a);check(originalFile.open(QIODevice::ReadOnly) && originalFile.readAll()=="UnityQt test\n","original copy source unchanged");
        check(QFile::exists(copy1) && QFile::exists(copy2),"both copies preserved");
        check(write(b+"/inside.txt"),"seed nonempty directory");
        files->select(b,0);const auto folderCopy=dir+"/"+KFileUtils::suggestName(original,"beta");
        files->duplicate();
        check(waitFor([&]{return QFile::exists(folderCopy+"/inside.txt") && slot(files,folderCopy)>=0;}) && !dialogOpen(),"native directory duplicate preserves contents");
        files->select(a,0);files->cutOrCopy(true);
        check(files->cutPaths()==QStringList{a},"native cut icon state");
        auto count=files->entries().size();files->paste();QTest::qWait(100);
        check(files->entries().size()==count && QFile::exists(a),"same-folder cut paste no-op");
        check(write(dir+"/.hidden-test"),"seed hidden file");
        files->setShowHidden(true);
        check(waitFor([&]{return slot(files,dir+"/.hidden-test")>=0;}),"show hidden files");
        files->setShowHidden(false);
        check(waitFor([&]{return slot(files,dir+"/.hidden-test")<0;}),"hide hidden files");
        // Capture the real disposable view, not screenshots of a mock-up.
        files->clearSelection();QTest::qWait(100);
        const auto capture=qEnvironmentVariable("UNITY_DESKTOP_CAPTURE");
        if(!capture.isEmpty()) {
            const auto image=view.grabWindow();
            if(!image.isNull()) image.save(capture);
        }
        const int target=cols*root->property("iconRows").toInt()-1;
        files->reposition({a},target);
        check(slot(files,a)==target && slot(files,b)!=target,"reposition without overlap");
        check(write(incoming) && waitFor([&]{return slot(files,incoming)>=0;}),"external creation reflected");
        check(QFile::rename(incoming,renamed) && waitFor([&]{return slot(files,renamed)>=0&&slot(files,incoming)<0;}),"external rename reflected");
        check(QFile::rename(renamed,external+"/moved.txt") && waitFor([&]{return slot(files,renamed)<0;}),"external move reflected");
        auto *paste=new QMimeData;paste->setUrls({QUrl::fromLocalFile(outside)});
        KIO::setClipboardDataCut(paste,false);QApplication::clipboard()->setMimeData(paste);
        files->paste();
        check(waitFor([&]{return slot(files,dir+"/paste.txt")>=0;}) && QFile::exists(outside),"KIO clipboard paste copies");
        check(QFile::remove(dir+"/paste.txt") && waitFor([&]{return slot(files,dir+"/paste.txt")<0;}),"external removal reflected");
        check(slot(files,a)==target,"position survives directory changes");
        check(view.rootObject()->property("iconColumns").toInt()==cols && cols*cw<=view.width()-64,"usable geometry excludes launcher");
        files->setIconSize(48);
        check(files->iconSize()==48 && view.rootObject()->property("desktopIconSize").toInt()==48,"icon size setting applied");
        QTest::qWait(100);persistedSlot=slot(files,a);
    }
    {
        QQuickView view;
        auto *files=setup(view);
        check(waitFor([&]{return slot(files,a)==persistedSlot && slot(files,b)>=0;}),"position persists across view recreation");
        check(files->iconSize()==48 && !files->showHidden(),"desktop appearance preference persists");
        const QString longName="2026-12-11_0123456789-long-video-name.mp4";
        check(write(dir+"/"+longName) && waitFor([&]{return findLabel(view.rootObject(),longName);}),"long filename delegate");
        auto *label=findLabel(view.rootObject(),longName);
        check(label && label->property("lineCount").toInt()==2,"long filename wraps to two lines");
        const int before=files->entries().size();
        for(int i=0;i<20;++i)write(dir+"/overflow-"+QString::number(i)+".txt");
        check(waitFor([&]{return files->entries().size()==before+20;}),"overflow files all listed");
        view.resize(350,270);
        auto *root=view.rootObject();
        auto capacity=[&]{return root->property("pageCapacity").toInt();};
        auto pages=[&]{return root->property("pageCount").toInt();};
        auto positionsFit=[&]{
            QSet<int> occupied;
            for(const auto &entry:files->entries()) {
                const int s=entry.toMap().value("slot").toInt();
                if(s<0 || s>=capacity()*pages() || occupied.contains(s))return false;
                occupied.insert(s);
            }
            return true;
        };
        check(waitFor([&]{return pages()>1 && positionsFit();}),"resize reflows distinct positions to reachable pages");
        QTest::qWait(100);
        int total=0,totalLabels=0;bool bounded=true;
        const QRectF usable(root->property("usableLeft").toInt(),root->property("usableTop").toInt(),
            root->property("usableWidth").toInt(),root->property("usableHeight").toInt()-root->property("footerHeight").toInt());
        for(int page=0;page<pages();++page) {
            root->setProperty("currentPage",page);QTest::qWait(30);
            visibleBounds(root,usable,total,totalLabels,bounded);
        }
        check(bounded && total==files->entries().size() && totalLabels==total,"all complete icon and filename bounds on every page");
        const int old=slot(files,a);files->reposition({a},capacity()*pages());
        check(slot(files,a)==old,"out-of-range reposition rejected");
        view.resize(1600,1000);
        check(waitFor([&]{return pages()==1 && positionsFit();}),"larger output compacts overflow without losing files");
        root->setProperty("currentPage",0);

        files->select(dir+"/"+longName,0);
        label=findLabel(root,longName);
        if(label)QTest::mouseClick(&view,Qt::LeftButton,Qt::NoModifier,
            label->mapToScene(QPointF(label->width()/2,label->height()/2)).toPoint());
        check(waitFor([&]{return visibleItem(root,"desktopRenameEditor");}),"long filename native editor opens");
        auto *longEditor=visibleItem(root,"desktopRenameEditor");
        auto *box=visibleItem(root,"desktopRenameBox");
        auto *frame=visibleItem(root,"desktopRenameFrame");
        check(longEditor && longEditor->property("lineCount").toInt()>=2 &&
            longEditor->property("horizontalAlignment").toInt()==int(Qt::AlignHCenter),"editor wraps filename in centered lines");
        check(longEditor && longEditor->property("selectedText").toString()==longName.left(longName.lastIndexOf('.')),"wrapped filename selection preserves extension");
        const QRectF desktopArea(root->property("usableLeft").toInt(),root->property("usableTop").toInt(),
            root->property("usableWidth").toInt(),root->property("usableHeight").toInt());
        check(box && frame && box->height()>0 && desktopArea.contains(box->mapRectToScene(QRectF(0,0,box->width(),box->height()))) &&
            box->width()<=root->property("cellWidth").toInt() && box->height()<root->property("cellHeight").toInt(),"native framed scroll editor stays in cell bounds");
        const auto editorCapture=qEnvironmentVariable("UNITY_DESKTOP_CAPTURE");
        if(!editorCapture.isEmpty())view.grabWindow().save(editorCapture+"-rename.png");
        QTest::keyClick(&view,Qt::Key_Escape);
        check(!visibleItem(root,"desktopRenameEditor") && QFile::exists(dir+"/"+longName),"wrapped editor Escape preserves file");
        files->clearSelection();
        label=findLabel(view.rootObject(),longName);
        // Actual rendered captures on sharply different wallpapers.
        for(const auto &tone:{QString("dark"),QString("light")}) {
            QImage wall(32,32,QImage::Format_RGB32);
            wall.fill(tone=="dark"?QColor("#30242d"):QColor("#f4f4fa"));
            const auto path=base+"/"+tone+".png";
            wall.save(path);
            view.rootContext()->setContextProperty("unityWallpaper",QUrl::fromLocalFile(path));
            const bool expectLight=tone=="light";
            check(waitFor([&]{return label && label->property("lightBackdrop").toBool()==expectLight &&
                label->property("color").value<QColor>()==(expectLight?Qt::black:Qt::white);}),
                expectLight?"solid dark text over light wallpaper":"solid light text over dark wallpaper");
            QTest::qWait(150);
            const auto capture=qEnvironmentVariable("UNITY_DESKTOP_CAPTURE");
            if(!capture.isEmpty())view.grabWindow().save(capture+"-"+tone+".png");
        }

    }
    std::cout<<"RESULT "<<(fail?"FAIL":"PASS")<<" "<<pass<<" passed "<<fail<<" failed"<<std::endl;
    return fail?1:0;
}
