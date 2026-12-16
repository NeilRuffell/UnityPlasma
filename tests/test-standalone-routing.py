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

if __name__=="__main__": unittest.main(verbosity=2)
