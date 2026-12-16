#!/usr/bin/env python3
"""Replace only the exact installed failed login wrapper with the qualified syntax correction."""
import hashlib, os, pathlib, sys, tempfile

ROOT=pathlib.Path("/usr/local/share/unityqt-standalone")
OLD="f040f214f83c10cb191504d91ebd6b721578fe5c20478f8c92f82ad716f9851a"
NEW="55694ab93da7ef7c47565bfa7b2d4abc5cb2439799f8ab900d88daf996e72a98"
def require(ok,msg):
    if not ok: raise RuntimeError(msg)
def sha(p): return hashlib.sha256(p.read_bytes()).hexdigest()
def main():
    require(os.geteuid()==0 and len(sys.argv)==1,"Run explicitly with sudo")
    require(ROOT.is_dir() and not ROOT.is_symlink() and ROOT.stat().st_uid==0,"Foreign root")
    marker=ROOT/".unityqt-owned"
    require(marker.is_file() and not marker.is_symlink() and marker.read_text()=="UnityQt standalone experimental registration v1\n","Unknown installation")
    for r in pathlib.Path("/run/user").glob("[0-9]*"):
        drop=r/"systemd/user/plasma-plasmashell.service.d/99-unityqt-session.conf"
        require(not drop.exists() and not drop.is_symlink(),"Standalone route still present; log out before repair")
    dst=ROOT/"start-session"
    require(dst.is_file() and not dst.is_symlink() and dst.stat().st_uid==0,"Unknown installed wrapper")
    require(sha(dst)==OLD,"Installed wrapper does not match the failed candidate")
    src=pathlib.Path(__file__).resolve().parents[1]/"standalone/start-session"
    data=src.read_bytes()
    require(hashlib.sha256(data).hexdigest()==NEW,"Unexpected repair source")
    fd,tmp=tempfile.mkstemp(prefix=".route-repair-",dir=ROOT)
    try:
        with os.fdopen(fd,"wb") as f:
            f.write(data);f.flush();os.fsync(f.fileno());os.fchmod(f.fileno(),0o755)
        os.replace(tmp,dst)
    finally:
        if os.path.exists(tmp): os.unlink(tmp)
    print("Repaired only UnityQt login wrapper; no live session or service changed.")
if __name__=="__main__":
    try: main()
    except (OSError,RuntimeError) as e:
        print("UnityQt:",e,file=sys.stderr);sys.exit(1)
