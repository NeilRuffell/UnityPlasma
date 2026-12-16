#!/usr/bin/env python3
"""Pure routing tests; no systemd invocation or real process launch."""
import importlib.machinery, importlib.util, os, pathlib, tempfile, unittest
from unittest.mock import patch
root = pathlib.Path(__file__).resolve().parents[1]
loader = importlib.machinery.SourceFileLoader("route", str(root/"standalone/start-session"))
spec = importlib.util.spec_from_loader(loader.name, loader)
route = importlib.util.module_from_spec(spec)
loader.exec_module(route)

class Routing(unittest.TestCase):
    def test_selected_login_guard(self):
        with patch.dict(os.environ, {"DESKTOP_SESSION":"plasma"}, clear=True), patch.object(route,"paths") as paths:
            with self.assertRaises(RuntimeError): route.login()
            paths.assert_not_called()
    def test_exact_drop(self):
        with tempfile.TemporaryDirectory() as tmp:
            p=pathlib.Path(tmp)/"drop.conf"
            p.write_bytes(route.DROP_BYTES)
            route.verify_drop(p)
            self.assertIn(b"Type=exec\nBusName=org.unityqt.Shell\n",p.read_bytes())
            p.write_bytes(b"foreign")
            with self.assertRaises(RuntimeError): route.verify_drop(p)
    def test_fallback_dispatch(self):
        with patch.object(route,"paths",return_value=(None,None)), patch.object(route,"verify_drop"), patch.object(route,"read_route",return_value={"fallback":route.STOCK}), patch.object(route,"valid_route",return_value=False), patch.object(route.os,"execv",side_effect=SystemExit) as execute, patch.object(route,"payload_check") as payload:
            with self.assertRaises(SystemExit): route.dispatch()
            execute.assert_called_once_with(route.STOCK[0],route.STOCK)
            payload.assert_not_called()
    def test_native_dispatch(self):
        with patch.object(route,"paths",return_value=(None,None)), patch.object(route,"verify_drop"), patch.object(route,"read_route",return_value={}), patch.object(route,"valid_route",return_value=True), patch.object(route,"payload_check"), patch.dict(os.environ,{"XDG_SESSION_TYPE":"wayland","LD_PRELOAD":"bad","UNITYQT_TEST_SOCKET":"bad","UNITY_HOST_BUS":"bad","XDG_CONFIG_HOME":"/existing"},clear=True), patch.object(route.os,"execve",side_effect=SystemExit) as execute:
            with self.assertRaises(SystemExit): route.dispatch()
            exe,argv,env=execute.call_args.args
            self.assertEqual(exe,str(route.ROOT/"unityqt-shell"))
            self.assertEqual(argv[1],"--unityqt-session")
            self.assertEqual(env["XDG_CURRENT_DESKTOP"],"UnityQt:KDE")
            self.assertEqual(env["XDG_CONFIG_HOME"],"/existing")
            for name in ("LD_PRELOAD","UNITYQT_TEST_SOCKET","UNITY_HOST_BUS"):
                self.assertNotIn(name,env)
    def test_recovery(self):
        with tempfile.TemporaryDirectory() as tmp:
            p=pathlib.Path(tmp)/"drop.conf"
            p.write_bytes(route.DROP_BYTES)
            with patch.object(route,"read_route",return_value={}), patch.object(route,"valid_route",return_value=True), patch.object(route,"ctl") as ctl:
                with self.assertRaises(RuntimeError): route.recover_stale(None,p)
                ctl.assert_not_called()
                self.assertTrue(p.exists())
            with patch.object(route,"read_route",return_value={}), patch.object(route,"valid_route",return_value=False), patch.object(route,"ctl") as ctl:
                route.recover_stale(None,p)
                self.assertFalse(p.exists())
                ctl.assert_called_once_with("daemon-reload")

