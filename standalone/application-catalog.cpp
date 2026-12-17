#include "application-catalog.h"
#include <KApplicationTrader>
#include <KServiceAction>
#include <KIO/ApplicationLauncherJob>
#include <KIO/OpenUrlJob>
#include <QDir>
#include <QIcon>
#include <KDesktopFile>
#include <KConfigGroup>
#include <QFile>
#include <QMimeDatabase>
#include <QRegularExpression>
#include <QTimer>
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
            {"description",s->genericName()+" "+s->comment()},{"icon",s->icon()},
            {"startupWMClass",s->property<QString>(QStringLiteral("StartupWMClass"))},
            {"iconValid",!s->icon().isEmpty() && (QIcon::hasThemeIcon(s->icon()) || !QIcon(s->icon()).isNull())}});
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

bool ApplicationCatalog::mayLaunch(const QString &identity,const KService::Ptr &service) const
{
    if (!service || m_status=="pending") return false;
    if (!m_nativeLaunch) {
#ifdef UNITYQT_RELEASE_RUNTIME
    Q_UNUSED(identity);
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
    return true;
}

bool ApplicationCatalog::launch(const QString &identity)
{
    const auto service=m_services.value(identity);
    if (!mayLaunch(identity,service)) return false;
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

QVariantList ApplicationCatalog::desktopActions(const QString &identity) const
{
    QVariantList result;
    const auto service=m_services.value(identity);
    if (!service) return result;
    for (const auto &action:service->actions()) {
        if (action.isSeparator() || action.noDisplay() || action.name().isEmpty() || action.text().isEmpty()) continue;
        result.append(QVariantMap{{"name",action.name()},{"text",action.text()},{"icon",action.icon()}});
    }
    return result;
}

bool ApplicationCatalog::launchAction(const QString &identity,const QString &actionName)
{
    const auto service=m_services.value(identity);
    if (!mayLaunch(identity,service)) return false;
    for (const auto &action:service->actions()) {
        if (action.name()!=actionName || action.isSeparator() || action.noDisplay()) continue;
        // Same KIO path as application launches, for the action's own Exec.
        auto *job=new KIO::ApplicationLauncherJob(action,this);
        connect(job,&KJob::result,this,[identity,actionName](KJob *result){
            qInfo()<<"UNITYQT_APPLICATION_ACTION"<<identity<<actionName
                   <<(result->error() ? "error: "+result->errorString() : QStringLiteral("started"));
        });
        job->start();
        return true;
    }
    return false;
}

bool ApplicationCatalog::launchService(const QString &identity,const KService::Ptr &service,const QList<QUrl> &urls)
{
    if (!service || !mayLaunch(identity,m_services.value(identity))) return false;
    // Plasma Backend place/recent activation: the same KIO job, given URLs.
    auto *job=new KIO::ApplicationLauncherJob(service,this);
    job->setUrls(urls);
    const QString target=service->storageId();
    connect(job,&KJob::result,this,[identity,target,urls](KJob *result){
        qInfo()<<"UNITYQT_APPLICATION_OPEN_URLS"<<identity<<target<<QUrl::toStringList(urls)
               <<(result->error() ? "error: "+result->errorString() : QStringLiteral("started"));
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

void ApplicationCatalog::cancelFileSearch()
{
    if (!m_nativeLaunch) return;
    auto *old=m_fileProcess.data();
    m_fileProcess=nullptr;
    if (old) {old->kill();old->deleteLater();}
    m_fileQuery.clear();
    m_fileResults.clear();
    m_filePaths.clear();
    m_fileBuffer.clear();
    m_fileSearchPending=false;
    m_fileSearchLimited=false;
    emit fileSearchChanged();
}

void ApplicationCatalog::searchFiles(const QString &query)
{
    if (!m_nativeLaunch) return;
    cancelFileSearch();
    m_fileQuery=query.trimmed();
    const auto find=QStandardPaths::findExecutable("find");
    if (m_fileQuery.size()<2 || m_fileQuery.size()>128 || find.isEmpty()) {
        emit fileSearchChanged();
        return;
    }

    // Only standard, real user directories under the canonical home.
    // No symlinks, no hidden subtrees, no crossing into other mounted filesystems.
    const QString home=QFileInfo(QDir::homePath()).canonicalFilePath();
    QStringList roots;
    for (const auto location:{QStandardPaths::DesktopLocation,QStandardPaths::DocumentsLocation,
                              QStandardPaths::DownloadLocation,QStandardPaths::PicturesLocation,
                              QStandardPaths::MusicLocation,QStandardPaths::MoviesLocation}) {
        const QFileInfo info(QStandardPaths::writableLocation(location));
        const auto path=info.canonicalFilePath();
        if (!home.isEmpty() && info.isDir() && !info.isSymLink()
            && path.startsWith(home+u'/') && !roots.contains(path)) roots.append(path);
    }
    if (roots.isEmpty()) {emit fileSearchChanged();return;}
    QStringList args{"-P"};
    args.append(roots);
    args.append(QStringList{"-xdev","-name",".*","-prune","-o","-type","f"});
    for (const auto &term:m_fileQuery.split(QRegularExpression("\\s+"),Qt::SkipEmptyParts)) {
        QString pattern=QStringLiteral("*");
        for (const auto ch:term) {
            if (QStringLiteral("\\*?[]").contains(ch)) pattern+=u'\\';
            pattern+=ch;
        }
        pattern+=u'*';
        args.append(QStringList{"-iname",pattern});
    }
    args.append("-print0");

    auto *process=new QProcess(this);
    m_fileProcess=process;
    m_fileSearchPending=true;
    emit fileSearchChanged();
    connect(process,&QProcess::readyReadStandardOutput,this,[this,process]{
        drainFileSearch(process);
    });
    connect(process,&QProcess::readyReadStandardError,this,[process]{
        process->readAllStandardError(); // Never log private file paths.
    });
    connect(process,&QProcess::finished,this,[this,process](int code,QProcess::ExitStatus status){
        finishFileSearch(process,code!=0 || status!=QProcess::NormalExit);
    });
    connect(process,&QProcess::errorOccurred,this,[this,process](QProcess::ProcessError error){
        if (error==QProcess::FailedToStart) finishFileSearch(process,true);
    });
    QTimer::singleShot(1500,process,[this,process]{
        if (m_fileProcess==process && process->state()!=QProcess::NotRunning) {
            m_fileSearchLimited=true;
            process->kill();
        }
    });
    // No shell expansion. Each escaped term is one literal find argument.
    process->start(find,args);
}

void ApplicationCatalog::drainFileSearch(QProcess *process)
{
    if (m_fileProcess!=process) return;
    m_fileBuffer.append(process->readAllStandardOutput());
    while (m_fileResults.size()<80) {
        const auto end=m_fileBuffer.indexOf('\0');
        if (end<0) break;
        const auto path=QFile::decodeName(m_fileBuffer.left(end));
        m_fileBuffer.remove(0,end+1);
        if (m_filePaths.contains(path)) continue;
        m_filePaths.insert(path);
        const QFileInfo info(path);
        const auto mime=QMimeDatabase().mimeTypeForFile(path,QMimeDatabase::MatchExtension);
        m_fileResults.append(QVariantMap{{"identity",path},{"name",info.fileName()},
            {"description",QDir(QDir::homePath()).relativeFilePath(info.absolutePath())},
            {"icon",mime.iconName()}});
    }
    if (m_fileResults.size()>=80) {
        m_fileSearchLimited=true;
        m_fileBuffer.clear();
        if (process->state()!=QProcess::NotRunning) process->kill();
    }
}

void ApplicationCatalog::finishFileSearch(QProcess *process,bool limited)
{
    if (m_fileProcess!=process) return;
    drainFileSearch(process);
    m_fileProcess=nullptr;
    m_fileSearchPending=false;
    m_fileSearchLimited=m_fileSearchLimited || limited;
    process->deleteLater();
    qInfo()<<"UNITYQT_FILE_SEARCH_COMPLETE"<<m_fileResults.size()<<"limited"<<m_fileSearchLimited;
    emit fileSearchChanged();
}

bool ApplicationCatalog::openFile(const QString &identity)
{
    if (!m_nativeLaunch || m_fileSearchPending || !m_filePaths.contains(identity)) return false;
    const QFileInfo info(identity);
    if (!info.isFile() || info.isSymLink() || info.canonicalFilePath()!=identity) return false;
    auto *job=new KIO::OpenUrlJob(QUrl::fromLocalFile(identity),this);
    job->setRunExecutables(false);
    job->setShowOpenOrExecuteDialog(false);
    connect(job,&KJob::result,this,[](KJob *result){
        qInfo()<<"UNITYQT_FILE_OPEN"<<(result->error() ? "error" : "started");
    });
    job->start();
    return true;
}
