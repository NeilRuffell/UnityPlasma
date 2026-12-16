// SPDX-License-Identifier: GPL-2.0-or-later
// UnityQt panel window drag: a KWin plugin, not a KWin modification.
//
// KWin 6.7.5 offers external shells only request_move (plasma-window-management)
// and the "Window Move" action; both warp the pointer to the window centre first
// (src/window.cpp:1774, src/useractions.cpp:1072). Native titlebar and CSD drags
// instead call Window::performMousePressCommand(MouseMove, <current pointer>)
// (src/xdgshellwindow.cpp:1049), which anchors the move to the pointer and lets
// KWin restore a maximized window proportionally on the first motion.
// This plugin exposes exactly that native call, narrowly, to the client that
// currently holds the pointer's implicit grab on its own dock surface and owns
// org.unityqt.Shell.
//
// Session exclusivity: the plugin is installed only below the UnityQt payload
// root, never in a system plugin directory. Only a UnityQt login adds that root
// to KWin's QT_PLUGIN_PATH (a runtime unit drop-in that start-session removes
// when the login ends), so ordinary Plasma KWin never discovers it. As a second
// gate, the factory creates nothing unless UNITYQT_KWIN_WINDOW_DRAG=1, which is
// set by that same drop-in. It writes no configuration.
#include "input.h"
#include "options.h"
#include "plugin.h"
#include "pointer_input.h"
#include "window.h"
#include "workspace.h"

#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusContext>
#include <QDBusMessage>
#include <QDBusReply>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLoggingCategory>
#include <QPointer>
#include <QTimer>
#include <QUuid>

#include <memory>

Q_LOGGING_CATEGORY(UNITYQT_DRAG, "unityqt.windowdrag", QtInfoMsg)

namespace
{
const QString s_path = QStringLiteral("/org/unityqt/WindowDrag");
const QString s_shell = QStringLiteral("org.unityqt.Shell");

QJsonArray point(const QPointF &p)
{
    return {p.x(), p.y()};
}
QJsonArray rect(const KWin::RectF &r)
{
    return {r.x(), r.y(), r.width(), r.height()};
}
QString json(const QJsonObject &o)
{
    return QString::fromUtf8(QJsonDocument(o).toJson(QJsonDocument::Compact));
}
}

class UnityQtWindowDrag : public KWin::Plugin, protected QDBusContext
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.unityqt.KWin.WindowDrag1")

public:
    UnityQtWindowDrag()
    {
        const bool ok = QDBusConnection::sessionBus().registerObject(s_path, this, QDBusConnection::ExportScriptableSlots);
        qCInfo(UNITYQT_DRAG) << "UNITYQT_KWIN_DRAG_PLUGIN" << (ok ? "registered" : "registration-failed");
    }
    ~UnityQtWindowDrag() override
    {
        QDBusConnection::sessionBus().unregisterObject(s_path);
    }

public Q_SLOTS:
    Q_SCRIPTABLE uint Version() const
    {
        return 1;
    }

    // Returns "started" or a rejection reason. Every condition is checked
    // against live compositor state at the moment the request is processed.
    Q_SCRIPTABLE QString BeginMove(const QString &uuid)
    {
        QJsonObject state;
        const QString result = begin(uuid, state);
        qCInfo(UNITYQT_DRAG).noquote() << "UNITYQT_KWIN_DRAG_BEGIN" << result << json(state);
        return result;
    }

