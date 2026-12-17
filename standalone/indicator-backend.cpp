#include "indicator-backend.h"
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusVariant>
#include <QDBusArgument>
#include <QDBusObjectPath>
#include <KIO/CommandLauncherJob>
#include <KJob>
#include <QActionGroup>
#include <QStandardPaths>
#include <QRegularExpression>
#include <QMenu>
#include <QAction>
#include <QWidgetAction>
#include <QCalendarWidget>
#include <QSlider>
#include <QLabel>
#include <QDate>
#include <QWindow>
#include <QIcon>
#include <QDebug>
#include <QSignalBlocker>
#include <QPair>
#include <QtMath>

namespace {
const QString nm="org.freedesktop.NetworkManager", nmPath="/org/freedesktop/NetworkManager";
const QString up="org.freedesktop.UPower", upPath="/org/freedesktop/UPower/devices/DisplayDevice", device="org.freedesktop.UPower.Device";
const QString properties="org.freedesktop.DBus.Properties";
const QString pd="org.kde.Solid.PowerManagement";
const QString brightPath="/org/kde/Solid/PowerManagement/Actions/BrightnessControl";
const QString brightIface="org.kde.Solid.PowerManagement.Actions.BrightnessControl";
const QString profilePath="/org/kde/Solid/PowerManagement/Actions/PowerProfile";
const QString profileIface="org.kde.Solid.PowerManagement.Actions.PowerProfile";
const QString blue="org.bluez",blueAdapter="org.bluez.Adapter1",blueDevice="org.bluez.Device1";
const QString activeConnection="org.freedesktop.NetworkManager.Connection.Active";
const QString accessPoint="org.freedesktop.NetworkManager.AccessPoint";
QString objectPath(const QVariant &value) {
    return value.value<QDBusObjectPath>().path();
}
QString batteryEstimate(const QVariantMap &b) {
    const int state=b.value("State").toInt();
    if(state!=1 && state!=2) return {};
    const qint64 seconds=b.value(state==1?"TimeToFull":"TimeToEmpty").toLongLong();
    if(seconds<=0) return {};
    const qint64 minutes=qMax<qint64>(1,seconds/60);
    const QString duration=minutes>=60 ? QObject::tr("%1 h %2 min").arg(minutes/60).arg(minutes%60)
                                      : QObject::tr("%1 min").arg(minutes);
    return state==1 ? QObject::tr("Estimated %1 until full").arg(duration)
                    : QObject::tr("Estimated %1 remaining").arg(duration);
}
QString networkStatus(const QVariantMap &n) {
    const int state=n.value("State").toInt();
    if (state>=70) return QObject::tr("Connected");
    if (state>=50) return QObject::tr("Connected (limited)");
    if (state==40) return QObject::tr("Connecting…");
    if (state==30) return QObject::tr("Disconnecting…");
    return QObject::tr("Disconnected");
}
QString batteryStatus(const QVariantMap &b) {
    switch (b.value("State").toInt()) {
    case 1: return QObject::tr("Charging");
    case 2: return QObject::tr("Discharging");
    case 4: return QObject::tr("Fully charged");
    case 5: return QObject::tr("Pending charge");
    case 6: return QObject::tr("Pending discharge");
    default: return QObject::tr("Battery");
    }
}
}

