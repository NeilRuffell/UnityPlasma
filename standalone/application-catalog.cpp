#include "application-catalog.h"
#include <KApplicationTrader>
#include <KIO/ApplicationLauncherJob>
#include <QDir>
#include <QFileInfo>
#include <QStandardPaths>
#include <QVariantMap>
#include <QDebug>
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
