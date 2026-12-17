// Isolated qualification of the launcher Trash backend (standalone/trash-state.*)
// against the real KIO trash worker, KDirNotify and KDE's confirmation dialog.
//
// DESTRUCTIVE: empties the Trash that KIO sees. It therefore refuses to run
// unless HOME, XDG_DATA_HOME and XDG_CONFIG_HOME are inside SANDBOX, the session
// bus is private (UNITYQT_TRASH_PRIVATE_BUS=1 set by the caller under
// dbus-run-session) and no Trash directory of the real user exists on any
// mounted filesystem outside SANDBOX. Only files it created itself are trashed.
// Optional TOPDIR (a writable directory on another mounted filesystem, without
// an existing .Trash-UID) exercises a second volume's Trash; the script removes
// TOPDIR/.Trash-UID afterwards.
//
// Usage: trash-state-test SANDBOX [TOPDIR]
#include <QApplication>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QProcess>
#include <QPushButton>
#include <QStandardPaths>
#include <QStorageInfo>
#include <QTest>
#include <QTimer>
#include <KConfig>
#include <KConfigGroup>
#include <KCoreDirLister>
#include <KFileItem>
#include <KIO/CopyJob>
#include <KIO/DeleteJob>
#include <KJob>
#include <KJobUiDelegate>
#include <cstdio>
#include <functional>
#include <unistd.h>
#include "trash-state.h"

namespace {
int failures=0;
void check(bool ok,const char *name,const QString &detail=QString())
{
    std::printf("%s %s %s\n",ok?"PASS":"FAIL",name,qPrintable(detail));
    std::fflush(stdout);
    if (!ok) ++failures;
}
void info(const char *name,const QString &detail) { std::printf("INFO %s %s\n",name,qPrintable(detail)); std::fflush(stdout); }
bool waitFor(const std::function<bool()> &condition,int ms=8000)
{
    QElapsedTimer t; t.start();
    while (!condition() && t.elapsed()<ms) QTest::qWait(20);
    return condition();
}
QString sandbox;
QString homeTrash() { return QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation)+"/Trash"; }
QStringList trashedNames(const QString &trash)
{
    return QDir(trash+"/files").entryList(QDir::AllEntries|QDir::NoDotAndDotDot|QDir::Hidden);
}
QString makeFile(const QString &dir,const QString &name)
{
    QDir().mkpath(dir);
    QFile f(dir+"/"+name);
    if (!f.open(QIODevice::WriteOnly)) return {};
    f.write("UnityQt disposable trash fixture\n");
    return f.fileName();
}
QString lastJobError;
bool runJob(KJob *job)
{
    bool done=false; int error=0;
    QObject::connect(job,&KJob::result,[&](KJob *j){ done=true; error=j->error(); lastJobError=j->errorString(); });
    job->start();
    return waitFor([&]{return done;},15000) && !error;
}
bool trashLocal(const QString &path) { return runJob(KIO::trash(QUrl::fromLocalFile(path),KIO::HideProgressInfo)); }
// External (separate process, KIO client): kioclient as Dolphin-like application.
int kioclient(const QStringList &args)
{
    QProcess p;
    p.start(QStringLiteral("kioclient"),QStringList{QStringLiteral("--noninteractive")}+args);
    if (!p.waitForFinished(20000)) { p.kill(); return -1; }
    return p.exitCode();
}
QDialog *visibleDialog()
{
    for (auto *w:QApplication::topLevelWidgets())
        if (auto *d=qobject_cast<QDialog*>(w); d && d->isVisible()) return d;
    return nullptr;
}
QString dialogText(QDialog *d)
{
    QStringList parts{d->windowTitle()};
    for (auto *b:d->findChildren<QAbstractButton*>()) parts.append(b->text());
    return parts.join(" | ");
}
bool press(QDialog *d,bool accept)
{
    auto *box=d->findChild<QDialogButtonBox*>();
    if (!box) return false;
    for (auto *b:box->buttons()) {
        const auto role=box->buttonRole(b);
        if (accept ? (role==QDialogButtonBox::AcceptRole || role==QDialogButtonBox::YesRole)
                   : (role==QDialogButtonBox::RejectRole || role==QDialogButtonBox::NoRole)) {
            QTest::mouseClick(b,Qt::LeftButton);
            return true;
        }
    }
    return false;
}
void setConfirm(bool confirm)
{
    KConfig kiorc(QStringLiteral("kiorc"),KConfig::NoGlobals);
    KConfigGroup(&kiorc,QStringLiteral("Confirmations")).writeEntry("ConfirmEmptyTrash",confirm);
    kiorc.sync();
}
bool inside(const QString &path) { return QDir::cleanPath(path).startsWith(sandbox+"/"); }

