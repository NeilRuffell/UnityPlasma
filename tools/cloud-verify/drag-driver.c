/* Nested-only pointer sequencer for cloud KWin qualification (never a host tool).
 * Args: m X Y (absolute motion) | p (left press) | r (left release) | P (right press) | R (right release) |
 *       k CODE (key tap) | s MS (sleep). A single "-" argument reads one command
 *       sequence per stdin line and answers "ok" after each, so one fake device
 *       persists across steps (KWin drops pointer leave/enter between separate
 *       fake-input devices). Refuses unless WAYLAND_DISPLAY is the expected
 *       private socket named by UNITYQT_TEST_SOCKET. */
#include <wayland-client.h>
#include <linux/input-event-codes.h>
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
static int run(struct wl_display *dpy, int argc, char **argv);
static void removed(void *d, struct wl_registry *r, uint32_t n) { (void)d; (void)r; (void)n; }
int main(int argc, char **argv)
{
    const char *expected = getenv("UNITYQT_TEST_SOCKET"), *rt = getenv("XDG_RUNTIME_DIR"), *wd = getenv("WAYLAND_DISPLAY");
    char path[PATH_MAX], real[PATH_MAX];
    if (!expected || !rt || !wd || getenv("WAYLAND_SOCKET")) return 2;
    snprintf(path, sizeof path, "%s/%s", rt, wd);
    if (!realpath(path, real) || strcmp(real, expected)) return 2;
    struct wl_display *dpy = wl_display_connect(real);
    if (!dpy) return 3;
    struct wl_registry *reg = wl_display_get_registry(dpy);
    static const struct wl_registry_listener l = {global, removed};
    wl_registry_add_listener(reg, &l, NULL);
    wl_display_roundtrip(dpy);
    if (!input) return 4;
    org_kde_kwin_fake_input_authenticate(input, "UnityQt cloud qualification", "nested panel drag");
    wl_display_roundtrip(dpy);
    if (argc == 2 && !strcmp(argv[1], "-")) {
        char line[4096];
        while (fgets(line, sizeof line, stdin)) {
            char *toks[256];
            int n = 1;
            toks[0] = argv[0];
            for (char *t = strtok(line, " \t\n"); t && n < 256; t = strtok(NULL, " \t\n")) toks[n++] = t;
            int rc = run(dpy, n, toks);
            if (rc) return rc;
            printf("ok\n");
            fflush(stdout);
        }
        wl_display_disconnect(dpy);
        return 0;
    }
    int rc = run(dpy, argc, argv);
    if (rc) return rc;
    wl_display_disconnect(dpy);
    return 0;
}
static int run(struct wl_display *dpy, int argc, char **argv)
{
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "m") && i + 2 < argc) {
            org_kde_kwin_fake_input_pointer_motion_absolute(input, wl_fixed_from_double(atof(argv[i + 1])), wl_fixed_from_double(atof(argv[i + 2])));
            i += 2;
        } else if (!strcmp(argv[i], "p")) {
            org_kde_kwin_fake_input_button(input, BTN_LEFT, WL_POINTER_BUTTON_STATE_PRESSED);
        } else if (!strcmp(argv[i], "r")) {
            org_kde_kwin_fake_input_button(input, BTN_LEFT, WL_POINTER_BUTTON_STATE_RELEASED);
        } else if (!strcmp(argv[i], "P")) {
            org_kde_kwin_fake_input_button(input, BTN_RIGHT, WL_POINTER_BUTTON_STATE_PRESSED);
        } else if (!strcmp(argv[i], "R")) {
            org_kde_kwin_fake_input_button(input, BTN_RIGHT, WL_POINTER_BUTTON_STATE_RELEASED);
        } else if (!strcmp(argv[i], "k") && i + 1 < argc) {
            int code = atoi(argv[++i]);
            org_kde_kwin_fake_input_keyboard_key(input, code, WL_KEYBOARD_KEY_STATE_PRESSED);
            org_kde_kwin_fake_input_keyboard_key(input, code, WL_KEYBOARD_KEY_STATE_RELEASED);
        } else if (!strcmp(argv[i], "s") && i + 1 < argc) {
            wl_display_roundtrip(dpy);
            usleep(atoi(argv[++i]) * 1000);
            continue;
        } else return 5;
        wl_display_roundtrip(dpy);
    }
    wl_display_roundtrip(dpy);
    return 0;
}
