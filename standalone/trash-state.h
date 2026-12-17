#pragma once
// Launcher Trash state and Empty Trash (Unity 7.4.5 TrashLauncherIcon),
// delegated to KIO as Plasma 6.7's Trash applet does:
//  - state: a KCoreDirLister on trash:/ (the KIO trash worker merges the home
//    Trash and the Trash directories of other mounted volumes); updates arrive
//    through KDirNotify, no polling;
//  - icon: "user-trash" when empty, "user-trash-full" otherwise (the names
//    Unity received from GIO and Plasma uses), resolved by the icon theme;
//  - Empty Trash: KIO::DeleteOrTrashJob(EmptyTrash, DefaultConfirmation), so
//    KDE's own confirmation preference and dialog apply, with KIO's default
//    job UI delegate reporting errors. No file manager window is opened
//    (Launchpad bug 1445595). At most one job runs at a time.
#include <KJob>
#include <QObject>
#include <QPointer>
#include <QUrl>

class KCoreDirLister;


class TrashState final : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool ready READ ready NOTIFY changed)
    Q_PROPERTY(bool empty READ empty NOTIFY changed)
    Q_PROPERTY(int count READ count NOTIFY changed)
    Q_PROPERTY(QString iconName READ iconName NOTIFY changed)
    Q_PROPERTY(bool emptying READ emptying NOTIFY changed)
public:
    explicit TrashState(QObject *parent=nullptr);
    ~TrashState() override;
    bool ready() const { return m_ready; }
    bool empty() const { return m_count==0; }
    int count() const { return m_count; }
    QString iconName() const;
    bool emptying() const { return !m_job.isNull(); }
    // Starts KDE's Empty Trash workflow; false while one is already running.
    Q_INVOKABLE bool emptyTrash();
    // Test hook: the running job (confirmation or deletion), else null.
    KJob *job() const { return m_job; }
signals:
    void changed();
    void emptyFinished(int error,const QString &errorString);
private:
    void recount();
    KCoreDirLister *m_lister=nullptr;
    QPointer<KJob> m_job;
    bool m_ready=false,m_reported=false;
    int m_count=0;
};
