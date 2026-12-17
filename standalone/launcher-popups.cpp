#include "launcher-popups.h"
#include "application-catalog.h"
#include "application-actions.h"
#include <QMetaProperty>
#include <QDBusArgument>
#include <QDBusMessage>
#include <QDBusObjectPath>
#include <QDBusPendingCallWatcher>
#include <QDBusVariant>
#include <QDebug>
#include <QLoggingCategory>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QWindow>

namespace {
Q_LOGGING_CATEGORY(lcPopups,"unityqt.popups",QtWarningMsg)
const QString entryInterface=QStringLiteral("com.canonical.Unity.LauncherEntry");
const QString menuInterface=QStringLiteral("com.canonical.dbusmenu");
// QuicklistMenuItem::QUIT_ACTION_PROPERTY
const QString quitProperty=QStringLiteral("unity-quit-action");

QVariantMap decodeNode(const QDBusArgument &arg,int depth,int &budget,bool keepChildren)
{
    if (depth>8 || --budget<0 || arg.currentSignature()!=QStringLiteral("(ia{sv}av)")) return {};
    int id=0;
    QVariantMap props;
    QVariantList children;
    arg.beginStructure();
    arg>>id>>props;
    arg.beginArray();
    while (!arg.atEnd()) {
        QDBusVariant v;
        arg>>v;
        const QVariant value=v.variant();
        if (value.userType()!=qMetaTypeId<QDBusArgument>()) return {};
        const auto child=decodeNode(value.value<QDBusArgument>(),depth+1,budget,false);
        if (child.isEmpty()) return {};
        if (keepChildren) children.append(child);
    }
    arg.endArray();
    arg.endStructure();
    QVariantMap row{{"id",id},{"label",props.value("label").toString()},
        {"visible",props.value("visible",true).toBool()},
        {"enabled",props.value("enabled",true).toBool()},
        {"type",props.value("type").toString()},
        {"toggleType",props.value("toggle-type").toString()},
        {"toggleState",props.value("toggle-state",-1).toInt()},
        {"quit",props.value(quitProperty,false).toBool()}};
    if (keepChildren) row.insert("children",children);
    return row;
}
}

// --- LauncherEntryModel ---------------------------------------------------

LauncherEntryModel::LauncherEntryModel(const QDBusConnection &bus,QObject *parent)
    : QObject(parent),m_bus(bus)
{
    // LauncherEntryRemoteModel: every Update signal on the interface, any
    // sender or path; entries die with their sender's unique name.
    if (!m_bus.connect(QString(),QString(),entryInterface,QStringLiteral("Update"),
                       this,SLOT(entryUpdate(QDBusMessage))))
        qWarning()<<"UNITYQT_LAUNCHER_ENTRY_SUBSCRIBE_FAILED";
    m_bus.connect(QStringLiteral("org.freedesktop.DBus"),QStringLiteral("/org/freedesktop/DBus"),
                  QStringLiteral("org.freedesktop.DBus"),QStringLiteral("NameOwnerChanged"),
                  this,SLOT(nameOwnerChanged(QString,QString,QString)));
}

QString LauncherEntryModel::desktopIdFromUri(const QString &uri)
{
    static const QString prefix=QStringLiteral("application://");
    if (!uri.startsWith(prefix)) return {};
    const QString id=uri.mid(prefix.size());
    return id.contains(u'/') ? QString() : id;
}

QVariantList LauncherEntryModel::decodeLayout(const QVariant &layout)
{
    if (layout.userType()!=qMetaTypeId<QDBusArgument>()) return {};
    int budget=4096;
    const auto root=decodeNode(layout.value<QDBusArgument>(),0,budget,true);
    return root.value("children").toList();
}

QVariantList LauncherEntryModel::quicklist(const QString &desktopId) const
{
    const auto it=m_entries.constFind(desktopId);
    return it==m_entries.cend() ? QVariantList() : it->rows;
}

QVariantMap LauncherEntryModel::properties(const QString &desktopId) const
{
    const auto it=m_entries.constFind(desktopId);
    return it==m_entries.cend() ? QVariantMap() : it->properties;
}

void LauncherEntryModel::subscribe(const Entry &entry,bool on)
{
    if (!entry.service.startsWith(u':') || !entry.menuPath.startsWith(u'/')) return;
    for (const auto &name:{QStringLiteral("LayoutUpdated"),QStringLiteral("ItemsPropertiesUpdated")}) {
        if (on) m_bus.connect(entry.service,entry.menuPath,menuInterface,name,this,SLOT(menuSignal(QDBusMessage)));
        else m_bus.disconnect(entry.service,entry.menuPath,menuInterface,name,this,SLOT(menuSignal(QDBusMessage)));
    }
}