IndicatorBackend::IndicatorBackend(QObject *parent):QObject(parent) {
    auto bus=QDBusConnection::systemBus();
    bus.connect(nm,nmPath,properties,"PropertiesChanged",this,SLOT(propertiesChanged(QString,QVariantMap,QStringList)));
    bus.connect(up,upPath,properties,"PropertiesChanged",this,SLOT(propertiesChanged(QString,QVariantMap,QStringList)));
    bus.connect(blue,QString(),properties,"PropertiesChanged",this,SLOT(propertiesChanged(QString,QVariantMap,QStringList)));
    auto session=QDBusConnection::sessionBus();
    session.connect(pd,brightPath,brightIface,"brightnessChanged",this,SLOT(brightnessChanged(int)));
    session.connect(pd,brightPath,brightIface,"brightnessMaxChanged",this,SLOT(brightnessMaxChanged(int)));
    session.connect(pd,profilePath,profileIface,"currentProfileChanged",this,SLOT(profileChanged(QString)));
    session.connect(pd,profilePath,profileIface,"profileChoicesChanged",this,SLOT(profilesChanged(QStringList)));
    m_systemTimer.setInterval(30000);
    connect(&m_systemTimer,&QTimer::timeout,this,&IndicatorBackend::refreshSystem);
    m_systemTimer.start();
    refreshSystem();
    m_wpctl=QStandardPaths::findExecutable("wpctl");
    if (m_wpctl.isEmpty()) {qWarning()<<"UNITYQT_INDICATOR_AUDIO_UNAVAILABLE";return;}
    m_audio.setProcessChannelMode(QProcess::SeparateChannels);
    connect(&m_audio,&QProcess::finished,this,[this](int code,QProcess::ExitStatus status){
        m_audioTimeout.stop();
        const auto result=QString::fromUtf8(m_audio.readAllStandardOutput()).trimmed();
        static const QRegularExpression rx(QStringLiteral("^Volume: ([0-9]+(?:\\.[0-9]+)?)(?: \\[MUTED\\])?$"));
        const auto m=rx.match(result);
        int value=-1;bool muted=false;
        if(code==0 && status==QProcess::NormalExit && m.hasMatch()){
            value=qBound(0,qRound(m.captured(1).toDouble()*100),150);
            muted=result.endsWith("[MUTED]");
        }
        if(value!=m_volume || muted!=m_muted){m_volume=value;m_muted=muted;qInfo()<<"UNITYQT_INDICATOR_AUDIO"<<value<<muted;emit changed();}
    });
    connect(&m_audio,&QProcess::errorOccurred,this,[this](QProcess::ProcessError){m_audioTimeout.stop();if(m_volume!=-1){m_volume=-1;emit changed();}});
    m_audioTimeout.setSingleShot(true);m_audioTimeout.setInterval(1500);
    connect(&m_audioTimeout,&QTimer::timeout,this,[this]{if(m_audio.state()!=QProcess::NotRunning)m_audio.kill();});
    m_volumeDebounce.setSingleShot(true);m_volumeDebounce.setInterval(120);
    connect(&m_volumeDebounce,&QTimer::timeout,this,&IndicatorBackend::refreshVolume);
    m_fallback.setInterval(5000);
    connect(&m_fallback,&QTimer::timeout,this,&IndicatorBackend::refreshVolume);
    // Short native queries only. A permanent subscribe child would keep the
    // shell service cgroup nonempty and block safe live shell updates.
    m_fallback.start();
    refreshVolume();
}
void IndicatorBackend::refreshSystem(){
    fetchProperties(nm,nmPath,nm,false);
    fetchProperties(up,upPath,device,true);
    refreshPower();refreshBluetooth();
}
void IndicatorBackend::propertiesChanged(const QString &iface,const QVariantMap &values,const QStringList &invalidated){
    if(iface==nm) fetchProperties(nm,nmPath,nm,false);
    if(iface==device) fetchProperties(up,upPath,device,true);
    if(iface==blueAdapter || (iface==blueDevice && (values.contains("Connected") || values.contains("Alias") ||
        invalidated.contains("Connected") || invalidated.contains("Alias")))) refreshBluetooth();
}
void IndicatorBackend::fetchProperties(const QString &service,const QString &path,const QString &iface,bool battery){
    bool &pending=battery?m_batteryPending:m_networkPending;
    if(pending)return;pending=true;
    auto msg=QDBusMessage::createMethodCall(service,path,properties,"GetAll");msg<<iface;
    auto *w=new QDBusPendingCallWatcher(QDBusConnection::systemBus().asyncCall(msg,2000),this);
    connect(w,&QDBusPendingCallWatcher::finished,this,[this,battery](QDBusPendingCallWatcher *call){
        const auto r=call->reply();call->deleteLater();
        (battery?m_batteryPending:m_networkPending)=false;
        QVariantMap next;
        if(r.type()==QDBusMessage::ReplyMessage && r.arguments().size()==1)
            next=qdbus_cast<QVariantMap>(r.arguments().first());
        auto &state=battery?m_battery:m_network;
        if(next!=state){state=next;qInfo()<<"UNITYQT_INDICATOR_SYSTEM"<<(battery?"battery":"network")<<!state.isEmpty();emit changed();}
        if(!battery) refreshNetworkDetails();
    });
}
void IndicatorBackend::refreshNetworkDetails(){
    QString path=objectPath(m_network.value("PrimaryConnection"));
    if(!path.startsWith("/org/freedesktop/NetworkManager/ActiveConnection/")) path.clear();
    if(path!=m_connectionPath){
        m_connectionPath=path;++m_connectionGeneration;m_connectionPending=false;
        m_connectionName.clear();m_wifiStrength=-1;emit changed();
    }
    if(path.isEmpty() || m_connectionPending)return;
    const int generation=m_connectionGeneration;
    m_connectionPending=true;
    auto msg=QDBusMessage::createMethodCall(nm,path,properties,"GetAll");msg<<activeConnection;
    auto *watcher=new QDBusPendingCallWatcher(QDBusConnection::systemBus().asyncCall(msg,1500),this);
    connect(watcher,&QDBusPendingCallWatcher::finished,this,[this,generation](QDBusPendingCallWatcher *w){
        const auto reply=w->reply();w->deleteLater();
        if(generation!=m_connectionGeneration)return;
        QVariantMap state;
        if(reply.type()==QDBusMessage::ReplyMessage && reply.arguments().size()==1)
            state=qdbus_cast<QVariantMap>(reply.arguments().first());
        const QString name=state.value("Id").toString();
        const QString ap=objectPath(state.value("SpecificObject"));
        const auto publish=[this,generation,name](int strength){
            if(generation!=m_connectionGeneration)return;
            m_connectionPending=false;
            if(name!=m_connectionName || strength!=m_wifiStrength){
                m_connectionName=name;m_wifiStrength=strength;emit changed();
                qInfo()<<"UNITYQT_INDICATOR_NETWORK_DETAILS"<<!name.isEmpty()<<strength;
            }
        };
        if(state.value("Type").toString()!="802-11-wireless" ||
           !ap.startsWith("/org/freedesktop/NetworkManager/AccessPoint/")){publish(-1);return;}
        auto msg=QDBusMessage::createMethodCall(nm,ap,properties,"Get");msg<<accessPoint<<QStringLiteral("Strength");
        auto *query=new QDBusPendingCallWatcher(QDBusConnection::systemBus().asyncCall(msg,1500),this);
        connect(query,&QDBusPendingCallWatcher::finished,this,[publish](QDBusPendingCallWatcher *w){
            const auto reply=w->reply();w->deleteLater();int strength=-1;
            if(reply.type()==QDBusMessage::ReplyMessage && reply.arguments().size()==1){
                bool ok=false;
                const int value=reply.arguments().first().value<QDBusVariant>().variant().toInt(&ok);
                if(ok && value>=0 && value<=100)strength=value;
            }
            publish(strength);
        });
    });
}
void IndicatorBackend::refreshVolume(){
    if(m_wpctl.isEmpty() || m_audio.state()!=QProcess::NotRunning)return;
    m_audio.start(m_wpctl,{"get-volume","@DEFAULT_AUDIO_SINK@"});
    m_audioTimeout.start();
}
void IndicatorBackend::audioCommand(const QStringList &args){
    if(m_wpctl.isEmpty() || m_volume<0)return;
    auto *p=new QProcess(this);
    const bool source=args.contains("@DEFAULT_AUDIO_SOURCE@");
    connect(p,&QProcess::finished,this,[this,p,source](int code,QProcess::ExitStatus){
        if(code!=0) qWarning()<<"UNITYQT_INDICATOR_AUDIO_ACTION_FAILED"<<code;
        p->deleteLater();
        if(source)refreshInput();else m_volumeDebounce.start();
    });
    connect(p,&QProcess::errorOccurred,this,[p](QProcess::ProcessError){p->deleteLater();});
    p->start(m_wpctl,args);
    QTimer::singleShot(1500,p,[p]{if(p->state()!=QProcess::NotRunning)p->kill();});
}
void IndicatorBackend::setVolume(int value){if(value>=0&&value<=100)audioCommand({"set-volume","@DEFAULT_AUDIO_SINK@",QString::number(value)+"%"});}
void IndicatorBackend::setMuted(bool muted){audioCommand({"set-mute","@DEFAULT_AUDIO_SINK@",muted?"1":"0"});}
void IndicatorBackend::refreshInput(){
    if(m_wpctl.isEmpty() || m_inputPending)return;
    m_inputPending=true;
    auto *p=new QProcess(this);
    connect(p,&QProcess::finished,this,[this,p](int code,QProcess::ExitStatus status){
        const auto result=QString::fromUtf8(p->readAllStandardOutput()).trimmed();
        p->deleteLater();m_inputPending=false;
        static const QRegularExpression rx(QStringLiteral("^Volume: ([0-9]+(?:\\.[0-9]+)?)(?: \\[MUTED\\])?$"));
        const auto m=rx.match(result);
        int value=-1;bool muted=false;
        if(code==0 && status==QProcess::NormalExit && m.hasMatch()){
            value=qBound(0,qRound(m.captured(1).toDouble()*100),150);
            muted=result.endsWith("[MUTED]");
        }
        if(value!=m_inputVolume || muted!=m_inputMuted){
            m_inputVolume=value;m_inputMuted=muted;
            qInfo()<<"UNITYQT_INDICATOR_INPUT"<<value<<muted;emit changed();
        }
    });
    connect(p,&QProcess::errorOccurred,this,[this,p](QProcess::ProcessError error){
        if(error==QProcess::FailedToStart){p->deleteLater();m_inputPending=false;m_inputVolume=-1;emit changed();}
    });
    p->start(m_wpctl,{"get-volume","@DEFAULT_AUDIO_SOURCE@"});
    QTimer::singleShot(1500,p,[p]{if(p->state()!=QProcess::NotRunning)p->kill();});
}
void IndicatorBackend::setInputVolume(int value){if(m_inputVolume>=0&&value>=0&&value<=100)audioCommand({"set-volume","@DEFAULT_AUDIO_SOURCE@",QString::number(value)+"%"});}
void IndicatorBackend::setInputMuted(bool muted){if(m_inputVolume>=0)audioCommand({"set-mute","@DEFAULT_AUDIO_SOURCE@",muted?"1":"0"});}
void IndicatorBackend::setWireless(bool enabled){
    if(!m_network.contains("WirelessEnabled") || !m_network.value("WirelessHardwareEnabled").toBool())return;
    auto msg=QDBusMessage::createMethodCall(nm,nmPath,properties,"Set");
    msg<<nm<<QStringLiteral("WirelessEnabled")<<QVariant::fromValue(QDBusVariant(QVariant(enabled)));
    auto *w=new QDBusPendingCallWatcher(QDBusConnection::systemBus().asyncCall(msg,5000),this);
    connect(w,&QDBusPendingCallWatcher::finished,this,[this](QDBusPendingCallWatcher *w){
        if(w->isError())qWarning()<<"UNITYQT_INDICATOR_WIRELESS_ACTION_FAILED"<<w->error().message();
        w->deleteLater();refreshSystem();
    });
}
int IndicatorBackend::brightnessMin() const {
    if(m_brightnessSafeMin<0 || m_brightnessMax<=0)return -1;
    return qMax(m_brightnessSafeMin,qCeil(m_brightnessMax*.05));
}
void IndicatorBackend::brightnessChanged(int value){if(value!=m_brightness){m_brightness=value;qInfo()<<"UNITYQT_INDICATOR_BRIGHTNESS"<<value;emit changed();}}
void IndicatorBackend::brightnessMaxChanged(int value){if(value!=m_brightnessMax){m_brightnessMax=value;emit changed();}}
void IndicatorBackend::profileChanged(const QString &value){if(value!=m_profile){m_profile=value;qInfo()<<"UNITYQT_INDICATOR_POWER_PROFILE"<<value;emit changed();}}
void IndicatorBackend::profilesChanged(const QStringList &value){if(value!=m_profiles){m_profiles=value;emit changed();}}
void IndicatorBackend::powerCall(const QString &path,const QString &interface,const QString &method,const QVariantList &args,std::function<void(const QVariant &)> cb){
    auto msg=QDBusMessage::createMethodCall(pd,path,interface,method);msg.setArguments(args);
    auto *w=new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(msg,2000),this);
    connect(w,&QDBusPendingCallWatcher::finished,this,[w,cb,method](QDBusPendingCallWatcher *){
        const auto r=w->reply();w->deleteLater();
        if(r.type()==QDBusMessage::ReplyMessage){cb(r.arguments().isEmpty()?QVariant():r.arguments().first());}
        else qWarning()<<"UNITYQT_INDICATOR_POWER_METHOD_FAILED"<<method<<r.errorMessage();
    });
}
void IndicatorBackend::refreshPower(){
    powerCall(brightPath,brightIface,"brightness",{},[this](const QVariant &v){if(v.isValid())brightnessChanged(v.toInt());});
    powerCall(brightPath,brightIface,"brightnessMax",{},[this](const QVariant &v){if(v.isValid())brightnessMaxChanged(v.toInt());});
    powerCall(brightPath,brightIface,"knownSafeBrightnessMin",{},[this](const QVariant &v){if(v.isValid()&&m_brightnessSafeMin!=v.toInt()){m_brightnessSafeMin=v.toInt();emit changed();qInfo()<<"UNITYQT_INDICATOR_BRIGHTNESS_RANGE"<<brightnessMin()<<m_brightnessMax;}});
    powerCall(profilePath,profileIface,"currentProfile",{},[this](const QVariant &v){if(v.isValid())profileChanged(v.toString());});
    powerCall(profilePath,profileIface,"profileChoices",{},[this](const QVariant &v){if(v.isValid())profilesChanged(v.toStringList());});
}
void IndicatorBackend::setBrightness(int value){
    if(brightnessMin()<0 || value<brightnessMin() || value>m_brightnessMax)return;
    powerCall(brightPath,brightIface,"setBrightness",{value},[this](const QVariant &){refreshPower();});
}
void IndicatorBackend::setProfile(const QString &value){
    if(!m_profiles.contains(value) || value==m_profile)return;
    powerCall(profilePath,profileIface,"setProfile",{value},[this](const QVariant &){refreshPower();});
}
void IndicatorBackend::refreshBluetooth(){
    if(m_bluePending)return;
    m_bluePending=true;
    auto msg=QDBusMessage::createMethodCall(blue,"/","org.freedesktop.DBus.ObjectManager","GetManagedObjects");
    auto *w=new QDBusPendingCallWatcher(QDBusConnection::systemBus().asyncCall(msg,2000),this);
    connect(w,&QDBusPendingCallWatcher::finished,this,[this](QDBusPendingCallWatcher *w){
        const auto r=w->reply();w->deleteLater();m_bluePending=false;
        QStringList adapters;bool powered=false;
        QList<QPair<QString,QString>> connected;
        if(r.type()==QDBusMessage::ReplyMessage && r.arguments().size()==1 && r.arguments().first().userType()==qMetaTypeId<QDBusArgument>()){
            const auto a=r.arguments().first().value<QDBusArgument>();
            if(a.currentSignature()=="a{oa{sa{sv}}}"){
                a.beginMap();
                while(!a.atEnd()){
                    a.beginMapEntry();QDBusObjectPath path;a>>path;
                    a.beginMap();
                    while(!a.atEnd()){
                        a.beginMapEntry();QString iface;QVariantMap props;a>>iface>>props;a.endMapEntry();
                        if(iface==blueAdapter && props.contains("Powered")){
                            static const QRegularExpression valid("^/org/bluez/hci[0-9]+$");
                            if(valid.match(path.path()).hasMatch()){adapters<<path.path();powered=props.value("Powered").toBool();}
                        }else if(iface==blueDevice && props.value("Connected").toBool()){
                            const auto name=props.value("Alias").toString();
                            if(!name.isEmpty())connected.append({objectPath(props.value("Adapter")),name});
                        }
                    }
                    a.endMap();a.endMapEntry();
                }
                a.endMap();
            }
        }
        const QString next=adapters.size()==1?adapters.first():QString();
        QStringList names;
        if(!next.isEmpty())for(const auto &entry:connected)if(entry.first==next)names<<entry.second;
        names.sort(Qt::CaseInsensitive);
        if(next!=m_bluePath||powered!=m_bluePowered||names!=m_blueConnected){
            m_bluePath=next;m_bluePowered=powered;m_blueConnected=names;emit changed();
            qInfo()<<"UNITYQT_INDICATOR_BLUETOOTH"<<!m_bluePath.isEmpty()<<m_bluePowered;
            qInfo()<<"UNITYQT_INDICATOR_BLUETOOTH_CONNECTED"<<names.size();
        }
    });
}
void IndicatorBackend::setBluetooth(bool powered){
    if(m_bluePath.isEmpty())return;
    auto msg=QDBusMessage::createMethodCall(blue,m_bluePath,properties,"Set");
    msg<<blueAdapter<<QStringLiteral("Powered")<<QVariant::fromValue(QDBusVariant(QVariant(powered)));
    auto *w=new QDBusPendingCallWatcher(QDBusConnection::systemBus().asyncCall(msg,5000),this);
    connect(w,&QDBusPendingCallWatcher::finished,this,[this](QDBusPendingCallWatcher *w){
        if(w->isError())qWarning()<<"UNITYQT_INDICATOR_BLUETOOTH_ACTION_FAILED"<<w->error().message();
        w->deleteLater();refreshBluetooth();
    });
}
void IndicatorBackend::openSettings(const QString &module){
    static const QStringList allowed={"kcm_clock","kcm_networkmanagement","kcm_pulseaudio","kcm_powerdevilprofilesconfig","kcm_bluetooth","kcm_kscreen"};
    if(!allowed.contains(module))return;
    const auto exe=QStandardPaths::findExecutable("kcmshell6");
    if(exe.isEmpty())return;
    auto *job=new KIO::CommandLauncherJob(exe,{module});
    connect(job,&KJob::result,this,[module](KJob *j){
        if(j->error())qWarning()<<"UNITYQT_INDICATOR_SETTINGS_FAILED"<<module<<j->errorText();
        else qInfo()<<"UNITYQT_INDICATOR_SETTINGS_LAUNCHED"<<module;
    });
    job->start();
}
QVariantList IndicatorBackend::items() const {
    QVariantList result;
    // The descriptive text is the accessible name only; indicators have no hover tooltip.
    auto add=[&](const QString &id,const QString &icon,const QString &name){result.append(QVariantMap{{"id",id},{"icon",icon},{"accessibleName",name}});};
    if(m_network.contains("State")){
        const bool wifi=m_network.value("PrimaryConnectionType").toString()=="802-11-wireless";
        const bool connected=m_network.value("State").toInt()>=50;
        QString wirelessIcon="network-wireless";
        if(m_wifiStrength>=0)wirelessIcon=m_wifiStrength<25?"network-wireless-signal-weak":m_wifiStrength<50?"network-wireless-signal-ok":m_wifiStrength<75?"network-wireless-signal-good":"network-wireless-signal-excellent";
        add("network",connected?(wifi?wirelessIcon:"network-wired"):"network-offline",networkStatus(m_network)+(wifi&&m_wifiStrength>=0?tr(" — %1%").arg(m_wifiStrength):QString()));
    }
    if(!m_bluePath.isEmpty())add("bluetooth",m_bluePowered?"preferences-system-bluetooth":"bluetooth-disabled",m_bluePowered?tr("Bluetooth on"):tr("Bluetooth off"));
    if(m_battery.value("IsPresent").toBool() && m_battery.contains("Percentage")){
        const int pct=qBound(0,qRound(m_battery.value("Percentage").toDouble()),100);
        QString icon=m_battery.value("IconName").toString();if(icon.isEmpty()) icon="battery";
        add("battery",icon,batteryStatus(m_battery)+QString(" %1%").arg(pct));
    }else if(m_brightnessMax>0 || !m_profiles.isEmpty()) add("battery","preferences-system-power-management",tr("Power settings"));
    if(m_volume>=0){
        const QString icon=m_muted||m_volume==0?"audio-volume-muted":m_volume<34?"audio-volume-low":m_volume<67?"audio-volume-medium":"audio-volume-high";
        add("audio",icon,tr("Volume: %1%").arg(m_volume));
    }
    return result;
}
IndicatorMenu::IndicatorMenu(IndicatorBackend *backend,QWindow *panel):QObject(panel),m_backend(backend),m_panel(panel){}
IndicatorMenu::~IndicatorMenu(){delete m_menu.data();}
bool IndicatorMenu::openAt(const QString &id,int x){
    if(!m_backend || !m_panel->isVisible())return false;
    if(m_menu && m_menu->isVisible() && m_id==id){m_menu->close();return true;}
    if(m_menu){m_menu->close();m_menu->deleteLater();}
    auto *menu=new QMenu;m_menu=menu;m_id=id;
    menu->setScreen(m_panel->screen());menu->winId();menu->windowHandle()->setTransientParent(m_panel);
    auto info=[&](QString text){text.replace(u'&',QStringLiteral("&&"));auto *a=menu->addAction(text);a->setEnabled(false);};
    auto settings=[&](const QString &label,const QString &module){auto *a=menu->addAction(label);connect(a,&QAction::triggered,m_backend,[this,module]{m_backend->openSettings(module);});};
    if(id=="clock"){
        auto *action=new QWidgetAction(menu);auto *calendar=new QCalendarWidget;
        calendar->setSelectedDate(QDate::currentDate());calendar->setGridVisible(false);
        action->setDefaultWidget(calendar);menu->addAction(action);
        settings(tr("Date & Time Settings…"),"kcm_clock");
    }else if(id=="audio" && m_backend->volume()>=0){
        info(tr("Playback"));
        auto *mute=menu->addAction(tr("Mute"));mute->setCheckable(true);mute->setChecked(m_backend->muted());
        connect(mute,&QAction::triggered,m_backend,&IndicatorBackend::setMuted);
        auto *a=new QWidgetAction(menu);auto *slider=new QSlider(Qt::Horizontal);
        slider->setRange(0,100);slider->setValue(qMin(100,m_backend->volume()));slider->setTracking(false);slider->setMinimumWidth(180);
        slider->setAccessibleName(tr("Playback volume"));a->setDefaultWidget(slider);menu->addAction(a);
        connect(slider,&QSlider::valueChanged,m_backend,&IndicatorBackend::setVolume);
        connect(m_backend,&IndicatorBackend::changed,slider,[this,slider]{
            if(!slider->isSliderDown() && m_backend->volume()>=0){QSignalBlocker b(slider);slider->setValue(qMin(100,m_backend->volume()));}
        });
        connect(m_backend,&IndicatorBackend::changed,mute,[this,mute]{
            QSignalBlocker block(mute);mute->setChecked(m_backend->muted());
        });
        menu->addSeparator();
        info(tr("Microphone"));
        auto *inputMute=menu->addAction(tr("Mute microphone"));
        inputMute->setCheckable(true);
        auto *inputAction=new QWidgetAction(menu);auto *inputSlider=new QSlider(Qt::Horizontal);
        inputSlider->setRange(0,100);inputSlider->setTracking(false);inputSlider->setMinimumWidth(180);
        inputSlider->setAccessibleName(tr("Microphone volume"));
        inputAction->setDefaultWidget(inputSlider);menu->addAction(inputAction);
        auto syncInput=[this,inputMute,inputSlider]{
            const bool available=m_backend->inputVolume()>=0;
            QSignalBlocker muteBlock(inputMute),sliderBlock(inputSlider);
            inputMute->setEnabled(available);inputMute->setChecked(available && m_backend->inputMuted());
            inputSlider->setEnabled(available);
            if(available && !inputSlider->isSliderDown())inputSlider->setValue(qMin(100,m_backend->inputVolume()));
        };
        syncInput();
        connect(m_backend,&IndicatorBackend::changed,inputSlider,syncInput);
        connect(inputMute,&QAction::triggered,m_backend,&IndicatorBackend::setInputMuted);
        connect(inputSlider,&QSlider::valueChanged,m_backend,&IndicatorBackend::setInputVolume);
        m_backend->refreshVolume();m_backend->refreshInput();
        settings(tr("Sound Settings…"),"kcm_pulseaudio");
    }else if(id=="network" && m_backend->network().contains("State")){
        const auto n=m_backend->network();info(networkStatus(n));
        if(!m_backend->connectionName().isEmpty())info(m_backend->connectionName());
        if(m_backend->wifiStrength()>=0)info(tr("Wi-Fi signal: %1%").arg(m_backend->wifiStrength()));
        if(n.contains("WirelessEnabled")){
            auto *wifi=menu->addAction(tr("Wi-Fi"));wifi->setCheckable(true);
            wifi->setChecked(n.value("WirelessEnabled").toBool());wifi->setEnabled(n.value("WirelessHardwareEnabled").toBool());
            connect(wifi,&QAction::triggered,m_backend,&IndicatorBackend::setWireless);
        }
        settings(tr("Network Settings…"),"kcm_networkmanagement");
    }else if(id=="bluetooth" && m_backend->bluetoothAvailable()){
        auto *a=menu->addAction(tr("Bluetooth"));a->setCheckable(true);a->setChecked(m_backend->bluetoothPowered());
        connect(a,&QAction::triggered,m_backend,&IndicatorBackend::setBluetooth);
        if(!m_backend->connectedBluetooth().isEmpty()){
            info(tr("Connected devices"));
            for(const auto &name:m_backend->connectedBluetooth())info(name);
        }
        settings(tr("Bluetooth Settings…"),"kcm_bluetooth");
    }else if(id=="battery"){
        const auto b=m_backend->battery();
        if(b.value("IsPresent").toBool()) info(tr("%1 — %2%").arg(batteryStatus(b)).arg(qBound(0,qRound(b.value("Percentage").toDouble()),100)));
        const auto estimate=batteryEstimate(b);
        if(!estimate.isEmpty())info(estimate);
        const int lower=m_backend->brightnessMin(),upper=m_backend->brightnessMax();
        if(lower>=0 && upper>lower && m_backend->brightness()>=0){
            info(tr("Screen brightness"));
            auto *widget=new QWidgetAction(menu);auto *slider=new QSlider(Qt::Horizontal);
            slider->setRange(lower,upper);slider->setValue(qBound(lower,m_backend->brightness(),upper));
            slider->setTracking(false);slider->setMinimumWidth(180);slider->setAccessibleName(tr("Screen brightness"));
            widget->setDefaultWidget(slider);menu->addAction(widget);
            connect(slider,&QSlider::valueChanged,m_backend,&IndicatorBackend::setBrightness);
            connect(m_backend,&IndicatorBackend::changed,slider,[this,slider]{
                if(!slider->isSliderDown() && m_backend->brightness()>=0){QSignalBlocker b(slider);slider->setValue(m_backend->brightness());}
            });
        }
        if(!m_backend->profiles().isEmpty()){
            menu->addSeparator();auto *group=new QActionGroup(menu);group->setExclusive(true);
            for(const auto &profile:m_backend->profiles()){
                const QString label=profile=="power-saver"?tr("Power Saver"):profile=="balanced"?tr("Balanced"):profile=="performance"?tr("Performance"):profile;
                auto *a=menu->addAction(label);a->setCheckable(true);group->addAction(a);a->setChecked(profile==m_backend->profile());
                connect(a,&QAction::triggered,m_backend,[this,profile]{m_backend->setProfile(profile);});
            }
        }
        settings(tr("Power Settings…"),"kcm_powerdevilprofilesconfig");
        settings(tr("Display Settings…"),"kcm_kscreen");
    }else{delete menu;return false;}
    menu->popup(m_panel->mapToGlobal(QPoint(x,m_panel->height())));
    qInfo()<<"UNITYQT_NATIVE_INDICATOR_MENU"<<id;
    return menu->isVisible();
}
