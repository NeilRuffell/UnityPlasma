/* Nested-only keyboard chord sender for cloud KWin qualification (never a host
 * tool). Args: key codes; all are pressed in order, then released in reverse,
 * e.g. "29 125 106" = Ctrl+Meta+Right. Refuses unless WAYLAND_DISPLAY is the
 * private socket named by UNITYQT_TEST_SOCKET. */
#include <wayland-client.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <limits.h>
#include "unity-fake-input.h"
static struct org_kde_kwin_fake_input *input;
static void global(void *d, struct wl_registry *r, uint32_t name, const char *iface, uint32_t v)
{
    (void)d;
    if (!input && v >= 4 && strcmp(iface, "org_kde_kwin_fake_input") == 0)
        input = wl_registry_bind(r, name, &org_kde_kwin_fake_input_interface, 4);
}
static void removed(void *d, struct wl_registry *r, uint32_t n) { (void)d; (void)r; (void)n; }
int main(int argc, char **argv)
{
    const char *expected = getenv("UNITYQT_TEST_SOCKET"), *rt = getenv("XDG_RUNTIME_DIR"), *wd = getenv("WAYLAND_DISPLAY");
    char path[PATH_MAX], real[PATH_MAX];
    if (argc < 2 || argc > 9 || !expected || !rt || !wd || getenv("WAYLAND_SOCKET")) return 2;
    snprintf(path, sizeof path, "%s/%s", rt, wd);
    if (!realpath(path, real) || strcmp(real, expected)) return 2;
    struct wl_display *dpy = wl_display_connect(real);
    if (!dpy) return 3;
    struct wl_registry *reg = wl_display_get_registry(dpy);
    static const struct wl_registry_listener l = {global, removed};
    wl_registry_add_listener(reg, &l, NULL);
    wl_display_roundtrip(dpy);
    if (!input) return 4;
    org_kde_kwin_fake_input_authenticate(input, "UnityQt cloud qualification", "nested launcher desktops");
    wl_display_roundtrip(dpy);
    for (int i = 1; i < argc; i++) {
        org_kde_kwin_fake_input_keyboard_key(input, atoi(argv[i]), WL_KEYBOARD_KEY_STATE_PRESSED);
        wl_display_roundtrip(dpy); usleep(40000);
    }
    for (int i = argc - 1; i >= 1; i--) {
        org_kde_kwin_fake_input_keyboard_key(input, atoi(argv[i]), WL_KEYBOARD_KEY_STATE_RELEASED);
        wl_display_roundtrip(dpy); usleep(20000);
    }
    wl_display_roundtrip(dpy);
    wl_display_disconnect(dpy);
    return 0;
}
