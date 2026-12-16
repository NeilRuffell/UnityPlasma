#pragma once
#include <QObject>
#include <QVariantMap>
#include <QVariantList>
#include <QStringList>
#include <QPointer>
#include <QProcess>
#include <QTimer>
#include <functional>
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
    QString connectionName() const {return m_connectionName;}
    int wifiStrength() const {return m_wifiStrength;}
    QStringList connectedBluetooth() const {return m_blueConnected;}
    int inputVolume() const {return m_inputVolume;}
    bool inputMuted() const {return m_inputMuted;}
    void refreshInput();
    void setInputVolume(int value);
    void setInputMuted(bool muted);
    int volume() const {return m_volume;}
    bool muted() const {return m_muted;}
    void refreshVolume();
    void setVolume(int value);
    void setMuted(bool muted);
    void setWireless(bool enabled);
    int brightness() const {return m_brightness;}
    int brightnessMax() const {return m_brightnessMax;}
    int brightnessMin() const;
    QString profile() const {return m_profile;}
    QStringList profiles() const {return m_profiles;}
    bool bluetoothAvailable() const {return !m_bluePath.isEmpty();}
    bool bluetoothPowered() const {return m_bluePowered;}
    void setBrightness(int value);
    void setProfile(const QString &profile);
    void setBluetooth(bool powered);
    void openSettings(const QString &module);
signals:
    void changed();
private slots:
    void refreshSystem();
    void propertiesChanged(const QString &,const QVariantMap &,const QStringList &);
    void brightnessChanged(int value);
    void brightnessMaxChanged(int value);
    void profileChanged(const QString &profile);
    void profilesChanged(const QStringList &profiles);
private:
    void fetchProperties(const QString &,const QString &,const QString &,bool);
    void audioCommand(const QStringList &args);
    void refreshPower();
    void refreshNetworkDetails();
    void refreshBluetooth();
    void powerCall(const QString &path,const QString &interface,const QString &method,const QVariantList &args,std::function<void(const QVariant &)> callback);
    int m_brightness=-1,m_brightnessMax=-1,m_brightnessSafeMin=-1;
    QString m_profile,m_bluePath;
    QStringList m_profiles,m_blueConnected;
    QString m_connectionPath,m_connectionName;
    int m_wifiStrength=-1,m_connectionGeneration=0;
    bool m_connectionPending=false;
    bool m_bluePowered=false,m_bluePending=false;
    QVariantMap m_network,m_battery;
    QString m_wpctl;
    QProcess m_audio;
    QTimer m_fallback,m_volumeDebounce,m_systemTimer,m_audioTimeout;
    bool m_networkPending=false,m_batteryPending=false;
    int m_volume=-1;
    bool m_muted=false;
    int m_inputVolume=-1;
    bool m_inputMuted=false,m_inputPending=false;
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
