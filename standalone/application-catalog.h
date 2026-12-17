#pragma once
#include <QObject>
#include <QVariantList>
#include <KService>
#include <QHash>
#include <QStringList>
#include <QProcess>
#include <QPointer>
#include <QSet>
#include <QByteArray>
#include <QUrl>

class ApplicationCatalog final : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList catalog READ catalog CONSTANT)
    Q_PROPERTY(QStringList pinIds READ pinIds NOTIFY pinsChanged)
    Q_PROPERTY(bool nativeLauncher READ nativeLauncher CONSTANT)
    Q_PROPERTY(QString fileQuery READ fileQuery NOTIFY fileSearchChanged)
    Q_PROPERTY(QVariantList fileResults READ fileResults NOTIFY fileSearchChanged)
    Q_PROPERTY(bool fileSearchPending READ fileSearchPending NOTIFY fileSearchChanged)
    Q_PROPERTY(bool fileSearchLimited READ fileSearchLimited NOTIFY fileSearchChanged)
    Q_PROPERTY(QString launchStatus READ launchStatus NOTIFY launchStatusChanged)
public:
    explicit ApplicationCatalog(QObject *parent=nullptr,bool nativeLaunch=false);
    QVariantList catalog() const {return m_catalog;}
    QString launchStatus() const {return m_status;}
    QStringList pinIds() const {return m_pinIds;}
    bool nativeLauncher() const {return m_nativeLaunch;}
    Q_INVOKABLE bool setPinned(const QString &identity,bool pinned);
    Q_INVOKABLE bool movePin(const QString &identity,int delta);
    Q_INVOKABLE bool movePinTo(const QString &identity,int index);
    Q_INVOKABLE bool openTrash();
    QString fileQuery() const {return m_fileQuery;}
    QVariantList fileResults() const {return m_fileResults;}
    bool fileSearchPending() const {return m_fileSearchPending;}
    bool fileSearchLimited() const {return m_fileSearchLimited;}
    Q_INVOKABLE void searchFiles(const QString &query);
    Q_INVOKABLE void cancelFileSearch();
    Q_INVOKABLE bool openFile(const QString &identity);
    Q_INVOKABLE bool launch(const QString &identity);
    // Desktop Entry "Actions" of an installed application, in file order:
    // [{name, text, icon}]. Executed through KIO, never by parsing Exec.
    Q_INVOKABLE QVariantList desktopActions(const QString &identity) const;
    Q_INVOKABLE bool launchAction(const QString &identity,const QString &action);
    // Resolved catalog service (null if unknown or NoDisplay).
    KService::Ptr service(const QString &identity) const {return m_services.value(identity);}
    // ApplicationLauncherJob(service) with URLs, behind the launch gate of
    // `identity` (the launcher application the action belongs to).
    bool launchService(const QString &identity,const KService::Ptr &service,const QList<QUrl> &urls);
signals:
    void launchStatusChanged();
    void pinsChanged();
    void fileSearchChanged();
private:
    bool mayLaunch(const QString &identity,const KService::Ptr &service) const;
    bool savePins(const QStringList &ids);
    void drainFileSearch(QProcess *process);
    void finishFileSearch(QProcess *process,bool limited);
    QPointer<QProcess> m_fileProcess;
    QString m_fileQuery;
    QVariantList m_fileResults;
    QSet<QString> m_filePaths;
    QByteArray m_fileBuffer;
    bool m_fileSearchPending=false,m_fileSearchLimited=false;
    QStringList m_pinIds;
    QVariantList m_catalog;
    QHash<QString,KService::Ptr> m_services;
    QString m_status;
    bool m_nativeLaunch=false;
};
