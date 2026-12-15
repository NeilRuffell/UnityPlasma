#pragma once
#include <QString>
#include <QPoint>
#include <QFileInfo>
#include <QDir>
#include <QDebug>
#include <wayland-client.h>
#include <cstring>
#include <linux/input-event-codes.h>
#include "unity-fake-input.h"

// Explicit private nested compositor only; never connect to the host socket.
class NestedInput {
public:
    ~NestedInput() {
        if (input) wl_proxy_destroy(reinterpret_cast<wl_proxy*>(input));
        if (registry) wl_registry_destroy(registry);
        if (display) wl_display_disconnect(display);
    }
    bool start() {
        const auto bus=qgetenv("DBUS_SESSION_BUS_ADDRESS");
        const auto host=qEnvironmentVariable("UNITYQT_HOST_SOCKET");
        const auto expected=qEnvironmentVariable("UNITYQT_TEST_SOCKET");
        QString socket=qEnvironmentVariable("WAYLAND_DISPLAY");
        if (!QDir::isAbsolutePath(socket)) socket=QDir(qEnvironmentVariable("XDG_RUNTIME_DIR")).filePath(socket);
        const auto canonical=QFileInfo(socket).canonicalFilePath();
        if (!qEnvironmentVariableIsSet("UNITY_HOST_BUS") || bus.isEmpty() || bus==qgetenv("UNITY_HOST_BUS") ||
            host.isEmpty() || expected.isEmpty() || canonical!=expected ||
            canonical.isEmpty() || canonical==host || qEnvironmentVariableIsSet("WAYLAND_SOCKET")) return false;
        display=wl_display_connect(canonical.toUtf8().constData());
        if (!display) return false;
        registry=wl_display_get_registry(display);
        static const wl_registry_listener listener={
            [](void *data,wl_registry *r,uint32_t name,const char *iface,uint32_t version){
                auto *self=static_cast<NestedInput*>(data);
                if (!self->input && version>=4 && std::strcmp(iface,"org_kde_kwin_fake_input")==0)
                    self->input=static_cast<org_kde_kwin_fake_input*>(wl_registry_bind(r,name,&org_kde_kwin_fake_input_interface,4));
            },
            [](void*,wl_registry*,uint32_t){}
        };
        wl_registry_add_listener(registry,&listener,this);
        if (wl_display_roundtrip(display)<0 || !input) return false;
        org_kde_kwin_fake_input_authenticate(input,"UnityQt qualification","Private nested native menu interaction");
        qInfo()<<"UNITYQT_NESTED_INPUT_BOUND"<<canonical;
        return wl_display_roundtrip(display)>=0;
    }
    bool click(const QPoint &p,uint32_t button=BTN_LEFT) {
        if (!input) return false;
        org_kde_kwin_fake_input_pointer_motion_absolute(input,wl_fixed_from_int(p.x()),wl_fixed_from_int(p.y()));
        org_kde_kwin_fake_input_button(input,button,WL_POINTER_BUTTON_STATE_PRESSED);
        org_kde_kwin_fake_input_button(input,button,WL_POINTER_BUTTON_STATE_RELEASED);
        return wl_display_flush(display)>=0;
    }
    bool scroll(const QPoint &p,int amount) {
        if (!input) return false;
        org_kde_kwin_fake_input_pointer_motion_absolute(input,wl_fixed_from_int(p.x()),wl_fixed_from_int(p.y()));
        org_kde_kwin_fake_input_axis(input,WL_POINTER_AXIS_VERTICAL_SCROLL,wl_fixed_from_int(amount));
        return wl_display_flush(display)>=0;
    }
    bool key(uint32_t code) {
        if (!input) return false;
        org_kde_kwin_fake_input_keyboard_key(input,code,WL_KEYBOARD_KEY_STATE_PRESSED);
        org_kde_kwin_fake_input_keyboard_key(input,code,WL_KEYBOARD_KEY_STATE_RELEASED);
        return wl_display_flush(display)>=0;
    }
private:
    wl_display *display=nullptr;
    wl_registry *registry=nullptr;
    org_kde_kwin_fake_input *input=nullptr;
};
