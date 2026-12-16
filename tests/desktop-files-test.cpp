// Disposable desktop fixture, never uses the user's XDG Desktop.
#include "../standalone/desktop-files.h"
#include <QApplication>
#include <QClipboard>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QImage>
#include <QMenu>
#include "../standalone/wallpaper-controller.h"
#include <QMimeData>
#include <QQmlContext>
#include <QQuickItem>
#include <QQuickView>
#include <QSignalSpy>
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
        view.show();
        return files;
    };
    {
        QQuickView view;
        auto *files=setup(view);
        check(view.status()==QQuickView::Ready,"desktop QML loaded");
        check(waitFor([&]{return view.rootObject() && view.rootObject()->property("wallpaperReady").toBool();}),"wallpaper image loaded");
        check(waitFor([&]{return slot(files,a)>=0 && slot(files,b)>=0;}),"list initial file and folder");
        if(view.status()!=QQuickView::Ready || slot(files,a)<0)return 1;
        files->arrange(0);
        auto point=[&](int index){return QPoint(64+index%5*104+50,24+index/5*100+45);};
        QTest::mouseClick(&view,Qt::LeftButton,Qt::NoModifier,point(slot(files,a)));
        check(files->selection()==QStringList{a},"pointer selects file");
        QTest::mouseClick(&view,Qt::LeftButton,Qt::ControlModifier,point(slot(files,b)));
        check(files->selection().size()==2,"control selects multiple");
        files->clearSelection();
        files->selectSlots(0,0,4,1,5,false);
        check(files->selection().size()==2,"rubber-band cell selection");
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
        files->reposition({a},7);
        check(slot(files,a)==7 && slot(files,b)!=7,"reposition without overlap");
        check(write(incoming) && waitFor([&]{return slot(files,incoming)>=0;}),"external creation reflected");
        check(QFile::rename(incoming,renamed) && waitFor([&]{return slot(files,renamed)>=0&&slot(files,incoming)<0;}),"external rename reflected");
        check(QFile::rename(renamed,external+"/moved.txt") && waitFor([&]{return slot(files,renamed)<0;}),"external move reflected");
        auto *paste=new QMimeData;paste->setUrls({QUrl::fromLocalFile(outside)});
        KIO::setClipboardDataCut(paste,false);QApplication::clipboard()->setMimeData(paste);
        files->paste();
        check(waitFor([&]{return slot(files,dir+"/paste.txt")>=0;}) && QFile::exists(outside),"KIO clipboard paste copies");
        check(QFile::remove(dir+"/paste.txt") && waitFor([&]{return slot(files,dir+"/paste.txt")<0;}),"external removal reflected");
        check(slot(files,a)==7,"position survives directory changes");
        check(view.rootObject()->property("iconColumns").toInt()==5,"usable geometry excludes launcher");
    }
    {
        QQuickView view;
        auto *files=setup(view);
        check(waitFor([&]{return slot(files,a)==7 && slot(files,b)>=0;}),"position persists across view recreation");
    }
    std::cout<<"RESULT "<<(fail?"FAIL":"PASS")<<" "<<pass<<" passed "<<fail<<" failed"<<std::endl;
    return fail?1:0;
}