void LauncherEntryModel::setMenu(const QString &desktopId,Entry &entry,const QString &path)
{
    // LauncherEntryRemote::SetQuicklistPath: same path is a no-op.
    if (entry.menuPath==path) return;
    subscribe(entry,false);
    entry.menuPath=path;
    entry.rows.clear();
    entry.generation=++m_generation;
    entry.pending=false;
    subscribe(entry,true);
    if (!path.isEmpty()) fetch(desktopId);
}

void LauncherEntryModel::entryUpdate(const QDBusMessage &message)
{
    const auto args=message.arguments();
    if (message.signature()!=QStringLiteral("sa{sv}") || args.size()!=2) {
        qWarning()<<"UNITYQT_LAUNCHER_ENTRY_BAD_SIGNATURE"<<message.signature();
        return;
    }
    const QString sender=message.service();
    const QString desktopId=desktopIdFromUri(args.at(0).toString());
    if (!sender.startsWith(u':') || desktopId.isEmpty()) return;
    const QVariantMap props=qdbus_cast<QVariantMap>(args.at(1).value<QDBusArgument>());
    Entry &entry=m_entries[desktopId];
    // SetDBusName first: a new exporter invalidates the previous quicklist.
    if (entry.service!=sender) {
        subscribe(entry,false);
        entry.service=sender;
        entry.menuPath.clear();
        entry.rows.clear();
        entry.generation=++m_generation;
    }
    for (auto it=props.cbegin();it!=props.cend();++it) {
        if (it.key()==QStringLiteral("quicklist")) continue;
        entry.properties.insert(it.key(),it.value());
    }
    if (props.contains(QStringLiteral("quicklist"))) {
        const QVariant v=props.value(QStringLiteral("quicklist"));
        QString path=v.userType()==qMetaTypeId<QDBusObjectPath>() ? v.value<QDBusObjectPath>().path() : v.toString();
        if (!path.isEmpty() && !path.startsWith(u'/')) path.clear();
        setMenu(desktopId,entry,path);
    }
    qInfo()<<"UNITYQT_LAUNCHER_ENTRY_UPDATE"<<desktopId<<sender<<entry.menuPath;
    emit changed(desktopId);
}

void LauncherEntryModel::removeEntry(const QString &desktopId)
{
    auto it=m_entries.find(desktopId);
    if (it==m_entries.end()) return;
    subscribe(*it,false);
    m_entries.erase(it);
    qInfo()<<"UNITYQT_LAUNCHER_ENTRY_REMOVED"<<desktopId;
    emit changed(desktopId);
}

void LauncherEntryModel::nameOwnerChanged(const QString &name,const QString &,const QString &newOwner)
{
    if (!newOwner.isEmpty()) return;
    QStringList gone;
    for (auto it=m_entries.cbegin();it!=m_entries.cend();++it)
        if (it->service==name) gone.append(it.key());
    for (const auto &id:gone) removeEntry(id);
}

void LauncherEntryModel::menuSignal(const QDBusMessage &message)
{
    for (auto it=m_entries.begin();it!=m_entries.end();++it)
        if (it->service==message.service() && it->menuPath==message.path()) fetch(it.key());
}

void LauncherEntryModel::fetch(const QString &desktopId)
{
    auto it=m_entries.find(desktopId);
    if (it==m_entries.end() || !it->service.startsWith(u':') || !it->menuPath.startsWith(u'/')) return;
    if (it->pending) {it->dirty=true;return;}
    it->pending=true;it->dirty=false;
    auto msg=QDBusMessage::createMethodCall(it->service,it->menuPath,menuInterface,QStringLiteral("GetLayout"));
    msg<<0<<-1<<QStringList{};
    const int generation=it->generation;
    auto *watcher=new QDBusPendingCallWatcher(m_bus.asyncCall(msg,1500),this);
    connect(watcher,&QDBusPendingCallWatcher::finished,this,[this,desktopId,generation](QDBusPendingCallWatcher *w){
        const auto reply=w->reply();
        w->deleteLater();
        auto it=m_entries.find(desktopId);
        if (it==m_entries.end() || it->generation!=generation) return;
        it->pending=false;
        if (reply.type()==QDBusMessage::ReplyMessage && reply.arguments().size()==2) {
            const auto rows=decodeLayout(reply.arguments().at(1));
            if (rows!=it->rows) {
                it->rows=rows;
                qInfo()<<"UNITYQT_LAUNCHER_ENTRY_QUICKLIST"<<desktopId<<rows.size();
                emit changed(desktopId);
            }
        } else qWarning()<<"UNITYQT_LAUNCHER_ENTRY_LAYOUT_ERROR"<<desktopId<<reply.errorMessage();
        if (it->dirty) fetch(desktopId);
    });
}

