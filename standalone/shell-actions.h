#pragma once
#include <QObject>
#include <QString>
#include <functional>
class QAction;

// A native-session-only entry point; no Plasma service or raw input capture.
class ShellActions final : public QObject {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface","org.unityqt.Shell")
public:
    explicit ShellActions(std::function<bool()> toggle,std::function<bool()> hud,QObject *parent=nullptr);
    ~ShellActions() override;
public slots:
    Q_SCRIPTABLE bool ToggleDash();
    Q_SCRIPTABLE bool ToggleHud();
    Q_SCRIPTABLE QString HudShortcut() const {return m_hudShortcut;}
    Q_SCRIPTABLE QString Shortcut() const {return m_shortcut;}
private:
    bool toggle(const char *origin);
    std::function<bool()> m_toggle,m_hud;
    bool toggleHud(const char *origin);
    QString m_hudShortcut;
    QAction *m_hudAction=nullptr;
    QString m_shortcut;
    QAction *m_action=nullptr;
    bool m_dbusRegistered=false;
};
