#include "application-identity.h"
#include <KApplicationTrader>
#include <KService>
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QHash>
#include <QRegularExpression>
#include <QSet>

namespace {
QString stripDesktop(QString id)
{
    if (id.endsWith(QLatin1String(".desktop"),Qt::CaseInsensitive)) id.chop(8);
    return id;
}
KService::Ptr byDesktopId(const QString &id)
{
    if (id.isEmpty()) return {};
    auto s=KService::serviceByDesktopName(id);
    if (!s) s=KService::serviceByDesktopName(id.toLower());
    return s && s->isValid() && s->isApplication() ? s : KService::Ptr();
}
QVariantMap entry(const KService::Ptr &s,const char *method)
{
    return {{"desktopId",s->storageId()},{"name",s->name()},{"method",QString::fromLatin1(method)}};
}
QStringList cgroupPaths(const QString &cgroup)
{
    QStringList paths;
    for (const QString &line:cgroup.split(QLatin1Char('\n'),Qt::SkipEmptyParts))
        paths.append(line.section(QLatin1Char(':'),2).trimmed());
    return paths;
}
QString unescapeUnit(QString s)
{
    // systemd unit-name escaping: \xNN for bytes outside [A-Za-z0-9:_.].
    static const QRegularExpression hex(QStringLiteral("\\\\x([0-9a-fA-F]{2})"));
    QString out;
    qsizetype last=0;
    for (auto it=hex.globalMatch(s);it.hasNext();) {
        const auto m=it.next();
        out+=s.mid(last,m.capturedStart()-last)+QChar(m.captured(1).toInt(nullptr,16));
        last=m.capturedEnd();
    }
    return out+s.mid(last);
}
// /proc/PID/stat: ppid, tty_nr and starttime follow the parenthesised comm.
bool readStat(int pid,int *ppid,int *tty,qulonglong *start)
{
    QFile f(QStringLiteral("/proc/%1/stat").arg(pid));
    if (!f.open(QIODevice::ReadOnly)) return false;
    const QByteArray s=f.readAll();
    const auto close=s.lastIndexOf(')');
    if (close<0) return false;
    const auto fields=s.mid(close+2).split(' ');
    if (fields.size()<20) return false;
    if (ppid) *ppid=fields.at(1).toInt();
    if (tty) *tty=fields.at(4).toInt();
    if (start) *start=fields.at(19).toULongLong();
    return true;
}
}

ApplicationIdentity::ApplicationIdentity(QObject *parent):QObject(parent) {}

QStringList ApplicationIdentity::sandboxDesktopIds(const QString &cgroup)
{
    // snapd: snap.<snap>.<app>-<uuid>.scope (or .service for daemons).
    static const QRegularExpression snap(QStringLiteral("(?:^|/)snap\\.([a-z0-9-]+)\\.([A-Za-z0-9-]+?)(?:-[0-9a-f-]{8,})?\\.(?:scope|service)$"));
    // Flatpak: app-flatpak-<escaped id>-<n>.scope.
    static const QRegularExpression flatpak(QStringLiteral("(?:^|/)app-flatpak-(.+)-[0-9]+\\.scope$"));
    QStringList ids;
    for (const QString &path:cgroupPaths(cgroup)) {
        if (const auto m=snap.match(path); m.hasMatch())
            ids.append(m.captured(1)+QLatin1Char('_')+m.captured(2));
        else if (const auto f=flatpak.match(path); f.hasMatch())
            ids.append(unescapeUnit(f.captured(1)));
    }
    ids.removeDuplicates();
    return ids;
}

QStringList ApplicationIdentity::launchScopeDesktopIds(const QString &cgroup)
{
    // systemd XDG application units (systemd.io/DESKTOP_ENVIRONMENTS):
    // app-[<launcher>-]<ApplicationID>-<RANDOM>.scope and
    // app-[<launcher>-]<ApplicationID>[@<RANDOM>].service. Unescaped '-'
    // separates fields; the ID itself has '-' escaped as \x2d.
    static const QRegularExpression scope(QStringLiteral("(?:^|/)app-(.+)-[^-/]+\\.scope$"));
    static const QRegularExpression service(QStringLiteral("(?:^|/)app-([^@/]+)(?:@[^/]*)?\\.service$"));
    QStringList ids;
    for (const QString &path:cgroupPaths(cgroup)) {
        auto m=scope.match(path);
        if (!m.hasMatch()) m=service.match(path);
        if (!m.hasMatch()) continue;
        const QStringList fields=m.captured(1).split(QLatin1Char('-'));
        // Launcher-prefixed form only when exactly one prefix field remains.
        if (fields.size()==1) ids.append(unescapeUnit(fields.at(0)));
        else if (fields.size()==2 && fields.at(0)!=QLatin1String("flatpak")) ids.append(unescapeUnit(fields.at(1)));
    }
    ids.removeDuplicates();
    return ids;
}