// Refuses any environment in which emptying could reach a real Trash.
bool safeEnvironment(const QString &topdir)
{
    const QString uid=QString::number(getuid());
    bool ok=true;
    for (const char *var:{"HOME","XDG_DATA_HOME","XDG_CONFIG_HOME","XDG_CACHE_HOME"}) {
        const QString v=qEnvironmentVariable(var);
        if (!inside(v)) { info("unsafe-env",QStringLiteral("%1=%2").arg(var,v)); ok=false; }
    }
    if (!inside(homeTrash())) { info("unsafe-home-trash",homeTrash()); ok=false; }
    if (qEnvironmentVariable("UNITYQT_TRASH_PRIVATE_BUS")!="1") { info("unsafe-bus","not private"); ok=false; }
    for (const auto &volume:QStorageInfo::mountedVolumes()) {
        const QString root=volume.rootPath();
        for (const QString &t:{root+"/.Trash-"+uid,root+"/.Trash/"+uid})
            if (QFileInfo::exists(t) && !inside(t)) { info("unsafe-existing-trash",t); ok=false; }
    }
    if (!topdir.isEmpty() && QFileInfo::exists(topdir+"/.Trash-"+uid)) { info("unsafe-topdir-trash",topdir); ok=false; }
    return ok;
}
}