void LauncherEntryModel::aboutToShow(const QString &desktopId)
{
    const auto it=m_entries.constFind(desktopId);
    if (it==m_entries.cend() || !it->service.startsWith(u':') || !it->menuPath.startsWith(u'/')) return;
    auto msg=QDBusMessage::createMethodCall(it->service,it->menuPath,menuInterface,QStringLiteral("AboutToShow"));
    msg<<0;
    auto *watcher=new QDBusPendingCallWatcher(m_bus.asyncCall(msg,1500),this);
    connect(watcher,&QDBusPendingCallWatcher::finished,this,[this,desktopId](QDBusPendingCallWatcher *w){
        const auto reply=w->reply();
        w->deleteLater();
        if (reply.type()==QDBusMessage::ReplyMessage && !reply.arguments().isEmpty() && reply.arguments().at(0).toBool())
            fetch(desktopId);
    });
}

bool LauncherEntryModel::activate(const QString &desktopId,int itemId)
{
    const auto it=m_entries.constFind(desktopId);
    if (it==m_entries.cend() || !it->service.startsWith(u':') || !it->menuPath.startsWith(u'/')) return false;
    bool known=false;
    for (const auto &v:it->rows) {
        const auto row=v.toMap();
        if (row.value("id").toInt()==itemId && row.value("visible").toBool() && row.value("enabled").toBool()
            && row.value("type").toString()!=QStringLiteral("separator")) known=true;
    }
    if (!known) return false;
    auto msg=QDBusMessage::createMethodCall(it->service,it->menuPath,menuInterface,QStringLiteral("Event"));
    msg<<itemId<<QStringLiteral("clicked")<<QVariant::fromValue(QDBusVariant(0))<<uint(0);
    const bool sent=m_bus.send(msg);
    qInfo()<<"UNITYQT_LAUNCHER_ENTRY_EVENT"<<desktopId<<itemId<<sent;
    return sent;
}

// --- quicklist contents ----------------------------------------------------

QList<UnityPopup::Item> buildTrashQuicklist(bool empty,bool emptying)
{
    UnityPopup::Item item;
    item.key=QStringLiteral("empty-trash");
    item.text=QStringLiteral("Empty Trash\u2026");
    item.enabled=!empty && !emptying;
    return {item};
}