bool ApplicationIdentity::launchedProcess(int pid,const QList<Process> &scope)
{
    QHash<int,Process> byPid;
    for (const auto &p:scope) byPid.insert(p.pid,p);
    if (!byPid.contains(pid)) return false;
    QSet<int> ancestors;
    for (int p=byPid.value(pid).ppid,guard=0;p>0 && guard<4096;++guard) {
        ancestors.insert(p);
        p=byPid.contains(p) ? byPid.value(p).ppid : 0;
    }
    const qulonglong start=byPid.value(pid).start;
    for (const auto &p:scope)
        if (p.pid!=pid && p.start<start && !ancestors.contains(p.pid)) return false;
    return true;
}

ApplicationIdentity::Context ApplicationIdentity::processContext(int pid)
{
    Context c;
    if (pid<=0) return c;
    QFile f(QStringLiteral("/proc/%1/cgroup").arg(pid));
    if (f.open(QIODevice::ReadOnly)) c.cgroup=QString::fromUtf8(f.readAll());
    int tty=0;
    if (readStat(pid,nullptr,&tty,nullptr)) c.controllingTerminal=tty!=0;
    // cgroup v2 unified hierarchy: the scope's processes.
    for (const QString &path:cgroupPaths(c.cgroup)) {
        QFile procs(QStringLiteral("/sys/fs/cgroup")+path+QStringLiteral("/cgroup.procs"));
        if (path.isEmpty() || !procs.open(QIODevice::ReadOnly)) continue;
        QList<Process> scope;
        for (const QByteArray &line:procs.readAll().split('\n')) {
            Process p;
            p.pid=line.trimmed().toInt();
            if (p.pid>0 && readStat(p.pid,&p.ppid,nullptr,&p.start)) scope.append(p);
        }
        c.scopeLaunch=launchedProcess(pid,scope);
        break;
    }
    return c;
}

QVariantMap ApplicationIdentity::resolveWithContext(const QString &appId,const Context &context) const
{
    const QString id=stripDesktop(appId.trimmed());
    if (auto s=byDesktopId(id)) return entry(s,"desktop-id");
    for (const QString &candidate:sandboxDesktopIds(context.cgroup))
        if (auto s=byDesktopId(candidate)) return entry(s,"sandbox-scope");
    if (!id.isEmpty()) {
        const auto matches=KApplicationTrader::query([&](const KService::Ptr &s){
            return s && s->isValid() &&
                s->property<QString>(QStringLiteral("StartupWMClass")).compare(id,Qt::CaseInsensitive)==0;
        });
        if (matches.size()==1) return entry(matches.first(),"startup-wm-class");
    }
    if (!context.controllingTerminal && context.scopeLaunch)
        for (const QString &candidate:launchScopeDesktopIds(context.cgroup))
            if (auto s=byDesktopId(candidate)) return entry(s,"launch-scope");
    return {};
}

QVariantMap ApplicationIdentity::resolve(const QString &appId,int pid)
{
    const QString key=appId+QLatin1Char('\n')+QString::number(pid);
    if (auto it=m_cache.constFind(key); it!=m_cache.constEnd()) return *it;
    const Context context=processContext(pid);
    const QVariantMap result=resolveWithContext(appId,context);
    // One journal line per window identity: the evidence for name resolution.
    qInfo().noquote()<<"UNITYQT_APP_IDENTITY"<<appId<<pid<<"->"
        <<(result.isEmpty() ? QStringLiteral("none") : result.value("desktopId").toString()+" "+result.value("method").toString())
        <<"tty="+QString::number(context.controllingTerminal)<<"launch="+QString::number(context.scopeLaunch);
    m_cache.insert(key,result);
    return result;
}
