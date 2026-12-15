#include "native-menu.h"
#include "menu-backend.h"
#include <QMenu>
#include <QAction>
#include <QActionGroup>
#include <QIcon>
#include <QWindow>
#include <QScreen>
#include <QApplication>
#include <QStyle>
#include <QDebug>
#include <QSet>
#include <QHash>

namespace {
QString mnemonic(const QString &label)
{
    QString result;
    for (qsizetype i=0;i<label.size();++i) {
        const auto ch=label.at(i);
        if (ch==u'&') result+=QStringLiteral("&&");
        else if (ch==u'_') {
            if (i+1<label.size() && label.at(i+1)==u'_') {result+=u'_';++i;}
            else if (i+1<label.size()) result+=u'&';
            else result+=u'_';
        } else result+=ch;
    }
    return result;
}
}
NativeMenu::NativeMenu(MenuBackend *backend,QWindow *panel):QObject(panel),m_backend(backend),m_panel(panel)
{
    connect(backend,&MenuBackend::changed,this,&NativeMenu::update);
}
NativeMenu::~NativeMenu() {delete m_root.data();}
QMenu *NativeMenu::root() const {return m_root.data();}
void NativeMenu::dismiss() {if (m_root) m_root->close();}
bool NativeMenu::openAt(int key,int menuId,int x)
{
    const int generation=m_backend->generation();
    const QList<int> path{menuId};
    const auto row=m_backend->node(key,generation,path);
    if (row.isEmpty() || !row.value("submenu").toBool() || !m_panel->isVisible()) return false;
    if (m_root && m_root->isVisible() && key==m_key && menuId==m_top && generation==m_generation) {
        dismiss();return true;
    }
    if (m_root) {m_root->close();m_root->deleteLater();}
    m_key=key;m_generation=generation;m_top=menuId;
    auto *menu=new QMenu;
    m_root=menu;
    menu->setScreen(m_panel->screen());
    menu->winId();
    menu->windowHandle()->setTransientParent(m_panel);
    bindMenu(menu,path);
    syncMenu(menu,row.value("children").toList(),path);
    menu->popup(m_panel->mapToGlobal(QPoint(x,m_panel->height())));
    qInfo()<<"UNITYQT_NATIVE_MENU_STYLE"<<menu->style()->objectName()<<menu->metaObject()->className()
           <<"platform"<<QGuiApplication::platformName()<<"screen"<<m_panel->screen()->name();
    return menu->isVisible();
}
void NativeMenu::bindMenu(QMenu *menu,const QList<int> &path)
{
    const int key=m_key,generation=m_generation;
    connect(menu,&QMenu::aboutToShow,this,[this,key,generation,path]{
        m_backend->preparePath(key,generation,path);
    });
    connect(menu,&QMenu::aboutToHide,this,[this,key,generation,path]{
        m_backend->closePath(key,generation,path);
    });
}
void NativeMenu::syncMenu(QMenu *menu,const QVariantList &rows,const QList<int> &path)
{
    // Keep existing native objects and selection across property refreshes.
    QHash<int,QAction*> previous;
    for (auto *a:menu->actions()) previous.insert(a->data().toInt(),a);
    QSet<int> seen;
    QActionGroup *radioGroup=nullptr;
    const int key=m_key,generation=m_generation;
    QList<QAction*> order;
    for (const auto &v:rows) {
        const auto row=v.toMap();
        const int id=row.value("id").toInt();
        if (seen.contains(id)) continue;
        seen.insert(id);
        const bool submenu=row.value("submenu").toBool(), separator=row.value("separator").toBool();
        QList<int> actionPath=path;actionPath.append(id);
        QAction *action=previous.take(id);
        if (action && (bool(action->menu())!=submenu || action->isSeparator()!=separator)) {
            menu->removeAction(action);
            if (action->menu()) {action->menu()->close();action->menu()->deleteLater();}
            else action->deleteLater();
            action=nullptr;
        }
        if (!action) {
            if (submenu) {
                auto *sub=new QMenu(menu);
                bindMenu(sub,actionPath);
                action=sub->menuAction();
            } else {
                action=new QAction(menu);
                if (!separator) connect(action,&QAction::triggered,this,[this,key,generation,actionPath]{
                    m_backend->clickPath(key,generation,actionPath);
                });
            }
            action->setData(id);
            menu->addAction(action);
        }
        action->setSeparator(separator);
        action->setText(mnemonic(row.value("label").toString()));
        action->setVisible(row.value("visible").toBool());
        action->setEnabled(row.value("enabled").toBool());
        const QString toggle=row.value("toggleType").toString();
        const bool radio=toggle==QStringLiteral("radio");
        const bool check=radio || toggle==QStringLiteral("checkmark");
        if (radio) {
            if (!radioGroup) {
                radioGroup=action->actionGroup();
                if (!radioGroup) radioGroup=new QActionGroup(menu);
                radioGroup->setExclusive(true);
            }
            if (action->actionGroup()!=radioGroup) radioGroup->addAction(action);
        } else {
            radioGroup=nullptr;
            if (auto *group=action->actionGroup()) group->removeAction(action);
        }
        action->setCheckable(check);
        if (check) action->setChecked(row.value("toggleState").toInt()==1);
        const QString iconName=row.value("iconName").toString();
        const QIcon icon=iconName.isEmpty()?QIcon():QIcon::fromTheme(iconName);
        if (action->icon().name()!=icon.name()) action->setIcon(icon);
        if (submenu) syncMenu(action->menu(),row.value("children").toList(),actionPath);
        order.append(action);
    }
    for (auto *action:previous) {
        menu->removeAction(action);
        if (action->menu()) {action->menu()->close();action->menu()->deleteLater();}
        else action->deleteLater();
    }
    if (menu->actions()!=order)
        for (auto *action:order) {menu->removeAction(action);menu->addAction(action);}
}
void NativeMenu::update()
{
    if (!m_root || !m_root->isVisible()) return;
    const QList<int> path{m_top};
    const auto row=m_backend->node(m_key,m_generation,path);
    if (row.isEmpty() || !row.value("submenu").toBool()) {dismiss();return;}
    syncMenu(m_root,row.value("children").toList(),path);
}
