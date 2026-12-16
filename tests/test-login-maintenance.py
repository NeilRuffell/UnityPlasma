#!/usr/bin/env python3
"""Login maintenance against a temporary owned root; no sudo, dpkg or services."""
import importlib.machinery, importlib.util, json, os, pathlib, stat, subprocess, tempfile, unittest
from unittest.mock import patch
root = pathlib.Path(__file__).resolve().parents[1]
def load(name, path):
    loader = importlib.machinery.SourceFileLoader(name, str(path))
    spec = importlib.util.spec_from_loader(loader.name, loader)
    module = importlib.util.module_from_spec(spec)
    loader.exec_module(module)
    return module
lm = load("lm", root/"tools/login-maintenance.py")
NEW = (root/"standalone/start-session").read_bytes()
# The registered start-session: same live route constants, no KWin support.
# The installed baseline: start-session as last changed on main.
OLD = subprocess.check_output(["git", "-C", str(root), "show", "65a25c19a3516acf98fe385e497fb07842f16bbb:standalone/start-session"])
PACKAGES = {"kwin-wayland": "4:6.7.5-0ubuntu1"}
def plugin(version=b"6.7.5"):
    return b"\x7fELF" + b"\0"*8 + b"org.kde.kwin.PluginFactoryInterface" + version + b"\0unityqt-window-drag\0UNITYQT_KWIN_WINDOW_DRAG\0"

class Maintenance(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        t = pathlib.Path(self.tmp.name)
        self.root = t/"share/unityqt-standalone"
        self.root.mkdir(parents=True)
        (self.root/".unityqt-owned").write_text(lm.MARKER)
        (self.root/"start-session").write_bytes(OLD)
        for name in ("login-session.desktop", "org.unityqt.shell.desktop"):
            (self.root/name).write_text(name)
        entry, protocol = t/"entry.desktop", t/"protocol.desktop"
        entry.write_text("login-session.desktop"); protocol.write_text("org.unityqt.shell.desktop")
        self.src = t/"src"; self.src.mkdir()
        (self.src/"start-session").write_bytes(NEW)
        (self.src/"plugin.so").write_bytes(plugin())
        r = self.root
        self.patches = [patch.multiple(lm, ROOT=r, TX=r.parent/".unityqt-live-transaction", ENTRY=entry, PROTOCOL=protocol,
                                       PLUGINS=r/"kwin-plugins", MANIFEST=r/"kwin-plugin.json", STATE=r/"login-maintenance",
                                       PREVIOUS=r/"login-maintenance/previous-start-session"),
                        patch.object(lm, "kwin_packages", return_value=dict(PACKAGES)),
                        patch.object(lm, "dpkg_version", side_effect=lambda n: PACKAGES[n])]
        for p in self.patches: p.start()
        # Root ownership is a precondition the real tool checks.
        self.uid = patch.object(pathlib.Path, "stat", autospec=True, side_effect=self.fake_stat)
        self.real_stat = os.stat
        self.uid.start()
    def fake_stat(self, path, **kw):
        s = self.real_stat(path, **kw)
        return os.stat_result((s.st_mode, s.st_ino, s.st_dev, s.st_nlink, 0, 0, s.st_size, s.st_atime, s.st_mtime, s.st_ctime))
    def tearDown(self):
        self.uid.stop()
        for p in self.patches: p.stop()
        self.tmp.cleanup()
    def install(self):
        lm.install(self.src/"start-session", self.src/"plugin.so")
    def test_install_disable_rollback(self):
        self.install()
        so = self.root/"kwin-plugins/kwin/plugins/unityqt-window-drag.so"
        self.assertEqual(so.read_bytes(), plugin())
        self.assertEqual(stat.S_IMODE(os.stat(so).st_mode), 0o644)
        self.assertEqual((self.root/"start-session").read_bytes(), NEW)
        self.assertEqual(stat.S_IMODE(os.stat(self.root/"start-session").st_mode), 0o755)
        manifest = json.loads((self.root/"kwin-plugin.json").read_text())
        self.assertEqual(manifest["packages"], PACKAGES)
        self.assertEqual((self.root/"login-maintenance/previous-start-session").read_bytes(), OLD)
        # Reinstall (plugin rebuilt) keeps the original previous start-session.
        self.install()
        self.assertEqual((self.root/"login-maintenance/previous-start-session").read_bytes(), OLD)
        self.assertEqual(sorted(p.name for p in self.root.iterdir() if p.name.startswith(".kwin")), [])
        lm.disable_plugin()
        self.assertFalse((self.root/"kwin-plugins").exists() or (self.root/"kwin-plugin.json").exists())
        self.assertEqual((self.root/"start-session").read_bytes(), NEW)
        self.install()
        lm.rollback()
        self.assertEqual((self.root/"start-session").read_bytes(), OLD)
        self.assertFalse((self.root/"kwin-plugins").exists() or (self.root/"login-maintenance").exists())
        with self.assertRaises(RuntimeError): lm.rollback()
    def test_refusals(self):
        (self.src/"plugin.so").write_bytes(plugin(b"6.7.6"))
        with self.assertRaises(RuntimeError): self.install()
        (self.src/"plugin.so").write_bytes(plugin())
        (self.src/"start-session").write_bytes(NEW.replace(b"route v2\\n", b"route v3\\n", 1))
        with self.assertRaises(RuntimeError): self.install()
        (self.src/"start-session").write_bytes(NEW)
        (self.root.parent/".unityqt-live-transaction").mkdir()
        with self.assertRaises(RuntimeError): self.install()
        (self.root.parent/".unityqt-live-transaction").rmdir()
        (self.root/".unityqt-owned").write_text("other\n")
        with self.assertRaises(RuntimeError): self.install()
        (self.root/".unityqt-owned").write_text(lm.MARKER)
        lm.ENTRY.write_text("changed")
        with self.assertRaises(RuntimeError): self.install()
        self.assertEqual((self.root/"start-session").read_bytes(), OLD)
        self.assertFalse((self.root/"kwin-plugins").exists())
    def test_baseline_pin(self):
        import hashlib
        self.assertEqual(hashlib.sha256(OLD).hexdigest(), lm.BASELINE_SESSION)
        (self.root/"start-session").write_bytes(OLD + b"# foreign\n")
        with self.assertRaises(RuntimeError): self.install()
    def test_iid_versions(self):
        self.assertEqual(lm.upstream("4:6.7.5-0ubuntu1"), "6.7.5")
        raw = plugin() + b"x(org.kde.kwin.PluginFactoryInterface6.7.5\x03"
        (self.src/"plugin.so").write_bytes(raw)
        lm.check_plugin(self.src/"plugin.so", PACKAGES)
        (self.src/"plugin.so").write_bytes(raw + b"org.kde.kwin.PluginFactoryInterface6.8.0")
        with self.assertRaises(RuntimeError): lm.check_plugin(self.src/"plugin.so", PACKAGES)

if __name__ == "__main__": unittest.main(verbosity=2)
