#include "trash-state.h"

#include <KCoreDirLister>
#include <KIO/DeleteOrTrashJob>
#include <KIO/JobUiDelegateFactory>
#include <QDebug>

namespace {
const QUrl trashUrl() { return QUrl(QStringLiteral("trash:/")); }
}

TrashState::TrashState(QObject *parent)
    : QObject(parent)
    , m_lister(new KCoreDirLister(this))
{
    // Every top-level entry counts, including dot files.
    m_lister->setShowHiddenFiles(true);
    m_lister->setAutoErrorHandlingEnabled(false);
    connect(m_lister,&KCoreDirLister::itemsAdded,this,&TrashState::recount);
    connect(m_lister,&KCoreDirLister::itemsDeleted,this,&TrashState::recount);
    connect(m_lister,qOverload<>(&KCoreDirLister::clear),this,&TrashState::recount);
    connect(m_lister,&KCoreDirLister::clearDir,this,&TrashState::recount);
    connect(m_lister,qOverload<>(&KCoreDirLister::completed),this,[this] {
        m_ready=true;
        recount();
    });
    connect(m_lister,&KCoreDirLister::jobError,this,[](KIO::Job *job) {
        qWarning().noquote()<<"UNITYQT_TRASH_STATE_ERROR"<<job->errorString();
    });
    m_lister->openUrl(trashUrl());
}

TrashState::~TrashState() = default;

QString TrashState::iconName() const
{
    return m_count ? QStringLiteral("user-trash-full") : QStringLiteral("user-trash");
}

void TrashState::recount()
{
    const int count=m_lister->items().count();
    const bool report=count!=m_count || (m_ready && !m_reported);
    m_count=count;
    if (!report) return;
    m_reported=m_ready;
    qInfo().noquote()<<"UNITYQT_TRASH_STATE"<<(m_ready?"ready":"listing")<<(count?"full":"empty")<<count;
    emit changed();
}

bool TrashState::emptyTrash()
{
    if (m_job) {
        qInfo().noquote()<<"UNITYQT_TRASH_EMPTY busy";
        return false;
    }
    using Iface=KIO::AskUserActionInterface;
    auto *job=new KIO::DeleteOrTrashJob({},Iface::EmptyTrash,Iface::DefaultConfirmation,this);
    // KIO's default delegate: native confirmation handler and error dialogs.
    job->setUiDelegate(KIO::createDefaultJobUiDelegate(KJobUiDelegate::AutoHandlingEnabled,nullptr));
    m_job=job;
    connect(job,&KIO::DeleteOrTrashJob::started,this,[] { qInfo().noquote()<<"UNITYQT_TRASH_EMPTY started"; });
    connect(job,&KJob::result,this,[this](KJob *result) {
        const int error=result->error();
        const QString text=error ? result->errorString() : QString();
        qInfo().noquote()<<"UNITYQT_TRASH_EMPTY"<<(error==KJob::KilledJobError ? QStringLiteral("cancelled")
            : error ? QStringLiteral("error %1 %2").arg(error).arg(text) : QStringLiteral("finished"));
        m_job=nullptr;
        // One refresh after our own operation (KDirNotify normally precedes it).
        m_lister->updateDirectory(trashUrl());
        emit changed();
        emit emptyFinished(error,text);
    });
    qInfo().noquote()<<"UNITYQT_TRASH_EMPTY requested";
    job->start();
    emit changed();
    return true;
}
