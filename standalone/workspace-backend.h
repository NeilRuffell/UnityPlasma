#pragma once
#include <QObject>
#include <QVariantList>
#include <QTimer>
#include <QPointer>
#include <QDBusMessage>
class QWindow;
class QMenu;

class WorkspaceBackend final : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool available READ available NOTIFY changed)
    Q_PROPERTY(int currentNumber READ currentNumber NOTIFY changed)
    Q_PROPERTY(QString currentName READ currentName NOTIFY changed)
    Q_PROPERTY(bool navigationWrapping READ navigationWrapping NOTIFY changed)
public:
    explicit WorkspaceBackend(QObject *parent=nullptr);
    bool available() const {return !m_desktops.isEmpty();}
    int currentNumber() const;
    QString currentName() const;
    QVariantList desktops() const {return m_desktops;}
    QString current() const {return m_current;}
    bool canAdd() const {return available() && m_desktops.size()<20;}
    bool navigationWrapping() const {return m_wrap;}
    void select(const QString &id);
    void add();
    // Previous (step<0) or next (step>0) desktop in KWin's numerical order,
    // honouring KWin's navigationWrappingAround like its own shortcuts.
    Q_INVOKABLE void navigate(int step);
    static QString navigationTarget(const QVariantList &desktops,const QString &from,int step,bool wrap);
signals:
    void changed();
    void currentDesktopChanged();
private slots:
    void signalReceived(const QDBusMessage &message);
private:
    void schedule();
    void refresh();
    void requestSwitch(const QString &id);
    void mutate(QDBusMessage message,const QString &operation);
    QVariantList m_desktops;
    QString m_current;
    // Desktop requested by navigation and not yet confirmed; a queued target
    // waits for the in-flight switch, so quick detents are not lost.
    QString m_navTarget,m_queued;
    bool m_wrap=false;
    QTimer m_timer;
    bool m_pending=false,m_dirty=false,m_mutating=false;
};

class WorkspaceMenu final : public QObject {
    Q_OBJECT
public:
    WorkspaceMenu(WorkspaceBackend *backend,QWindow *launcher);
    ~WorkspaceMenu() override;
    Q_INVOKABLE bool openAt(int y);
private:
    WorkspaceBackend *m_backend;
    QWindow *m_launcher;
    QPointer<QMenu> m_menu;
};
