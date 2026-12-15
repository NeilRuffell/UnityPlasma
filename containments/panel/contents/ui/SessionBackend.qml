import QtQuick
import org.kde.kworkspace as KWorkspace

QtObject {
    id: backend
    readonly property KWorkspace.SessionManagement session: KWorkspace.SessionManagement {}
    readonly property bool ready: session.state === KWorkspace.SessionManagement.Ready
    readonly property var actions: [
        {id:"lock", label:"Lock Screen", available:session.canLock},
        {id:"switch", label:"Switch User…", available:session.canSwitchUser && session.canLock},
        {id:"logout", label:"Log Out…", available:session.canLogout},
        {id:"suspend", label:"Suspend", available:session.canSuspend},
        {id:"restart", label:"Restart…", available:session.canReboot},
        {id:"shutdown", label:"Shut Down…", available:session.canShutdown}
    ]
    function allowed(action) {
        return ready && actions.some(a => a.id===action && a.available)
    }
    function dispatch(action) {
        if (!allowed(action)) return false
        switch(action) {
        case "lock": session.lock(); break
        case "switch": session.switchUser(); break
        case "logout": session.requestLogout(KWorkspace.SessionManagement.ForcePrompt); break
        case "suspend": session.suspend(); break
        case "restart": session.requestReboot(KWorkspace.SessionManagement.ForcePrompt); break
        case "shutdown": session.requestShutdown(KWorkspace.SessionManagement.ForcePrompt); break
        default: return false
        }
        return true
    }
    // End native dispatch
}