int main(int argc,char **argv)
{
    QApplication app(argc,argv);
    const auto args=app.arguments();
    if (args.size()<2 || args.size()>3) { std::fprintf(stderr,"usage: trash-state-test SANDBOX [TOPDIR]\n"); return 2; }
    sandbox=QDir::cleanPath(QFileInfo(args.at(1)).absoluteFilePath());
    const QString topdir=args.size()==3 ? QDir::cleanPath(args.at(2)) : QString();
    const bool safe=safeEnvironment(topdir);
    check(safe,"isolation-guard",sandbox);
    if (!safe) { std::printf("RESULT FAIL failures=%d (refused to run outside the sandbox)\n",failures); return 1; }
    const QString files=sandbox+"/work";
    setConfirm(true);
    info("home-trash",homeTrash());

    // 1. Startup with an empty Trash.
    {
        TrashState state;
        check(waitFor([&]{return state.ready();}),"startup-empty-ready");
        check(state.empty() && state.count()==0 && state.iconName()=="user-trash","startup-empty-state",
              QStringLiteral("%1 %2").arg(state.count()).arg(state.iconName()));
    }
    TrashState state;
    waitFor([&]{return state.ready();});
    int changes=0;
    QObject::connect(&state,&TrashState::changed,[&]{++changes;});

    // 2. Empty -> full through KIO in this process.
    check(trashLocal(makeFile(files,"alpha.txt")),"trash-first-item");
    check(waitFor([&]{return state.count()==1;}),"transition-empty-to-full",QString::number(state.count()));
    check(!state.empty() && state.iconName()=="user-trash-full","icon-full",state.iconName());

    // 3. External KIO client process (Dolphin uses the same KIO trash job).
    const QString beta=makeFile(files,"beta.txt");
    check(kioclient({"move",QUrl::fromLocalFile(beta).toString(),"trash:/"})==0,"external-kioclient-move");
    check(waitFor([&]{return state.count()==2;}),"external-trash-detected",QString::number(state.count()));
    const QString dot=makeFile(files,".hidden-gamma");
    check(trashLocal(dot) && waitFor([&]{return state.count()==3;}),"hidden-entry-counted",QString::number(state.count()));

    // 4. Non-KIO application (GIO): reported, not required; KIO is not notified.
    const QString delta=makeFile(files,"delta.txt");
    QProcess gio; gio.start("gio",{"trash",delta}); gio.waitForFinished(15000);
    if (gio.exitCode()==0) {
        const bool seen=waitFor([&]{return state.count()==4;},3000);
        info("external-gio-trash",seen ? "detected" : "not detected without KDirNotify");
        if (!seen) {
            // Any later KIO notification brings the state up to date.
            const QString eps=makeFile(files,"epsilon.txt");
            check(trashLocal(eps) && waitFor([&]{return state.count()==5;}),"gio-item-counted-after-next-notification",
                  QString::number(state.count()));
        }
    } else info("external-gio-trash","gio unavailable");

    // 5. Second mounted volume (TOPDIR/.Trash-UID), merged into trash:/ by KIO.
    if (!topdir.isEmpty()) {
        const int before=state.count();
        const QString other=makeFile(topdir+"/unityqt-trash-fixture","zeta.txt");
        const bool trashed=trashLocal(other);
        const QString uid=QString::number(getuid());
        const bool onVolume=trashedNames(topdir+"/.Trash-"+uid).contains("zeta.txt");
        info("second-volume",QStringLiteral("trashed %1, stored in %2 %3").arg(trashed).arg(onVolume ? topdir+"/.Trash-"+uid : "home Trash",lastJobError));
        check(trashed && waitFor([&]{return state.count()==before+1;}),"second-volume-item-counted",QString::number(state.count()));
        QDir(topdir+"/unityqt-trash-fixture").removeRecursively();
    }

    // 6. Remove one item while others remain (external KIO delete of trash:/ entry).
    KCoreDirLister lister;
    lister.setShowHiddenFiles(true);
    lister.openUrl(QUrl("trash:/"));
    waitFor([&]{return lister.isFinished() && lister.items().count()==state.count();});
    QUrl alphaUrl;
    for (const auto &item:lister.items()) if (item.name()=="alpha.txt" || item.text()=="alpha.txt") alphaUrl=item.url();
    const int before=state.count();
    check(alphaUrl.isValid() && kioclient({"remove",alphaUrl.toString()})==0,"external-remove-one",alphaUrl.toString());
    check(waitFor([&]{return state.count()==before-1;}) && state.iconName()=="user-trash-full","remove-one-others-remain",
          QString::number(state.count()));

    // 7. Startup with a non-empty Trash.
    {
        TrashState second;
        check(waitFor([&]{return second.ready();}) && second.count()==state.count() && second.iconName()=="user-trash-full",
              "startup-full-state",QString::number(second.count()));
    }

    // 8. Empty Trash, confirmation cancelled: KDE dialog, nothing deleted,
    //    repeated activation refused while the workflow runs.
    const QStringList kept=trashedNames(homeTrash());
    int lastError=-1;
    QObject::connect(&state,&TrashState::emptyFinished,[&](int e,const QString &){lastError=e;});
    check(state.emptyTrash(),"empty-cancel-started");
    check(state.emptying(),"emptying-while-confirming");
    QDialog *dialog=nullptr;
    check(waitFor([&]{return (dialog=visibleDialog());}),"native-confirmation-shown",dialog ? dialogText(dialog) : QString());
    check(!state.emptyTrash(),"repeat-refused-while-confirming");
    check(state.job() && state.job()->uiDelegate() && state.job()->uiDelegate()->isAutoErrorHandlingEnabled(),
          "kio-error-reporting-delegate");
    check(dialog && press(dialog,false),"confirmation-cancel-pressed");
    check(waitFor([&]{return !state.emptying();}),"cancel-finishes",QString::number(lastError));
    check(lastError==KJob::KilledJobError,"cancel-reported-as-cancelled",QString::number(lastError));
    QTest::qWait(500);
    check(trashedNames(homeTrash())==kept && !state.empty(),"cancel-leaves-contents",trashedNames(homeTrash()).join(','));

    // 9. Error: the Trash "files" directory is read-only, so no entry can be
    //    removed (KIO's trash worker reports ERR_CANNOT_DELETE).
    const QString filesDir=homeTrash()+"/files";
    const auto writable=QFile::permissions(filesDir);
    QFile::setPermissions(filesDir,QFileDevice::ReadOwner|QFileDevice::ExeOwner);
    setConfirm(false);
    lastError=-1;
    // KIO's delegate shows the error modally after the result: record and close it.
    QString errorText;
    QTimer closer;
    QObject::connect(&closer,&QTimer::timeout,[&]{
        if (auto *d=visibleDialog()) { errorText=dialogText(d); d->close(); }
    });
    closer.start(100);
    check(state.emptyTrash(),"error-empty-started");
    check(waitFor([&]{return !state.emptying();},20000),"error-finishes");
    check(lastError>0 && lastError!=KJob::KilledJobError,"error-reported",QString::number(lastError));
    check(waitFor([&]{return !errorText.isEmpty();},3000),"error-shown-by-kio-delegate",errorText);
    closer.stop();
    QFile::setPermissions(filesDir,writable);
    check(trashedNames(homeTrash())==kept && waitFor([&]{return state.count()==kept.size();}) && state.iconName()=="user-trash-full",
          "error-state-remains-full",QString::number(state.count()));

    // 10. Confirmation disabled by KDE preference: no dialog, emptied directly.
    trashLocal(makeFile(files,"eta.txt"));
    lastError=-1;
    check(state.emptyTrash(),"no-confirm-empty-started");
    check(!state.emptyTrash(),"repeat-refused-while-deleting");
    bool dialogSeen=false;
    waitFor([&]{ if (visibleDialog()) dialogSeen=true; return !state.emptying(); },20000);
    check(!dialogSeen,"preference-no-confirmation-respected");
    check(lastError==0,"no-confirm-empty-succeeded",QString::number(lastError));
    check(waitFor([&]{return state.count()==0;}) && state.iconName()=="user-trash","transition-full-to-empty",
          QString::number(state.count()));
    check(trashedNames(homeTrash()).isEmpty(),"home-trash-files-removed",trashedNames(homeTrash()).join(','));

    // 11. Confirmation enabled: accept in KDE's dialog.
    setConfirm(true);
    trashLocal(makeFile(files,"theta.txt"));
    waitFor([&]{return state.count()==1;});
    lastError=-1;
    check(state.emptyTrash(),"confirm-empty-started");
    dialog=nullptr;
    check(waitFor([&]{return (dialog=visibleDialog());}) && press(dialog,true),"confirmation-accept-pressed",
          dialog ? dialogText(dialog) : QString());
    check(waitFor([&]{return !state.emptying();},20000) && lastError==0,"confirm-empty-succeeded",QString::number(lastError));
    check(waitFor([&]{return state.empty();}) && state.iconName()=="user-trash","confirm-empty-state",
          QString::number(state.count()));
    // Only dialogs were ever shown: no file manager or other window was opened.
    int windows=0;
    for (auto *w:QApplication::topLevelWidgets()) if (w->isVisible()) ++windows;
    check(windows==0,"no-window-left-open",QString::number(windows));
    check(changes>0,"change-notifications",QString::number(changes));

    std::printf("RESULT %s failures=%d\n",failures?"FAIL":"PASS",failures);
    return failures?1:0;
}
