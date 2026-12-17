#include "application-identity.h"
#include <KApplicationTrader>
#include <KService>
#include <QDebug>
#include <QFile>
#include <QRegularExpression>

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
}

ApplicationIdentity::ApplicationIdentity(QObject *parent):QObject(parent) {}

QStringList ApplicationIdentity::sandboxDesktopIds(const QString &cgroup)
{
    // snapd: snap.<snap>.<app>-<uuid>.scope (or .service for daemons).
    static const QRegularExpression snap(QStringLiteral("(?:^|/)snap\\.([a-z0-9-]+)\\.([A-Za-z0-9-]+?)(?:-[0-9a-f-]{8,})?\\.(?:scope|service)$"));
    // Flatpak: app-flatpak-<escaped id>-<n>.scope.
    static const QRegularExpression flatpak(QStringLiteral("(?:^|/)app-flatpak-(.+)-[0-9]+\\.scope$"));
    QStringList ids;
    for (const QString &line:cgroup.split(QLatin1Char('\n'),Qt::SkipEmptyParts)) {
        const QString path=line.section(QLatin1Char(':'),2).trimmed();
        if (const auto m=snap.match(path); m.hasMatch())
            ids.append(m.captured(1)+QLatin1Char('_')+m.captured(2));
        else if (const auto f=flatpak.match(path); f.hasMatch())
            ids.append(QString(f.captured(1)).replace(QLatin1String("\\x2d"),QLatin1String("-")));
    }
    ids.removeDuplicates();
    return ids;
}

QVariantMap ApplicationIdentity::resolveWithCgroup(const QString &appId,const QString &cgroup) const
{
    const QString id=stripDesktop(appId.trimmed());
    if (auto s=byDesktopId(id)) return entry(s,"desktop-id");
    for (const QString &candidate:sandboxDesktopIds(cgroup))
        if (auto s=byDesktopId(candidate)) return entry(s,"sandbox-scope");
    if (!id.isEmpty()) {
        const auto matches=KApplicationTrader::query([&](const KService::Ptr &s){
            return s && s->isValid() &&
                s->property<QString>(QStringLiteral("StartupWMClass")).compare(id,Qt::CaseInsensitive)==0;
        });
        if (matches.size()==1) return entry(matches.first(),"startup-wm-class");
    }
    return {};
}

QVariantMap ApplicationIdentity::resolve(const QString &appId,int pid)
{
    const QString key=appId+QLatin1Char('\n')+QString::number(pid);
    if (auto it=m_cache.constFind(key); it!=m_cache.constEnd()) return *it;
    QString cgroup;
    if (pid>0) {
        QFile f(QStringLiteral("/proc/%1/cgroup").arg(pid));
        if (f.open(QIODevice::ReadOnly)) cgroup=QString::fromUtf8(f.readAll());
    }
    const QVariantMap result=resolveWithCgroup(appId,cgroup);
    // One journal line per window identity: the evidence for name resolution.
    qInfo().noquote()<<"UNITYQT_APP_IDENTITY"<<appId<<pid<<"->"
        <<(result.isEmpty() ? QStringLiteral("none") : result.value("desktopId").toString()+" "+result.value("method").toString());
    m_cache.insert(key,result);
    return result;
}
