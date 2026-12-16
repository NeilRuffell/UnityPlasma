#include "wallpaper-controller.h"
#include <QFileDialog>
#include <QFileInfo>
#include <QDir>
#include <QSettings>
#include <QStandardPaths>
#include <QImageReader>
#include <QImage>
#include <QMenu>
#include <QAction>
#include <QWindow>
#include <QScreen>
#include <QDebug>
#include <QStringList>
#include <QtMath>
#include <QMessageBox>

namespace {
QString configPath()
{
    return QDir(QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation))
        .filePath("unityqt-desktop.ini");
}
QColor tint(const QImage &image)
{
    if (image.isNull()) return QColor("#3b3037");
    const auto sample=image.convertToFormat(QImage::Format_ARGB32);
    qint64 r=0,g=0,b=0,weight=0;
    for (int y=0;y<sample.height();++y) {
        const auto *line=reinterpret_cast<const QRgb*>(sample.constScanLine(y));
        for (int x=0;x<sample.width();++x) {
            const auto color=line[x];
            const int a=qAlpha(color);
            r+=qRed(color)*a;g+=qGreen(color)*a;b+=qBlue(color)*a;weight+=a;
        }
    }
    if (!weight) return QColor("#3b3037");
    // Deliberately conservative wallpaper tint; not a claimed Unity reference algorithm.
    const auto blend=[weight](qint64 channel,int base){return qRound((double(channel)/weight)*.35+base*.65);};
    return QColor(blend(r,35),blend(g,29),blend(b,33));
}
}
WallpaperController::WallpaperController(QObject *parent):QObject(parent)
{
    QSettings settings(configPath(),QSettings::IniFormat);
    const auto path=settings.value("Desktop/Wallpaper").toString();
    if (!path.isEmpty() && !apply(path,false))
        qWarning()<<"UNITYQT_WALLPAPER_FALLBACK";
}
WallpaperController::~WallpaperController() {delete m_dialog.data();}

bool WallpaperController::apply(const QString &path,bool persist)
{
    QColor color("#3b3037");
    QString local;
    if (!path.isEmpty()) {
        const QFileInfo info(path);
        if (!info.isFile() || !info.isAbsolute() || !info.isReadable()) return false;
        local=info.canonicalFilePath();
        if (local.isEmpty()) return false;
        QImageReader reader(local);
        reader.setAutoTransform(true);
        if (!reader.canRead()) return false;
        const QSize dimensions=reader.size();
        // Bound cost before attempting a small sample; unknown/huge images are rejected.
        if (!dimensions.isValid() || qint64(dimensions.width())*dimensions.height()>48000000) return false;
        reader.setScaledSize(QSize(32,32));
        const QImage sample=reader.read();
        if (sample.isNull()) return false;
        color=tint(sample);
    }
    if (persist) {
        QSettings settings(configPath(),QSettings::IniFormat);
        settings.setValue("Desktop/Wallpaper",local);
        settings.sync();
        if (settings.status()!=QSettings::NoError) {
            qWarning()<<"UNITYQT_WALLPAPER_WRITE_FAILED";return false;
        }
    }
    m_wallpaper=local.isEmpty()?QUrl():QUrl::fromLocalFile(local);
    m_launcherColor=color;
    qInfo()<<"UNITYQT_WALLPAPER_STATE"<<!local.isEmpty()<<color.name();
    emit changed();
    return true;
}
void WallpaperController::choose()
{
    if (m_dialog) {m_dialog->raise();m_dialog->activateWindow();return;}
    auto *dialog=new QFileDialog(nullptr,tr("Choose Desktop Background"));
    m_dialog=dialog;
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setFileMode(QFileDialog::ExistingFile);
    dialog->setAcceptMode(QFileDialog::AcceptOpen);
    dialog->setDirectory(m_wallpaper.isEmpty()?QStandardPaths::writableLocation(QStandardPaths::PicturesLocation):
                         QFileInfo(m_wallpaper.toLocalFile()).absolutePath());
    QStringList formats;
    for (const auto &format:QImageReader::supportedImageFormats()) formats<<QStringLiteral("*.")+QString::fromLatin1(format);
    dialog->setNameFilter(tr("Images (%1)").arg(formats.join(u' ')));
    connect(dialog,&QFileDialog::fileSelected,this,[this](const QString &path){
        if (!apply(path,true)) {
            qWarning()<<"UNITYQT_WALLPAPER_SELECTION_REJECTED";
            auto *message=new QMessageBox(QMessageBox::Warning,tr("Desktop Background"),
                tr("The image could not be read or saved. Choose a readable supported image no larger than 48 megapixels."),
                QMessageBox::Ok);
            message->setAttribute(Qt::WA_DeleteOnClose);
            message->show();
        }
    });
    dialog->show();
}
void WallpaperController::clear() {apply(QString(),true);}

WallpaperMenu::WallpaperMenu(WallpaperController *controller,QWindow *desktop)
    :QObject(desktop),m_controller(controller),m_desktop(desktop){}
WallpaperMenu::~WallpaperMenu() {delete m_menu.data();}
bool WallpaperMenu::openAt(int x,int y)
{
    if (!m_controller || !m_desktop->isVisible()) return false;
    if (m_menu && m_menu->isVisible()) {m_menu->close();return true;}
    delete m_menu.data();
    auto *menu=new QMenu;
    m_menu=menu;
    menu->setScreen(m_desktop->screen());
    menu->winId();
    menu->windowHandle()->setTransientParent(m_desktop);
    auto *choose=menu->addAction(tr("Change Desktop Background…"));
    connect(choose,&QAction::triggered,m_controller,&WallpaperController::choose);
    auto *clear=menu->addAction(tr("Clear Background"));
    clear->setEnabled(!m_controller->wallpaper().isEmpty());
    connect(clear,&QAction::triggered,m_controller,&WallpaperController::clear);
    menu->popup(m_desktop->mapToGlobal(QPoint(x,y)));
    if (menu->isVisible()) qInfo()<<"UNITYQT_WALLPAPER_MENU";
    return menu->isVisible();
}
