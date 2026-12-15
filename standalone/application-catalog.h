#pragma once
#include <QObject>
#include <QVariantList>
#include <KService>
#include <QHash>

class ApplicationCatalog final : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList catalog READ catalog CONSTANT)
    Q_PROPERTY(QString launchStatus READ launchStatus NOTIFY launchStatusChanged)
public:
    explicit ApplicationCatalog(QObject *parent=nullptr,bool nativeLaunch=false);
    QVariantList catalog() const {return m_catalog;}
    QString launchStatus() const {return m_status;}
    Q_INVOKABLE bool launch(const QString &identity);
signals:
    void launchStatusChanged();
private:
    QVariantList m_catalog;
    QHash<QString,KService::Ptr> m_services;
    QString m_status;
    bool m_nativeLaunch=false;
};
