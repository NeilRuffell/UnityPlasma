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
    explicit ShellActions(std::function<bool()> toggle,QObject *parent=nullptr);
    ~ShellActions() override;
public slots:
    Q_SCRIPTABLE bool ToggleDash();
    Q_SCRIPTABLE QString Shortcut() const {return m_shortcut;}
private:
    bool toggle(const char *origin);
    std::function<bool()> m_toggle;
    QString m_shortcut;
    QAction *m_action=nullptr;
    bool m_dbusRegistered=false;
};