class KWinDrag(unittest.TestCase):
    def test_exact_kwin_drop(self):
        text=route.KWIN_DROP_BYTES.decode()
        self.assertEqual(text.splitlines()[1:],["[Service]","Environment=QT_PLUGIN_PATH="+str(route.KWIN_PLUGINS),"Environment=UNITYQT_KWIN_WINDOW_DRAG=1"])
        drop=pathlib.Path("/run/user/1000/systemd/user/plasma-plasmashell.service.d/99-unityqt-session.conf")
        self.assertEqual(str(route.kwin_drop_path(drop)),"/run/user/1000/systemd/user/plasma-kwin_wayland.service.d/99-unityqt-window-drag.conf")
        self.assertNotEqual(route.DROP_BYTES,route.KWIN_DROP_BYTES)
    def tree(self,tmp,payload=b"plugin"):
        root=pathlib.Path(tmp)
        so=root/"kwin-plugins/kwin/plugins/unityqt-window-drag.so"
        so.parent.mkdir(parents=True); so.write_bytes(payload)
        manifest=root/"kwin-plugin.json"
        manifest.write_text(route.json.dumps({"sha256":route.hashlib.sha256(b"plugin").hexdigest(),"packages":{"kwin-wayland":"4:6.7.5-0ubuntu1"}}))
        return patch.multiple(route,KWIN_PLUGINS=root/"kwin-plugins",KWIN_PLUGIN=so,KWIN_MANIFEST=manifest,secure=lambda p,d:True)
    def systemd(self,dropins="",env="",manager="PATH=/usr/bin"):
        def ctl(*a):
            if a==("show-environment",): return manager
            return {"FragmentPath":"/usr/lib/systemd/user/plasma-kwin_wayland.service","DropInPaths":dropins,"Environment":env}[a[3]]
        return patch.object(route,"ctl",side_effect=ctl)
    def test_ready_and_refusals(self):
        with tempfile.TemporaryDirectory() as tmp:
            with patch.multiple(route,KWIN_PLUGIN=pathlib.Path(tmp)/"none.so",KWIN_MANIFEST=pathlib.Path(tmp)/"none.json"):
                self.assertEqual(route.kwin_drag_ready(),"not-installed")
        cases=[({},{},"4:6.7.5-0ubuntu1",None),
               ({},{},"4:6.7.6-0ubuntu1","kwin-version-changed:kwin-wayland"),
               ({"QT_PLUGIN_PATH":"/x"},{},"4:6.7.5-0ubuntu1","login-qt-plugin-path-set"),
               ({},{"manager":"QT_PLUGIN_PATH=/x"},"4:6.7.5-0ubuntu1","manager-qt-plugin-path-set"),
               ({},{"dropins":"/etc/x.conf"},"4:6.7.5-0ubuntu1","existing-kwin-drop-ins"),
               ({},{"env":"QT_PLUGIN_PATH=/y"},"4:6.7.5-0ubuntu1","kwin-unit-qt-plugin-path-set")]
        for env,sd,version,want in cases:
            with tempfile.TemporaryDirectory() as tmp, self.tree(tmp), self.systemd(**sd), patch.object(route,"command",return_value=version), patch.dict(os.environ,env,clear=True):
                self.assertEqual(route.kwin_drag_ready(),want)
        with tempfile.TemporaryDirectory() as tmp, self.tree(tmp,b"other"), self.systemd(), patch.object(route,"command",return_value="4:6.7.5-0ubuntu1"), patch.dict(os.environ,{},clear=True):
            self.assertEqual(route.kwin_drag_ready(),"plugin-hash-mismatch")
        with tempfile.TemporaryDirectory() as tmp, self.tree(tmp), self.systemd(), patch.dict(os.environ,{},clear=True):
            (pathlib.Path(tmp)/"kwin-plugins/kwin/plugins/extra.so").write_bytes(b"x")
            self.assertEqual(route.kwin_drag_ready(),"foreign-plugin-content")
        with tempfile.TemporaryDirectory() as tmp, self.tree(tmp), patch.object(route,"secure",return_value=False):
            self.assertEqual(route.kwin_drag_ready(),"unsafe-plugin-directory")
    def test_recovery_removes_both(self):
        with tempfile.TemporaryDirectory() as tmp:
            drop=pathlib.Path(tmp)/"user/plasma-plasmashell.service.d/99-unityqt-session.conf"
            kdrop=route.kwin_drop_path(drop)
            for p,b in ((drop,route.DROP_BYTES),(kdrop,route.KWIN_DROP_BYTES)):
                p.parent.mkdir(parents=True); p.write_bytes(b)
            with patch.object(route,"read_route",return_value={}), patch.object(route,"valid_route",return_value=True), patch.object(route,"ctl") as ctl:
                with self.assertRaises(RuntimeError): route.recover_stale(None,drop)
                self.assertTrue(kdrop.exists())
            kdrop.write_bytes(b"foreign")
            with patch.object(route,"read_route",return_value={}), patch.object(route,"valid_route",return_value=False), patch.object(route,"ctl"):
                with self.assertRaises(RuntimeError): route.recover_stale(None,drop)
                self.assertTrue(drop.exists())
            kdrop.write_bytes(route.KWIN_DROP_BYTES)
            drop.unlink()
            with patch.object(route,"read_route",return_value={}), patch.object(route,"valid_route",return_value=False), patch.object(route,"ctl") as ctl:
                route.recover_stale(None,drop)
                self.assertFalse(kdrop.exists())
                ctl.assert_called_once_with("daemon-reload")
    def run_login(self,tmp,ready,effective=True):
        state=pathlib.Path(tmp)/"state"
        drop=pathlib.Path(tmp)/"systemd/user/plasma-plasmashell.service.d/99-unityqt-session.conf"
        kdrop=route.kwin_drop_path(drop)
        seen={}
        def prop(key):
            return {"DropInPaths":str(drop),"Type":"exec","BusName":"org.unityqt.Shell",
                    "ExecStart":"argv[]="+str(route.ROOT/"start-session")+" --shell ;"}.get(key,"")
        def ctl(*a):
            if a[:1]==("show",) and a[3]=="ActiveState": return "inactive"
            return ""
        class Proc:
            def __init__(self,argv):
                seen["argv"]=argv; seen["shell"]=drop.exists(); seen["kwin"]=kdrop.exists()
            def wait(self): return 0
            def poll(self): return 0
        env={"DESKTOP_SESSION":"unityqt-standalone","XDG_SESSION_ID":"c1","XDG_CONFIG_HOME":tmp}
        with patch.object(route,"paths",return_value=(state,drop)), patch.object(route,"original_command",return_value=route.STOCK), \
             patch.object(route,"payload_check"), patch.object(route,"command",side_effect=lambda *a:"wayland" if "Type" in a else "%d"%os.getuid()), \
             patch.object(route,"ctl",side_effect=ctl), patch.object(route,"prop",side_effect=prop), patch.object(route,"kwin_drag_ready",return_value=ready), \
             patch.object(route,"kwin_drag_active",return_value=effective), patch.object(route.subprocess,"Popen",Proc), patch.object(route.signal,"signal"), \
             patch.dict(os.environ,env,clear=True):
            self.assertEqual(route.login(),0)
        self.assertFalse(drop.exists()); self.assertFalse(kdrop.exists())
        return seen
    def test_login_lifecycle(self):
        with tempfile.TemporaryDirectory() as tmp:
            seen=self.run_login(tmp,None)
            self.assertEqual(seen,{"argv":["/usr/bin/startplasma-wayland"],"shell":True,"kwin":True})
        with tempfile.TemporaryDirectory() as tmp:
            self.assertEqual(self.run_login(tmp,"not-installed")["kwin"],False)
        with tempfile.TemporaryDirectory() as tmp:
            seen=self.run_login(tmp,None,effective=False)
            self.assertEqual((seen["shell"],seen["kwin"]),(True,False))

if __name__=="__main__": unittest.main(verbosity=2)