private:
    QString begin(const QString &uuid, QJsonObject &state)
    {
        if (!calledFromDBus()) {
            return QStringLiteral("not-dbus");
        }
        KWin::Workspace *ws = KWin::workspace();
        KWin::InputRedirection *in = KWin::input();
        if (!ws || !in || !in->pointer()) {
            return QStringLiteral("not-ready");
        }
        // The caller must be the client whose dock surface owns the pointer
        // focus. KWin freezes pointer focus while a button is held, so this is
        // the implicit-grab owner of the press that began the gesture.
        KWin::Window *grab = in->pointer()->focus();
        if (!grab || !grab->isDock()) {
            return QStringLiteral("no-dock-grab");
        }
        QDBusConnectionInterface *bus = connection().interface();
        const QDBusReply<QString> shell = bus->serviceOwner(s_shell);
        if (!shell.isValid() || shell.value() != message().service()) {
            return QStringLiteral("caller-not-shell");
        }
        const QDBusReply<uint> pid = bus->servicePid(message().service());
        if (!pid.isValid() || pid.value() == 0 || pid_t(pid.value()) != grab->pid()) {
            return QStringLiteral("caller-not-grab-owner");
        }
        if (in->qtButtonStates() != Qt::LeftButton) {
            return QStringLiteral("button-released");
        }
        const QUuid id(uuid);
        KWin::Window *window = id.isNull() ? nullptr : ws->findWindow(id);
        if (!window || window->isDeleted() || !window->isClient()) {
            return QStringLiteral("no-window");
        }
        if (window != ws->activeWindow()) {
            return QStringLiteral("not-active");
        }
        if (window->maximizeMode() != KWin::MaximizeFull || window->requestedMaximizeMode() != KWin::MaximizeFull) {
            return QStringLiteral("not-maximized");
        }
        if (window->isFullScreen() || window->isRequestedFullScreen()) {
            return QStringLiteral("fullscreen");
        }
        if (!window->isMovable() || !window->isMovableAcrossScreens()) {
            return QStringLiteral("not-movable");
        }
        if (ws->moveResizeWindow()) {
            return QStringLiteral("busy");
        }
        const QPointF pos = in->pointer()->pos();
        if (ws->outputAt(pos) != window->output()) {
            return QStringLiteral("output-mismatch");
        }
        // Compositor-owned values recorded for qualification arithmetic.
        state.insert(QStringLiteral("window"), window->internalId().toString());
        state.insert(QStringLiteral("pointer"), point(pos));
        state.insert(QStringLiteral("frame"), rect(window->frameGeometry()));
        state.insert(QStringLiteral("restore"), rect(window->geometryRestore()));
        // Same call as a client-side titlebar drag: no pointer warp, anchor at
        // the current pointer, compositor-owned restore geometry.
        window->performMousePressCommand(KWin::Options::MouseMove, pos);
        state.insert(QStringLiteral("pointerAfter"), point(in->pointer()->pos()));
        if (!window->isInteractiveMove()) {
            return QStringLiteral("refused");
        }
        QPointer<KWin::Window> guard(window);
        connect(window, &KWin::Window::interactiveMoveResizeFinished, this, [this, guard]() {
            if (!guard) {
                return;
            }
            // Escape cancellation re-maximizes through a configure round-trip:
            // requestedMaximizeMode changes now, maximizeMode and the frame when
            // the client commits. Record once the outcome has settled.
            auto done = std::make_shared<bool>(false);
            auto record = [guard, done](bool settled) {
                if (*done || !guard) {
                    return;
                }
                *done = true;
                QJsonObject end;
                end.insert(QStringLiteral("window"), guard->internalId().toString());
                end.insert(QStringLiteral("pointer"), point(KWin::input()->pointer()->pos()));
                end.insert(QStringLiteral("frame"), rect(guard->frameGeometry()));
                end.insert(QStringLiteral("maximized"), guard->requestedMaximizeMode() != KWin::MaximizeRestore);
                end.insert(QStringLiteral("settled"), settled);
                qCInfo(UNITYQT_DRAG).noquote() << "UNITYQT_KWIN_DRAG_END" << json(end);
            };
            if (guard->requestedMaximizeMode() == guard->maximizeMode()) {
                record(true);
                return;
            }
            connect(guard, &KWin::Window::maximizedChanged, this, [record]() {
                record(true);
            }, Qt::SingleShotConnection);
            QTimer::singleShot(2000, this, [record]() {
                record(false);
            });
        }, Qt::SingleShotConnection);
        return QStringLiteral("started");
    }
};

class KWIN_EXPORT UnityQtWindowDragFactory : public KWin::PluginFactory
{
    Q_OBJECT
    Q_PLUGIN_METADATA(IID PluginFactory_iid FILE "metadata.json")
    Q_INTERFACES(KWin::PluginFactory)

public:
    std::unique_ptr<KWin::Plugin> create() const override
    {
        // Second exclusivity gate: only a UnityQt login sets this for KWin.
        if (qgetenv("UNITYQT_KWIN_WINDOW_DRAG") != "1") {
            qCInfo(UNITYQT_DRAG) << "UNITYQT_KWIN_DRAG_PLUGIN" << "not-unityqt-session";
            return nullptr;
        }
        return std::make_unique<UnityQtWindowDrag>();
    }
};

#include "windowdrag.moc"