QList<UnityPopup::Item> buildQuicklist(const QuicklistInput &input)
{
    using UnityPopup::Item;
    QList<QList<Item>> groups;
    QList<Item> actions;
    QString quitKey;
    for (const auto &v:input.remoteRows) {
        const auto row=v.toMap();
        if (!row.value("visible").toBool()) continue;
        const QString type=row.value("type").toString();
        Item item;
        item.key=QStringLiteral("remote:")+QString::number(row.value("id").toInt());
        if (type==QStringLiteral("separator")) {
            item.kind=Item::Separator;
            item.key.clear();
            actions.append(item);
            continue;
        }
        const QString label=row.value("label").toString();
        if (type.isEmpty() && (row.value("quit").toBool() || label==QStringLiteral("Quit") ||
                               label==QStringLiteral("Exit") || label==QStringLiteral("Close"))) {
            // GetMenus: the exporter's own quit item replaces the shell Quit.
            if (quitKey.isEmpty()) quitKey=item.key;
            continue;
        }
        const QString toggle=row.value("toggleType").toString();
        item.kind=toggle==QStringLiteral("checkmark") ? Item::Check : toggle==QStringLiteral("radio") ? Item::Radio : Item::Label;
        item.text=label;
        item.enabled=row.value("enabled").toBool();
        item.active=row.value("toggleState").toInt()==1;
        actions.append(item);
    }
    for (const auto &v:input.desktopActions) {
        const auto row=v.toMap();
        Item item;
        item.key=QStringLiteral("action:")+row.value("name").toString();
        item.text=row.value("text").toString();
        if (!item.text.isEmpty()) actions.append(item);
    }
    if (input.newInstance) {
        // Plasma ContextMenu startNewInstanceItem (CanLaunchNewInstance).
        Item item;
        item.key=QStringLiteral("new-instance");
        item.text=QStringLiteral("Open New Window");
        actions.append(item);
    }
    // Separators only where required: none leading, trailing or repeated.
    QList<Item> compact;
    for (const auto &item:actions) {
        if (item.kind==Item::Separator && (compact.isEmpty() || compact.last().kind==Item::Separator)) continue;
        compact.append(item);
    }
    while (!compact.isEmpty() && compact.last().kind==Item::Separator) compact.removeLast();
    if (!compact.isEmpty()) groups.append(compact);

    // Plasma loadDynamicLaunchActions: places for file managers, otherwise
    // recent documents. Unity has no section headings; the heading is a
    // disabled row so the group stays identifiable without new artwork.
    auto heading=[](const QString &key,const QString &text){
        Item item; item.key=key; item.text=text; item.enabled=false; item.accel=false; return item;
    };
    auto plain=[](const QString &key,const QString &text){
        Item item; item.key=key; item.text=text; item.accel=false;
        item.maxWidth=UnityPopup::MaximumWindowLabelWidth; return item;
    };
    QList<Item> documents;
    if (!input.places.isEmpty()) {
        documents.append(heading(QStringLiteral("heading:places"),QStringLiteral("Places")));
        for (int i=0;i<input.places.size();++i) {
            const auto row=input.places[i].toMap();
            if (row.value("groupStart").toBool()) {Item sep;sep.kind=Item::Separator;documents.append(sep);}
            documents.append(plain(QStringLiteral("place:")+QString::number(i),row.value("title").toString()));
        }
        if (input.morePlaces>0)
            documents.append(plain(QStringLiteral("places:more"),input.morePlaces==1 ? QStringLiteral("1 more Place…")
                                   : QStringLiteral("%1 more Places…").arg(input.morePlaces)));
    } else if (!input.recents.isEmpty()) {
        documents.append(heading(QStringLiteral("heading:recent"),input.recentTitle));
        for (int i=0;i<input.recents.size();++i)
            documents.append(plain(QStringLiteral("recent:")+QString::number(i),input.recents[i].toMap().value("title").toString()));
        Item sep; sep.kind=Item::Separator; documents.append(sep);
        documents.append(plain(QStringLiteral("recent:forget"),input.forgetTitle));
    }
    if (!documents.isEmpty()) groups.append(documents);

    // Plasma media controls (Mpris2Model::playerForLauncherUrl), shown only
    // for at most one window, and Mute for an application with audio streams.
    QList<Item> media;
    const auto &m=input.media;
    if (!m.isEmpty() && m.value("canControl").toBool() && input.windows.size()<=1) {
        const bool playing=m.value("playing").toBool();
        Item previous=plain(QStringLiteral("media:previous"),QStringLiteral("Previous Track"));
        previous.enabled=m.value("canGoPrevious").toBool();
        const bool pause=playing && m.value("canPause").toBool();
        Item play=plain(QStringLiteral("media:playpause"),pause ? QStringLiteral("Pause") : QStringLiteral("Play"));
        play.enabled=playing ? m.value("canPause").toBool() : m.value("canPlay").toBool();
        Item next=plain(QStringLiteral("media:next"),QStringLiteral("Next Track"));
        next.enabled=m.value("canGoNext").toBool();
        Item stop=plain(QStringLiteral("media:stop"),QStringLiteral("Stop"));
        stop.enabled=m.value("canStop").toBool();
        media<<previous<<play<<next<<stop;
        // "If we don't have a window associated with the player but we can
        // raise it": only a launcher item, which never offers a new instance.
        if (!input.running && !input.newInstance && m.value("canRaise").toBool())
            media.append(plain(QStringLiteral("media:raise"),QStringLiteral("Restore")));
    }
    if (input.audio>=0) {
        Item mute=plain(QStringLiteral("audio:mute"),QStringLiteral("Mute"));
        mute.kind=Item::Check;
        mute.active=input.audio==1;
        media.append(mute);
    }
    if (!media.isEmpty()) groups.append(media);

    Item identity;
    identity.key=QStringLiteral("app");
    identity.text=input.name;
    identity.bold=true;
    identity.accel=false;
    if (!identity.text.isEmpty()) groups.append({identity});

    // WindowedLauncherIcon::GetWindowsMenuItems: only for two or more windows;
    // the active window carries a checked radio marker.
    QList<Item> windows;
    if (input.windows.size()>=2) {
        for (const auto &v:input.windows) {
            const auto row=v.toMap();
            const QString caption=row.value("caption").toString();
            if (caption.isEmpty()) continue;
            Item item;
            item.key=QStringLiteral("window:")+QString::number(row.value("key").toInt());
            item.text=caption;
            item.accel=false;
            item.maxWidth=UnityPopup::MaximumWindowLabelWidth;
            if (row.value("active").toBool()) {item.kind=Item::Radio;item.active=true;}
            windows.append(item);
        }
    }
    if (!windows.isEmpty()) groups.append(windows);

    QList<Item> shell;
    if (!input.desktopId.isEmpty()) {
        Item pin;
        pin.key=QStringLiteral("pin");
        pin.text=input.pinned ? QStringLiteral("Unlock from Launcher") : QStringLiteral("Lock to Launcher");
        shell.append(pin);
    }
    if (input.running) {
        Item quit;
        quit.key=quitKey.isEmpty() ? QStringLiteral("quit") : quitKey;
        quit.text=QStringLiteral("Quit");
        shell.append(quit);
    } else if (!input.media.isEmpty() && input.media.value("canControl").toBool() && input.media.value("canQuit").toBool()) {
        // Plasma: a player without a window that can quit gets Quit; it takes
        // the place of the shell Quit, so there is never more than one.
        Item quit;
        quit.key=QStringLiteral("media:quit");
        quit.text=QStringLiteral("Quit");
        shell.append(quit);
    }
    if (!shell.isEmpty()) groups.append(shell);

    QList<Item> result;
    for (const auto &group:groups) {
        if (!result.isEmpty()) {Item sep;sep.kind=Item::Separator;result.append(sep);}
        result.append(group);
    }
    return result;
}

