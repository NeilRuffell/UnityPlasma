/*
    SPDX-FileCopyrightText: 2016 Eike Hein <hein@kde.org>
    SPDX-FileCopyrightText: 2023 Harald Sitter <sitter@kde.org>
    SPDX-FileCopyrightText: 2026 UnityQt contributors

    SPDX-License-Identifier: LGPL-2.1-only OR LGPL-3.0-only OR LicenseRef-KDE-Accepted-LGPL
*/
#pragma once
#include <KService>
#include <QHash>
#include <QObject>
#include <QUrl>
#include <QVariantMap>

// The shell's single window -> desktop entry resolver, used for the panel's
// application name. It is a port of KDE Plasma 6.7.5's own task-manager
// resolver (plasma-workspace v6.7.5 libtaskmanager/tasktools.cpp:
// windowUrlFromMetadata, servicesFromPid, servicesFromCmdLine and the
// name/id part of appDataFromUrl), called the way WaylandTasksModel calls it
// (appId, pid, resourceName). Ported rather than linked because libtaskmanager
// is a Plasma desktop library whose headers ship only in plasma-workspace-dev;
// tests/application-identity-test.cpp checks the port against the real
// libtaskmanager on identical fixtures. No per-application rules.
class ApplicationIdentity : public QObject {
    Q_OBJECT
public:
    explicit ApplicationIdentity(QObject *parent=nullptr);
    // {name, desktopId, url}: AppData.name/id/url for the window, as Plasma's
    // task manager computes them. Empty map when no application is found.
    Q_INVOKABLE QVariantMap resolve(const QString &appId,int pid);

    // Ports of the TaskManager functions (same names and semantics).
    static QUrl windowUrlFromMetadata(const QString &appId,quint32 pid=0,const QString &xWindowsWMClassName=QString());
    static KService::List servicesFromPid(quint32 pid);
    static KService::List servicesFromCmdLine(const QString &cmdLine,const QString &processName);
    struct AppData { QString id; QString name; QUrl url; };
    static AppData appDataFromUrl(const QUrl &url);
private:
    QHash<QString,QVariantMap> m_cache;
};
