// Host qualification probe: resolves one live window (app_id, pid) with the
// shell's resolver (ApplicationIdentity, the libtaskmanager port) and with the
// installed Plasma libtaskmanager itself (TaskManager::windowUrlFromMetadata,
// loaded with dlopen so no plasma-workspace-dev headers are needed), and
// prints both with generic diagnostics. Never used by the shell runtime.
#include "application-identity.h"
#include <KApplicationTrader>
#include <KProcessList>
#include <QFile>
#include <QGuiApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <cstdio>
#include <dlfcn.h>

int main(int argc,char **argv)
{
    QGuiApplication app(argc,argv);
    if (app.arguments().size()!=3) { std::fprintf(stderr,"usage: identity-parity-probe APP_ID PID\n"); return 2; }
    const QString appId=app.arguments().at(1);
    const quint32 pid=app.arguments().at(2).toUInt();
    QJsonObject out{{"appId",appId},{"pid",qint64(pid)}};
    const QUrl url=ApplicationIdentity::windowUrlFromMetadata(appId,pid);
    out["port"]=QJsonObject{{"url",url.toString()},{"name",ApplicationIdentity::appDataFromUrl(url).name}};
    using Fn=QUrl(*)(const QString &,quint32,const QString &);
    void *lib=dlopen("libtaskmanager.so.6",RTLD_NOW|RTLD_LOCAL);
    auto fn=lib ? reinterpret_cast<Fn>(dlsym(lib,"_ZN11TaskManager21windowUrlFromMetadataERK7QStringjS2_")) : nullptr;
    if (fn) {
        const QUrl kde=fn(appId,pid,QString());
        out["plasma"]=QJsonObject{{"url",kde.toString()},{"name",ApplicationIdentity::appDataFromUrl(kde).name}};
        out["parity"]=kde==url;
    } else {
        out["plasma"]=QJsonObject{{"error",QString::fromUtf8(dlerror())}};
    }
    // Generic diagnostics for this window: process facts and every entry that
    // any metadata rule could relate to it.
    const auto proc=KProcessList::processInfo(pid);
    out["cmdline"]=proc.command();
    out["processName"]=proc.name();
    QFile env(QStringLiteral("/proc/%1/environ").arg(pid));
    QJsonArray hints;
    if (env.open(QIODevice::ReadOnly))
        for (const QByteArray &kv:env.readAll().split('\0'))
            if (kv.startsWith("BAMF_DESKTOP_FILE_HINT=") || kv.startsWith("APPDIR=") || kv.startsWith("GIO_LAUNCHED_DESKTOP_FILE="))
                hints.append(QString::fromUtf8(kv));
    out["environmentHints"]=hints;
    const QString program=proc.command().section(QLatin1Char(' '),0,0).section(QLatin1Char('/'),-1);
    QJsonArray related;
    for (const auto &s:KApplicationTrader::query([](const KService::Ptr &){ return true; })) {
        const QString wm=s->property<QString>(QStringLiteral("StartupWMClass"));
        const QString exe=s->exec().section(QLatin1Char(' '),0,0).section(QLatin1Char('/'),-1);
        if (wm.compare(appId,Qt::CaseInsensitive)==0 || s->desktopEntryName().contains(appId,Qt::CaseInsensitive) ||
            s->name().compare(appId,Qt::CaseInsensitive)==0 || (!program.isEmpty() && exe==program) ||
            (!proc.name().isEmpty() && exe==proc.name()))
            related.append(QJsonObject{{"storageId",s->storageId()},{"menuId",s->menuId()},{"entryPath",s->entryPath()},
                {"name",s->name()},{"exec",s->exec()},{"startupWMClass",wm},{"noDisplay",s->noDisplay()}});
    }
    out["relatedEntries"]=related;
    std::printf("%s\n",QJsonDocument(out).toJson(QJsonDocument::Compact).constData());
    return 0;
}
