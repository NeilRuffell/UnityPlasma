#include "application-catalog.h"
#include <KApplicationTrader>
#include <KIO/ApplicationLauncherJob>
#include <QDir>
#include <QFileInfo>
#include <QStandardPaths>
#include <QVariantMap>
#include <QDebug>
#include <QSettings>
#include <QUrl>
#include <algorithm>

ApplicationCatalog::ApplicationCatalog(QObject *parent,bool nativeLaunch):QObject(parent),m_nativeLaunch(nativeLaunch)
{
    auto services=KApplicationTrader::query([](const KService::Ptr &s){
        return s && s->isValid() && !s->noDisplay() && !s->exec().isEmpty();
    });
    std::sort(services.begin(),services.end(),[](const KService::Ptr &a,const KService::Ptr &b){
        const int compare=QString::localeAwareCompare(a->name(),b->name());
        return compare==0 ? a->storageId()<b->storageId() : compare<0;
    });
    for (const auto &s:services) {
        const QString id=s->storageId();
        if (id.isEmpty() || m_services.contains(id)) continue;
        m_services.insert(id,s);
        m_catalog.append(QVariantMap{{"identity",id},{"name",s->name()},
            {"description",s->genericName()+" "+s->comment()},{"icon",s->icon()}});
    }
    qInfo()<<"UNITYQT_APPLICATION_COUNT"<<m_catalog.size();
    if (m_nativeLaunch) {
        QStringList defaults;
        const QList<QStringList> choices={
            {"org.kde.dolphin.desktop","dolphin.desktop"},
            {"firefox.desktop","org.mozilla.firefox.desktop","firefox_firefox.desktop"},
            {"org.kde.konsole.desktop","konsole.desktop"},
            {"systemsettings.desktop","org.kde.systemsettings.desktop"}
        };
        for (const auto &aliases:choices) {
            for (const auto &id:aliases) if (m_services.contains(id)) {
                defaults.append(id); break;
            }
        }
        QSettings settings(QDir(QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation))
                               .filePath("unityqt-launcher.ini"),QSettings::IniFormat);
        for (const auto &id:settings.value("Launcher/Pins",defaults).toStringList())
            if (m_services.contains(id) && !m_pinIds.contains(id)) m_pinIds.append(id);
        qInfo()<<"UNITYQT_LAUNCHER_PINS"<<m_pinIds;
    }
}

bool ApplicationCatalog::launch(const QString &identity)
{
    const auto service=m_services.value(identity);
    if (!service || m_status=="pending") return false;
    if (!m_nativeLaunch) {
#ifdef UNITYQT_RELEASE_RUNTIME
    return false;
#else
    // Qualification only permits the explicitly staged fixture.
    if (qEnvironmentVariable("UNITYQT_APP_GATE")!="1"
        || identity!="org.unityqt.dashfixture.desktop" || !m_status.isEmpty()) return false;
    const QString expected=QDir(qEnvironmentVariable("XDG_DATA_HOME"))
        .filePath("applications/org.unityqt.dashfixture.desktop");
    const QString entry=service->entryPath();
    const QString resolved=QDir::isAbsolutePath(entry) ? entry :
        QStandardPaths::locate(QStandardPaths::ApplicationsLocation,entry);
    if (QFileInfo(resolved).canonicalFilePath()!=QFileInfo(expected).canonicalFilePath()
        || !QFileInfo(expected).isFile()) return false;
#endif
    }
    // KIO owns desktop-entry expansion and launching; no manual Exec parsing.
    auto *job=new KIO::ApplicationLauncherJob(service,this);
    m_status="pending";
    emit launchStatusChanged();
    connect(job,&KJob::result,this,[this](KJob *result){
        m_status=result->error() ? "error: "+result->errorString() : "started";
        qInfo()<<"UNITYQT_APPLICATION_LAUNCH"<<m_status;
        emit launchStatusChanged();
    });
    job->start();
    return true;
}

bool ApplicationCatalog::savePins(const QStringList &ids)
{
    if (!m_nativeLaunch) return false;
    QSettings settings(QDir(QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation))
                           .filePath("unityqt-launcher.ini"),QSettings::IniFormat);
    settings.setValue("Launcher/Pins",ids);
    settings.sync();
    if (settings.status()!=QSettings::NoError) {
        qWarning()<<"UNITYQT_LAUNCHER_PIN_WRITE_FAILED";
        return false;
    }
    m_pinIds=ids;
    qInfo()<<"UNITYQT_LAUNCHER_PINS"<<m_pinIds;
    emit pinsChanged();
    return true;
}

bool ApplicationCatalog::setPinned(const QString &identity,bool pinned)
{
    if (!m_nativeLaunch || !m_services.contains(identity)) return false;
    auto ids=m_pinIds;
    if (pinned && !ids.contains(identity)) ids.append(identity);
    else if (!pinned) ids.removeAll(identity);
    if (ids==m_pinIds) return true;
    return savePins(ids);
}

bool ApplicationCatalog::movePin(const QString &identity,int delta)
{
    if (!m_nativeLaunch || (delta!=1 && delta!=-1)) return false;
    const auto from=m_pinIds.indexOf(identity);
    if (from<0) return false;
    return movePinTo(identity,int(from)+delta);
}

bool ApplicationCatalog::movePinTo(const QString &identity,int index)
{
    if (!m_nativeLaunch || index<0 || index>=m_pinIds.size()) return false;
    auto ids=m_pinIds;
    const auto from=ids.indexOf(identity);
    if (from<0) return false;
    if (from==index) return true;
    ids.move(from,index);
    return savePins(ids);
}

bool ApplicationCatalog::openTrash()
{
    if (!m_nativeLaunch) return false;
    auto service=m_services.value("org.kde.dolphin.desktop");
    if (!service) service=m_services.value("dolphin.desktop");
    if (!service) return false;
    auto *job=new KIO::ApplicationLauncherJob(service,this);
    job->setUrls({QUrl(QStringLiteral("trash:/"))});
    connect(job,&KJob::result,this,[](KJob *result) {
        qInfo()<<"UNITYQT_TRASH_OPEN"<<(result->error() ? result->errorString() : QStringLiteral("started"));
    });
    job->start();
    return true;
}