// --- LauncherPopupHost -----------------------------------------------------

LauncherPopupHost::LauncherPopupHost(QWindow *launcher,ApplicationCatalog *catalog,LauncherEntryModel *entries)
    : QObject(launcher),m_launcher(launcher),m_catalog(catalog),m_entries(entries)
{
    m_tooltip=new UnityPopup::Tooltip(launcher);
    // Connect to the sound server once, so streams are known before the first
    // quicklist opens; afterwards PulseAudio events only, no polling.
    ApplicationActions::audioAvailable();
    // Likewise load the activity manager's state once; an open quicklist
    // re-reads its recent documents when the current activity changes.
    if (QObject *activities=ApplicationActions::activityTracker()) {
        const QMetaMethod reload=metaObject()->method(metaObject()->indexOfMethod("reloadApplicationActions()"));
        const QMetaObject *meta=activities->metaObject();
        for (int i=meta->methodOffset();i<meta->methodCount();++i) {
            const QMetaMethod signal=meta->method(i);
            if (signal.methodType()==QMetaMethod::Signal
                && (signal.name()=="currentActivityChanged" || signal.name()=="serviceStatusChanged"))
                connect(activities,signal,this,reload);
        }
    }
    m_quicklist=new UnityPopup::Quicklist(launcher);
    // TooltipManager TOOLTIPS_SHOW_TIMEOUT_LENGTH.
    m_hoverTimer.setSingleShot(true);
    m_hoverTimer.setInterval(500);
    connect(&m_hoverTimer,&QTimer::timeout,this,[this]{m_skipTimeout=true;showTooltip();});
    connect(m_quicklist,&UnityPopup::Quicklist::activated,this,&LauncherPopupHost::activated);
    connect(m_quicklist,&UnityPopup::Quicklist::dismissed,this,[this]{
        qInfo()<<"UNITYQT_QUICKLIST_DISMISSED"<<m_identity;
        emit stateChanged();
    });
    if (m_entries) connect(m_entries,&LauncherEntryModel::changed,this,[this](const QString &desktopId){
        if (quicklistVisible() && desktopId==m_app.value("desktopId").toString()) {
            m_quicklist->updateItems(currentItems());
            qInfo().noquote()<<"UNITYQT_QUICKLIST_UPDATE"<<QJsonDocument(QJsonObject::fromVariantMap(evidence())).toJson(QJsonDocument::Compact);
        }
    });
}

LauncherPopupHost::~LauncherPopupHost()
{
    delete m_tooltip;
    delete m_quicklist;
}

bool LauncherPopupHost::tooltipVisible() const { return m_tooltip && m_tooltip->isVisible(); }
bool LauncherPopupHost::quicklistVisible() const { return m_quicklist && m_quicklist->isVisible(); }

void LauncherPopupHost::showTooltip()
{
    // LauncherIcon::ShowTooltip: never while a quicklist is open.
    if (m_tipId.isEmpty() || m_tipText.isEmpty() || quicklistVisible()) return;
    if (m_tooltip->showText(m_tipText,m_tipAnchor)) {
        const auto l=m_tooltip->layout();
        qInfo().noquote()<<"UNITYQT_LAUNCHER_TOOLTIP"<<QJsonDocument(QJsonObject{
            {"id",m_tipId},{"text",m_tipText},{"anchorX",m_tipAnchor.x()},{"anchorY",m_tipAnchor.y()},
            {"x",l.position.x()},{"y",l.position.y()},{"w",l.size.width()},{"h",l.size.height()}}).toJson(QJsonDocument::Compact);
        emit stateChanged();
    }
}

void LauncherPopupHost::hideTooltip()
{
    if (m_tooltip->isVisible()) {m_tooltip->hide();emit stateChanged();}
}

void LauncherPopupHost::resetTooltips()
{
    m_hoverTimer.stop();
    hideTooltip();
    m_tipId.clear();
    m_skipTimeout=false;
}

