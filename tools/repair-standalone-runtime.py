#!/usr/bin/env python3
"""Atomically replace only standalone shell and wrapper after confirmed failed live route."""
import hashlib,os,pathlib,shutil,subprocess,sys,tempfile
ROOT=pathlib.Path("/usr/local/share/unityqt-standalone")
OLD={"start-session":"579ff883c188ecbf8c99e7f131f867c4cb03adada9a93a9d42a9bf3b1483a106","unityqt-shell":"3ca5c78ea7be77f13a340ba4273c8e870779553405de2b9a56564fe6a4e2ce2f"}
NEW_ROUTE="4f617717fd7cf8d4498b98b7f4263daebb4868b63f7afc3252a8516b4d7fb994"
def require(ok,msg):
    if not ok: raise RuntimeError(msg)
def sha(p): return hashlib.sha256(p.read_bytes()).hexdigest()
def main():
    require(os.geteuid()==0 and len(sys.argv)==1,"Use live repair command")
    require(ROOT.is_dir() and not ROOT.is_symlink() and ROOT.stat().st_uid==0,"Foreign root")
    require((ROOT/".unityqt-owned").read_text()=="UnityQt standalone experimental registration v1\n","Foreign installation")
    for n,h in OLD.items():
        p=ROOT/n
        require(p.is_file() and not p.is_symlink() and p.stat().st_uid==0 and sha(p)==h,"Unexpected installed "+n)
    src=pathlib.Path(__file__).resolve().parents[1]
    route=src/"standalone/start-session"
    exe=src/"build/standalone/unityqt-shell"
    require(sha(route)==NEW_ROUTE,"Unexpected new route")
    require(exe.is_file() and not exe.is_symlink() and exe.open("rb").read(4)==b"\x7fELF","Missing built executable")
    backup=ROOT/".pre-argument-fix"
    require(not backup.exists() and not backup.is_symlink(),"Backup already exists")
    backup.mkdir(mode=0o700)
    for n in OLD: shutil.copy2(ROOT/n,backup/n)
    try:
        with tempfile.TemporaryDirectory(dir=ROOT,prefix=".runtime-repair-") as tmp:
            tmp=pathlib.Path(tmp)
            for original,name in ((route,"start-session"),(exe,"unityqt-shell")):
                p=tmp/name
                shutil.copyfile(original,p)
                p.chmod(0o755)
            require(sha(tmp/"start-session")==NEW_ROUTE,"Route changed during copy")
            for n in OLD: os.replace(tmp/n,ROOT/n)
    except BaseException:
        for n in OLD: shutil.copy2(backup/n,ROOT/n)
        raise
    print("Installed repaired standalone runtime; previous files retained in",backup)
if __name__=="__main__":
    try: main()
    except (OSError,RuntimeError) as e:
        print("UnityQt:",e,file=sys.stderr);sys.exit(1)
