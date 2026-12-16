#include "indicator-backend.h"
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusVariant>
#include <QDBusArgument>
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
#include <QtMath>

namespace {
const QString nm="org.freedesktop.NetworkManager", nmPath="/org/freedesktop/NetworkManager";
const QString up="org.freedesktop.UPower", upPath="/org/freedesktop/UPower/devices/DisplayDevice", device="org.freedesktop.UPower.Device";
const QString properties="org.freedesktop.DBus.Properties";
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
}
void IndicatorBackend::propertiesChanged(const QString &iface,const QVariantMap &,const QStringList &){
    if(iface==nm) fetchProperties(nm,nmPath,nm,false);
    if(iface==device) fetchProperties(up,upPath,device,true);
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
    connect(p,&QProcess::finished,this,[this,p](int code,QProcess::ExitStatus){
        if(code!=0) qWarning()<<"UNITYQT_INDICATOR_AUDIO_ACTION_FAILED"<<code;
        p->deleteLater();m_volumeDebounce.start();
    });
    connect(p,&QProcess::errorOccurred,this,[p](QProcess::ProcessError){p->deleteLater();});
    p->start(m_wpctl,args);
    QTimer::singleShot(1500,p,[p]{if(p->state()!=QProcess::NotRunning)p->kill();});
}
void IndicatorBackend::setVolume(int value){if(value>=0&&value<=100)audioCommand({"set-volume","@DEFAULT_AUDIO_SINK@",QString::number(value)+"%"});}
void IndicatorBackend::setMuted(bool muted){audioCommand({"set-mute","@DEFAULT_AUDIO_SINK@",muted?"1":"0"});}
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
QVariantList IndicatorBackend::items() const {
    QVariantList result;
    auto add=[&](const QString &id,const QString &icon,const QString &tip){result.append(QVariantMap{{"id",id},{"icon",icon},{"tip",tip}});};
    if(m_network.contains("State")){
        const bool wifi=m_network.value("PrimaryConnectionType").toString()=="802-11-wireless";
        const bool connected=m_network.value("State").toInt()>=50;
        add("network",connected?(wifi?"network-wireless-signal-good":"network-wired"):"network-offline",networkStatus(m_network));
    }
    if(m_battery.value("IsPresent").toBool() && m_battery.contains("Percentage")){
        const int pct=qBound(0,qRound(m_battery.value("Percentage").toDouble()),100);
        QString icon=m_battery.value("IconName").toString();if(icon.isEmpty()) icon="battery";
        add("battery",icon,batteryStatus(m_battery)+QString(" %1%").arg(pct));
    }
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
    auto info=[&](const QString &text){auto *a=menu->addAction(text);a->setEnabled(false);};
    if(id=="clock"){
        auto *action=new QWidgetAction(menu);auto *calendar=new QCalendarWidget;
        calendar->setSelectedDate(QDate::currentDate());calendar->setGridVisible(false);
        action->setDefaultWidget(calendar);menu->addAction(action);
    }else if(id=="audio" && m_backend->volume()>=0){
        auto *mute=menu->addAction(tr("Mute"));mute->setCheckable(true);mute->setChecked(m_backend->muted());
        connect(mute,&QAction::triggered,m_backend,&IndicatorBackend::setMuted);
        auto *a=new QWidgetAction(menu);auto *slider=new QSlider(Qt::Horizontal);
        slider->setRange(0,100);slider->setValue(qMin(100,m_backend->volume()));slider->setTracking(false);slider->setMinimumWidth(180);
        slider->setAccessibleName(tr("Playback volume"));a->setDefaultWidget(slider);menu->addAction(a);
        connect(slider,&QSlider::valueChanged,m_backend,&IndicatorBackend::setVolume);
        connect(m_backend,&IndicatorBackend::changed,slider,[this,slider]{
            if(!slider->isSliderDown() && m_backend->volume()>=0){QSignalBlocker b(slider);slider->setValue(qMin(100,m_backend->volume()));}
        });
        m_backend->refreshVolume();
    }else if(id=="network" && m_backend->network().contains("State")){
        const auto n=m_backend->network();info(networkStatus(n));
        if(n.contains("WirelessEnabled")){
            auto *wifi=menu->addAction(tr("Wi-Fi"));wifi->setCheckable(true);
            wifi->setChecked(n.value("WirelessEnabled").toBool());wifi->setEnabled(n.value("WirelessHardwareEnabled").toBool());
            connect(wifi,&QAction::triggered,m_backend,&IndicatorBackend::setWireless);
        }
    }else if(id=="battery" && m_backend->battery().value("IsPresent").toBool()){
        const auto b=m_backend->battery();
        info(tr("%1 — %2%").arg(batteryStatus(b)).arg(qBound(0,qRound(b.value("Percentage").toDouble()),100)));
    }else{delete menu;return false;}
    menu->popup(m_panel->mapToGlobal(QPoint(x,m_panel->height())));
    qInfo()<<"UNITYQT_NATIVE_INDICATOR_MENU"<<id;
    return menu->isVisible();
}