void LauncherPopupHost::hoverIcon(const QString &id,const QString &text,int anchorX,int anchorY,bool suppressed)
{
    const QPoint anchor(anchorX,anchorY);
    qCDebug(lcPopups)<<"hover"<<id<<anchor<<suppressed;
    if (id==m_tipId) {
        // Same icon: follow launcher scrolling or a changed name.
        if (!id.isEmpty() && (anchor!=m_tipAnchor || text!=m_tipText)) {
            m_tipAnchor=anchor;m_tipText=text;
            if (m_tooltip->isVisible()) showTooltip();
        }
        return;
    }
    m_hoverTimer.stop();
    hideTooltip();
    m_tipId=id;m_tipText=text;m_tipAnchor=anchor;
    if (id.isEmpty()) return;
    // An active Dash (HOME) icon has no tooltip.
    if (suppressed) {resetTooltips();return;}
    if (!m_skipTimeout) m_hoverTimer.start();
    else showTooltip();
}

void LauncherPopupHost::launcherHovered(bool hovered)
{
    qCDebug(lcPopups)<<"launcher hovered"<<hovered;
    if (!hovered) resetTooltips();
}

void LauncherPopupHost::iconClicked()
{
    resetTooltips();
}

QList<UnityPopup::Item> LauncherPopupHost::currentItems() const
{
    if (m_app.value("kind").toString()==QStringLiteral("trash"))
        return buildTrashQuicklist(m_app.value("empty").toBool(),m_app.value("emptying").toBool());
    QuicklistInput input;
    input.name=m_app.value("name").toString();
    input.desktopId=m_app.value("desktopId").toString();
    input.pinned=m_app.value("pinned").toBool();
    input.running=m_app.value("running").toBool();
    input.windows=m_app.value("windows").toList();
    if (!input.desktopId.isEmpty()) {
        if (m_entries) input.remoteRows=m_entries->quicklist(input.desktopId);
        if (m_catalog) input.desktopActions=m_catalog->desktopActions(input.desktopId);
    }
    input.newInstance=m_newInstance;
    input.places=m_placeRows;
    input.morePlaces=m_morePlaces;
    for (const auto &recent:m_recents) input.recents.append(QVariantMap{{"title",recent.first.isLocalFile() && !recent.first.fileName().isEmpty()
        ? recent.first.fileName() : recent.first.toDisplayString()}});
    input.recentTitle=m_recentTitle;
    input.forgetTitle=m_forgetTitle;
    if (m_player) {
        static const char *names[]={"canControl","canGoPrevious","canGoNext","canPlay","canPause","canStop","canQuit","canRaise"};
        for (const char *name:names) input.media.insert(QString::fromLatin1(name),m_player->property(name).toBool());
        // Mpris::PlaybackStatus::Playing
        input.media.insert("playing",m_player->property("playbackStatus").toInt()==2);
    }
    int streams=0,muted=0;
    for (const auto &stream:m_streams) if (stream) {++streams; if (stream->property("muted").toBool()) ++muted;}
    if (streams) input.audio=muted==streams ? 1 : 0;
    return buildQuicklist(input);
}

bool LauncherPopupHost::openQuicklist(const QString &identity,const QVariantMap &app,int anchorX,int anchorY)
{
    if (!m_launcher || identity.isEmpty()) return false;
    resetTooltips();
    if (m_quicklist->isVisible()) m_quicklist->dismiss();
    m_identity=identity;
    m_app=app;
    const QString desktopId=app.value("desktopId").toString();
    if (m_entries && !desktopId.isEmpty()) m_entries->aboutToShow(desktopId);
    m_anchor=QPoint(anchorX,anchorY);
    collectApplicationActions();
    const auto items=currentItems();
    // The launcher layer surface is anchored to its output's bottom edge, so
    // its height is the monitor bottom in launcher coordinates.
    const bool shown=m_quicklist->showItems(items,QPoint(anchorX,anchorY),m_launcher->height());
    qInfo().noquote()<<"UNITYQT_QUICKLIST_OPEN"<<QJsonDocument(QJsonObject::fromVariantMap(evidence())).toJson(QJsonDocument::Compact);
    emit stateChanged();
    return shown;
}

void LauncherPopupHost::watch(QObject *object,const QList<const char *> &properties)
{
    if (!object) return;
    const QMetaObject *meta=object->metaObject();
    const int slot=metaObject()->indexOfMethod("refreshQuicklist()");
    for (const char *name:properties) {
        const int index=meta->indexOfProperty(name);
        if (index<0) continue;
        const QMetaMethod notify=meta->property(index).notifySignal();
        if (notify.isValid()) m_watches.append(connect(object,notify,this,metaObject()->method(slot)));
    }
    m_watches.append(connect(object,&QObject::destroyed,this,&LauncherPopupHost::refreshQuicklist));
}

