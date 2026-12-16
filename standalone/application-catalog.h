#pragma once
#include <QObject>
#include <QVariantList>
#include <KService>
#include <QHash>
#include <QStringList>

class ApplicationCatalog final : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList catalog READ catalog CONSTANT)
    Q_PROPERTY(QStringList pinIds READ pinIds NOTIFY pinsChanged)
    Q_PROPERTY(bool nativeLauncher READ nativeLauncher CONSTANT)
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
    Q_INVOKABLE bool launch(const QString &identity);
signals:
    void launchStatusChanged();
    void pinsChanged();
private:
    bool savePins(const QStringList &ids);
    QStringList m_pinIds;
    QVariantList m_catalog;
    QHash<QString,KService::Ptr> m_services;
    QString m_status;
    bool m_nativeLaunch=false;
};
