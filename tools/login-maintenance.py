#!/usr/bin/env python3
"""Root-owned UnityQt login maintenance: session-exclusive KWin plugin and login route.

Changes only files below the owned UnityQt root, each by atomic rename, and
controls no service. The registration (manifest-pinned) is required, never
replaced. Ordinary shell updates stay with update-standalone.sh; this tool is
for changes that only take effect at the next UnityQt login.
Operations: install START_SESSION PLUGIN | disable-plugin | rollback | status
"""
import ast, fcntl, re, hashlib, json, os, pathlib, shutil, subprocess, sys, tempfile, time

ROOT = pathlib.Path("/usr/local/share/unityqt-standalone")
TX = ROOT.parent / ".unityqt-live-transaction"
ENTRY = pathlib.Path("/usr/share/wayland-sessions/unityqt-standalone.desktop")
PROTOCOL = pathlib.Path("/usr/local/share/applications/org.unityqt.shell.desktop")
MARKER = "UnityQt standalone experimental registration v1\n"
LIBKWIN = "/usr/lib/x86_64-linux-gnu/libkwin.so.6"
PLUGINS = ROOT / "kwin-plugins"
PLUGIN_REL = pathlib.Path("kwin/plugins/unityqt-window-drag.so")
MANIFEST = ROOT / "kwin-plugin.json"
STATE = ROOT / "login-maintenance"
PREVIOUS = STATE / "previous-start-session"
IID = b"org.kde.kwin.PluginFactoryInterface"
# start-session as registered and repaired on main (65a25c1): route v2.
BASELINE_SESSION = "4f617717fd7cf8d4498b98b7f4263daebb4868b63f7afc3252a8516b4d7fb994"


def require(ok, msg):
    if not ok:
        raise RuntimeError(msg)


def exists(p):
    return p.exists() or p.is_symlink()


def sha(p):
    return hashlib.sha256(p.read_bytes()).hexdigest()


def dpkg_version(name):
    return subprocess.check_output(["dpkg-query", "-W", "-f=${Version}", name], text=True).strip()


def owned():
    require(ROOT.is_dir() and not ROOT.is_symlink() and ROOT.stat().st_uid == 0, "Foreign installation")
    marker = ROOT / ".unityqt-owned"
    require(marker.is_file() and not marker.is_symlink() and marker.read_text() == MARKER, "Unknown registration")
    for ext, name in ((ENTRY, "login-session.desktop"), (PROTOCOL, "org.unityqt.shell.desktop")):
        require(ext.is_file() and not ext.is_symlink() and ext.stat().st_uid == 0
                and ext.read_bytes() == (ROOT / name).read_bytes(), "Foreign or changed registration: " + str(ext))
    # A prepared shell transaction copies ROOT and would discard this change.
    require(not exists(TX), "Live shell transaction pending: finish or roll it back first")


def constants(source):
    """Return the module-level constants that tie start-session to a live route."""
    tree = ast.parse(source)
    out = {}
    for node in tree.body:
        if isinstance(node, ast.Assign) and len(node.targets) == 1 and isinstance(node.targets[0], ast.Name):
            name = node.targets[0].id
            if name in ("ROOT", "UNIT", "DROP_BYTES", "STOCK"):
                out[name] = ast.unparse(node.value)
    return out


def check_start_session(new):
    raw = new.read_bytes()
    installed = sha(ROOT / "start-session")
    recorded = json.loads(MANIFEST.read_text()).get("start-session") if exists(MANIFEST) else None
    require(installed in (BASELINE_SESSION, hashlib.sha256(raw).hexdigest(), recorded),
            "Installed start-session is neither the main baseline nor a maintained version")
    compile(raw, str(new), "exec")
    old = constants((ROOT / "start-session").read_text())
    now = constants(raw.decode())
    # A login in progress verifies its runtime route against these exact bytes
    # whenever the shell restarts, so they must not change under it.
    require(set(now) == {"ROOT", "UNIT", "DROP_BYTES", "STOCK"} and now == old,
            "start-session changes the live shell route; requires a separate migration")
    for needle in ("KWIN_DROP_BYTES", "def kwin_drag_ready", "def recover_stale"):
        require(needle in raw.decode(), "start-session lacks " + needle)
    return raw


def kwin_packages():
    owner = subprocess.check_output(["dpkg-query", "-S", LIBKWIN], text=True).split(":", 1)[0].strip()
    names = sorted({"kwin-wayland", owner})
    return {n: dpkg_version(n) for n in names}


def upstream(version):
    v = version.split(":", 1)[-1]
    return v.split("-", 1)[0]


def check_plugin(plugin, packages):
    raw = plugin.read_bytes()
    require(raw[:4] == b"\x7fELF", "Plugin is not an ELF object")
    want = upstream(packages["kwin-wayland"]).encode()
    # KWin refuses a factory whose IID names another version; check it here too.
    found = set(re.findall(re.escape(IID) + rb"([0-9]+(?:\.[0-9]+)*)", raw))
    require(found == {want}, "Plugin IID versions %s do not match installed KWin %s" % (sorted(found), want.decode()))
    require(b"unityqt-window-drag" in raw and b"UNITYQT_KWIN_WINDOW_DRAG" in raw, "Not the UnityQt window drag plugin")
    return raw