void LauncherPopupHost::refreshQuicklist()
{
    // Player capabilities, playback state and mute follow the live models
    // while the quicklist is open, as Plasma's bindings do.
    if (!quicklistVisible()) return;
    m_quicklist->updateItems(currentItems());
    qInfo().noquote()<<"UNITYQT_QUICKLIST_UPDATE"<<QJsonDocument(QJsonObject::fromVariantMap(evidence())).toJson(QJsonDocument::Compact);
}

void LauncherPopupHost::reloadApplicationActions()
{
    if (!quicklistVisible()) return;
    collectApplicationActions();
    refreshQuicklist();
}

void LauncherPopupHost::collectApplicationActions()
{
    for (const auto &c:std::as_const(m_watches)) disconnect(c);
    m_watches.clear();
    m_newInstance=false;
    m_placeRows.clear(); m_placeUrls.clear(); m_morePlaces=0;
    m_recents.clear(); m_recentAgent.clear();
    m_player=nullptr; m_streams.clear();
    const QString desktopId=m_app.value("desktopId").toString();
    const KService::Ptr service=m_catalog && !desktopId.isEmpty() ? m_catalog->service(desktopId) : KService::Ptr();
    const QVariantList windows=m_app.value("windows").toList();
    const bool running=m_app.value("running").toBool();
    QStringList capabilities;
    if (service) {
        // CanLaunchNewInstance is a window-task role; launcher items report false.
        m_newInstance=running && ApplicationActions::canLaunchNewInstance(service);
        const auto places=ApplicationActions::places(service,m_showAllPlaces);
        for (const auto &place:places.rows) {
            m_placeRows.append(QVariantMap{{"title",place.title},{"groupStart",place.groupStart}});
            m_placeUrls.append(place.url);
        }
        m_morePlaces=places.more;
        if (places.rows.isEmpty()) {
            const auto recents=ApplicationActions::recentDocuments(service);
            for (const auto &recent:recents.rows) m_recents.append({recent.url,recent.mimeType});
            m_recentAgent=recents.agent;
            m_recentTitle=ApplicationActions::recentTitle(recents.kind);
            m_forgetTitle=ApplicationActions::forgetTitle(recents.kind);
        }
    }
    if (m_mediaPlayers && !desktopId.isEmpty()) {
        QVariant player;
        const uint pid=windows.size()==1 ? windows.first().toMap().value("pid").toUInt() : 0;
        QMetaObject::invokeMethod(m_mediaPlayers,"playerFor",Q_RETURN_ARG(QVariant,player),
                                  Q_ARG(QVariant,desktopId),Q_ARG(QVariant,pid));
        m_player=player.value<QObject *>();
        watch(m_player,{"canControl","canGoPrevious","canGoNext","canPlay","canPause","canStop","canQuit","canRaise","playbackStatus"});
    }
    if (!windows.isEmpty()) {
        // Task.qml: only window tasks have audio streams.
        QVariantList pids;
        for (const auto &w:windows) pids.append(w.toMap().value("pid"));
        for (QObject *stream:ApplicationActions::audioStreams(desktopId,m_app.value("name").toString(),pids)) {
            m_streams.append(stream);
            watch(stream,{"muted"});
        }
    }
    if (m_newInstance) capabilities<<"new-instance";
    if (!m_placeUrls.isEmpty()) capabilities<<"places";
    if (!m_recents.isEmpty()) capabilities<<"recent";
    if (m_player) capabilities<<"media";
    if (!m_streams.isEmpty()) capabilities<<"audio";
    qInfo().noquote()<<"UNITYQT_APPLICATION_ACTIONS"<<QJsonDocument(QJsonObject{{"desktopId",desktopId},
        {"capabilities",QJsonArray::fromStringList(capabilities)},{"mediaModel",m_mediaPlayers!=nullptr},
        {"activityLoaded",!ApplicationActions::loadedCurrentActivity().isEmpty()},
        {"audioModel",ApplicationActions::audioAvailable()}}).toJson(QJsonDocument::Compact);
}

