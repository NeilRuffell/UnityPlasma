#pragma once
#include <QObject>
#include <QVariantMap>
#include <QVariantList>
#include <QStringList>
#include <QPointer>
#include <QProcess>
#include <QTimer>
class QMenu;
class QWindow;

class IndicatorBackend final : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList items READ items NOTIFY changed)
public:
    explicit IndicatorBackend(QObject *parent=nullptr);
    QVariantList items() const;
    QVariantMap network() const {return m_network;}
    QVariantMap battery() const {return m_battery;}
    int volume() const {return m_volume;}
    bool muted() const {return m_muted;}
    void refreshVolume();
    void setVolume(int value);
    void setMuted(bool muted);
    void setWireless(bool enabled);
signals:
    void changed();
private slots:
    void refreshSystem();
    void propertiesChanged(const QString &,const QVariantMap &,const QStringList &);
private:
    void fetchProperties(const QString &,const QString &,const QString &,bool);
    void audioCommand(const QStringList &args);
    QVariantMap m_network,m_battery;
    QString m_wpctl;
    QProcess m_audio;
    QTimer m_fallback,m_volumeDebounce,m_systemTimer,m_audioTimeout;
    bool m_networkPending=false,m_batteryPending=false;
    int m_volume=-1;
    bool m_muted=false;
};

class IndicatorMenu final : public QObject {
    Q_OBJECT
public:
    IndicatorMenu(IndicatorBackend *backend,QWindow *panel);
    ~IndicatorMenu() override;
    Q_INVOKABLE bool openAt(const QString &id,int x);
private:
    IndicatorBackend *m_backend;
    QWindow *m_panel;
    QPointer<QMenu> m_menu;
    QString m_id;
};
