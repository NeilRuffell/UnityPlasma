#pragma once
#include <QObject>
#include <QColor>
#include <QUrl>
#include <QPointer>
class QFileDialog;
class QMenu;
class QWindow;

class WallpaperController final : public QObject {
    Q_OBJECT
    Q_PROPERTY(QUrl wallpaper READ wallpaper NOTIFY changed)
    Q_PROPERTY(QColor launcherColor READ launcherColor NOTIFY changed)
public:
    explicit WallpaperController(QObject *parent=nullptr);
    ~WallpaperController() override;
    QUrl wallpaper() const {return m_wallpaper;}
    QColor launcherColor() const {return m_launcherColor;}
    void choose();
    void clear();
signals:
    void changed();
private:
    bool apply(const QString &path,bool persist);
    QUrl m_wallpaper;
    QColor m_launcherColor=QColor(QStringLiteral("#3b3037"));
    QPointer<QFileDialog> m_dialog;
};

class WallpaperMenu final : public QObject {
    Q_OBJECT
public:
    WallpaperMenu(WallpaperController *controller,QWindow *desktop);
    ~WallpaperMenu() override;
    Q_INVOKABLE bool openAt(int x,int y);
private:
    WallpaperController *m_controller;
    QWindow *m_desktop;
    QPointer<QMenu> m_menu;
};