void LauncherPopupHost::activateApplicationAction(const QString &key,const QString &desktopId)
{
    const KService::Ptr service=m_catalog ? m_catalog->service(desktopId) : KService::Ptr();
    bool ok=false;
    if (key==QStringLiteral("new-instance")) {
        // WaylandTasksModel::requestNewInstance -> runApp: ApplicationLauncherJob(service).
        ok=m_catalog && m_catalog->launch(desktopId);
    } else if (key.startsWith(QStringLiteral("place:"))) {
        const int i=key.mid(6).toInt();
        if (m_catalog && service && i>=0 && i<m_placeUrls.size())
            ok=m_catalog->launchService(desktopId,service,{m_placeUrls[i]});
    } else if (key==QStringLiteral("places:more")) {
        // Backend::showAllPlaces reopens the menu with every place.
        const QString identity=m_identity;
        const QVariantMap app=m_app;
        const QPoint anchor=m_anchor;
        QTimer::singleShot(0,this,[this,identity,app,anchor]{
            m_showAllPlaces=true;
            openQuicklist(identity,app,anchor.x(),anchor.y());
            m_showAllPlaces=false;
        });
        ok=true;
    } else if (key==QStringLiteral("recent:forget")) {
        ApplicationActions::forgetRecentDocuments(m_recentAgent);
        ok=!m_recentAgent.isEmpty();
    } else if (key.startsWith(QStringLiteral("recent:"))) {
        const int i=key.mid(7).toInt();
        if (m_catalog && service && i>=0 && i<m_recents.size()) {
            const auto handler=ApplicationActions::serviceForRecent(service,m_recents[i].second);
            if (handler) ok=m_catalog->launchService(desktopId,handler,{m_recents[i].first});
        }
    } else if (key.startsWith(QStringLiteral("media:"))) {
        static const QHash<QString,const char *> methods{{"media:previous","Previous"},{"media:next","Next"},
            {"media:stop","Stop"},{"media:quit","Quit"},{"media:raise","Raise"}};
        if (m_player) {
            const char *method=methods.value(key,nullptr);
            if (key==QStringLiteral("media:playpause")) {
                const bool playing=m_player->property("playbackStatus").toInt()==2;
                method=playing && m_player->property("canPause").toBool() ? "Pause" : "Play";
            }
            ok=method && QMetaObject::invokeMethod(m_player,method);
        }
    } else if (key==QStringLiteral("audio:mute")) {
        // Task.toggleMuted: unmute all if all are muted, else mute all.
        bool allMuted=!m_streams.isEmpty();
        for (const auto &stream:m_streams) if (stream && !stream->property("muted").toBool()) allMuted=false;
        for (const auto &stream:m_streams)
            if (stream) ok=stream->setProperty("muted",!allMuted) || ok;
    }
    qInfo()<<"UNITYQT_APPLICATION_ACTION_ACTIVATE"<<desktopId<<key<<ok;
}

void LauncherPopupHost::closeQuicklist()
{
    m_quicklist->dismiss();
}

void LauncherPopupHost::activated(const QString &key)
{
    const QString desktopId=m_app.value("desktopId").toString();
    qInfo()<<"UNITYQT_QUICKLIST_ACTIVATE"<<m_identity<<key;
    emit stateChanged();
    if (key==QStringLiteral("app")) emit applicationRequested(m_identity);
    else if (key==QStringLiteral("pin")) emit pinRequested(desktopId,!m_app.value("pinned").toBool());
    else if (key==QStringLiteral("quit")) emit quitRequested(m_identity);
    else if (key==QStringLiteral("empty-trash")) emit trashEmptyRequested();
    else if (key.startsWith(QStringLiteral("window:"))) emit windowRequested(key.mid(7).toInt());
    else if (key.startsWith(QStringLiteral("remote:"))) {
        if (m_entries) m_entries->activate(desktopId,key.mid(7).toInt());
    } else if (key.startsWith(QStringLiteral("action:"))) {
        if (m_catalog) m_catalog->launchAction(desktopId,key.mid(7));
    } else activateApplicationAction(key,desktopId);
}

QVariantMap LauncherPopupHost::evidence() const
{
    QVariantList rows;
    const auto items=m_quicklist->items();
    const auto l=m_quicklist->layout();
    for (int i=0;i<items.size();++i) {
        const auto &item=items[i];
        static const char *kinds[]={"label","separator","check","radio"};
        QVariantMap row{{"kind",kinds[item.kind]},{"key",item.key},{"text",item.text},
            {"bold",item.bold},{"enabled",item.enabled},{"active",item.active}};
        if (i<l.items.size()) row.insert("rect",QVariantList{l.items[i].x(),l.items[i].y(),l.items[i].width(),l.items[i].height()});
        rows.append(row);
    }
    const auto t=m_tooltip->layout();
    return {{"identity",m_identity},{"quicklistVisible",quicklistVisible()},{"tooltipVisible",tooltipVisible()},
        {"quicklist",QVariantMap{{"x",l.position.x()},{"y",l.position.y()},{"w",l.size.width()},{"h",l.size.height()},
            {"upperSize",l.upperSize},{"current",m_quicklist->currentIndex()},{"rows",rows}}},
        {"tooltip",QVariantMap{{"text",m_tooltip->text()},{"x",t.position.x()},{"y",t.position.y()},
            {"w",t.size.width()},{"h",t.size.height()}}}};
}