def atomic_file(dest, data, mode):
    dest.parent.mkdir(mode=0o755, parents=True, exist_ok=True)
    fd, tmp = tempfile.mkstemp(prefix=".unityqt-", dir=dest.parent)
    try:
        with os.fdopen(fd, "wb") as f:
            f.write(data)
            f.flush()
            os.fsync(f.fileno())
        os.chmod(tmp, mode)
        os.replace(tmp, dest)
    except BaseException:
        if os.path.exists(tmp):
            os.unlink(tmp)
        raise


def remove_plugin():
    # Manifest first: start-session offers the plugin only with both present.
    if exists(MANIFEST):
        MANIFEST.unlink()
    if exists(PLUGINS):
        require(PLUGINS.is_dir() and not PLUGINS.is_symlink(), "Unsafe plugin directory")
        aside = ROOT / (".kwin-plugins-removed-" + str(time.time_ns()))
        PLUGINS.rename(aside)
        shutil.rmtree(aside)


def install(new_session, plugin):
    owned()
    session = check_start_session(new_session)
    packages = kwin_packages()
    binary = check_plugin(plugin, packages)
    # Plugin first, start-session last: the old start-session ignores the plugin.
    staged = ROOT / (".kwin-plugins-new-" + str(time.time_ns()))
    try:
        atomic_file(staged / PLUGIN_REL, binary, 0o644)
        for d in (staged, staged / "kwin", staged / "kwin/plugins"):
            os.chmod(d, 0o755)
        if exists(MANIFEST):
            MANIFEST.unlink()
        if exists(PLUGINS):
            old = ROOT / (".kwin-plugins-old-" + str(time.time_ns()))
            PLUGINS.rename(old)
            shutil.rmtree(old)
        staged.rename(PLUGINS)
    except BaseException:
        if exists(staged):
            shutil.rmtree(staged)
        raise
    atomic_file(MANIFEST, (json.dumps({"sha256": hashlib.sha256(binary).hexdigest(), "packages": packages,
                                       "start-session": hashlib.sha256(session).hexdigest()},
                                      indent=2, sort_keys=True) + "\n").encode(), 0o644)
    current = (ROOT / "start-session").read_bytes()
    if current != session:
        STATE.mkdir(mode=0o755, exist_ok=True)
        if not exists(PREVIOUS):
            atomic_file(PREVIOUS, current, 0o644)
        atomic_file(ROOT / "start-session", session, 0o755)
    print("Installed UnityQt KWin plugin for", json.dumps(packages, sort_keys=True))
    print("start-session sha256", sha(ROOT / "start-session"), "previous retained" if exists(PREVIOUS) else "")
    print("Takes effect at the next UnityQt login. No service or session restarted.")


def disable_plugin():
    owned()
    remove_plugin()
    print("UnityQt KWin plugin removed; the panel drag is disabled from the next UnityQt login.")


def rollback():
    owned()
    require(exists(PREVIOUS), "No retained previous start-session")
    require(PREVIOUS.is_file() and not PREVIOUS.is_symlink(), "Unsafe retained start-session")
    data = PREVIOUS.read_bytes()
    require(hashlib.sha256(data).hexdigest() == BASELINE_SESSION, "Retained start-session is not the main baseline")
    compile(data, str(PREVIOUS), "exec")
    require(constants(data.decode()) == constants((ROOT / "start-session").read_text()),
            "Retained start-session has a different live shell route")
    # Restore the login route first, then drop the files only it understood.
    atomic_file(ROOT / "start-session", data, 0o755)
    remove_plugin()
    shutil.rmtree(STATE)
    print("Previous start-session restored and KWin plugin removed; effective at the next UnityQt login.")


def status():
    out = {"start-session": sha(ROOT / "start-session"), "previous": exists(PREVIOUS),
           "plugin": sha(PLUGINS / PLUGIN_REL) if exists(PLUGINS / PLUGIN_REL) else None,
           "manifest": json.loads(MANIFEST.read_text()) if exists(MANIFEST) else None,
           "live-transaction": exists(TX)}
    if out["manifest"]:
        out["installed-packages"] = {n: dpkg_version(n) for n in out["manifest"]["packages"]}
    print(json.dumps(out, indent=2, sort_keys=True))


def main():
    args = sys.argv[1:]
    require(os.geteuid() == 0, "Explicit sudo required")
    if len(args) == 3 and args[0] == "install":
        install(pathlib.Path(args[1]).resolve(strict=True), pathlib.Path(args[2]).resolve(strict=True))
    elif args == ["disable-plugin"]:
        disable_plugin()
    elif args == ["rollback"]:
        rollback()
    else:
        raise RuntimeError("Usage: login-maintenance.py install START_SESSION PLUGIN | disable-plugin | rollback | status")


if __name__ == "__main__":
    try:
        if sys.argv[1:] == ["status"]:
            status()
            sys.exit(0)
        # Same lock as registration: never interleave with register/remove.
        with open("/run/lock/unityqt-standalone-register.lock", "a") as lock:
            fcntl.flock(lock, fcntl.LOCK_EX)
            main()
    except (RuntimeError, OSError, ValueError, SyntaxError, subprocess.SubprocessError) as e:
        print("UnityQt login maintenance:", e, file=sys.stderr)
        sys.exit(1)
