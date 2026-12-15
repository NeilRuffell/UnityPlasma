#!/usr/bin/env python3
"""Register only the independently staged and audited UnityQt experimental session."""
import fcntl, hashlib, json, os, pathlib, shutil, subprocess, sys, tempfile

ROOT=pathlib.Path("/usr/local/share/unityqt-standalone")
ENTRY=pathlib.Path("/usr/share/wayland-sessions/unityqt-standalone.desktop")
PROTOCOL=pathlib.Path("/usr/local/share/applications/org.unityqt.shell.desktop")
MARKER="UnityQt standalone experimental registration v1\n"
REVISION="f85451c96155fc00601b171506c78e213b740a9f"
MANIFEST_SHA="9c5a2055889f9c0ef52b571ec58083a05745cea7c0dbfaa5a2bb7c924696dcb0"
HELPER="/usr/lib/x86_64-linux-gnu/libexec/plasma-dbus-run-session-if-needed"

def require(ok, msg):
    if not ok: raise RuntimeError(msg)

def exists(p): return p.exists() or p.is_symlink()
def sha(p): return hashlib.sha256(p.read_bytes()).hexdigest()

def inactive():
    for r in pathlib.Path("/run/user").glob("[0-9]*"):
        p=r/"systemd/user/plasma-plasmashell.service.d/99-unityqt-session.conf"
        require(not exists(p),"UnityQt route exists; log out or recover the owned route first")
        lock=r/"unityqt-standalone/login.lock"
        if exists(lock):
            require(lock.is_file() and not lock.is_symlink(),"Unsafe route lock")
            with lock.open("r") as f:
                try: fcntl.flock(f,fcntl.LOCK_EX|fcntl.LOCK_NB)
                except BlockingIOError: raise RuntimeError("UnityQt active")

def verify_tree(p, manifest):
    require(p.is_dir() and not p.is_symlink(),"Invalid payload root")
    actual={}
    for f in p.rglob("*"):
        require(not f.is_symlink() and (f.is_file() or f.is_dir()),"Non-regular payload: "+str(f))
        if f.is_file(): actual[str(f.relative_to(p))]=sha(f)
    require(actual==manifest,"Payload differs from qualified manifest")
    require((p/"revision").read_text().strip()==REVISION,"Wrong staged revision")
    for n,v in json.loads((p/"versions.json").read_text()).items():
        actual=subprocess.check_output(["dpkg-query","-W","-f=${Version}",n],text=True).strip()
        require(actual==v,"Installed dependency changed: "+n)

def owned():
    require(ROOT.is_dir() and not ROOT.is_symlink() and ROOT.stat().st_uid==0,"Foreign installation")
    marker=ROOT/".unityqt-owned"
    require(marker.is_file() and not marker.is_symlink() and marker.read_text()==MARKER,"Unknown registration")
    for ext,name in ((ENTRY,"login-session.desktop"),(PROTOCOL,"org.unityqt.shell.desktop")):
        require(ext.is_file() and not ext.is_symlink() and ext.stat().st_uid==0 and ext.read_bytes()==(ROOT/name).read_bytes(),"Foreign or changed registration: "+str(ext))

def write_exclusive(p,src):
    fd=os.open(p,os.O_WRONLY|os.O_CREAT|os.O_EXCL|os.O_NOFOLLOW,0o644)
    try:
        with os.fdopen(fd,"wb") as f:
            os.fchmod(f.fileno(),0o644)
            f.write(src.read_bytes())
    except BaseException:
        p.unlink()
        raise

def main():
    require(os.geteuid()==0,"Explicit sudo required for registration")
    require(len(sys.argv) in (2,4),"Usage: register-standalone.py install PAYLOAD MANIFEST | remove")
    op=sys.argv[1]
    require((op=="install" and len(sys.argv)==4) or (op=="remove" and len(sys.argv)==2),"Invalid operation")
    inactive()
    if op=="remove":
        owned()
        ENTRY.unlink()
        PROTOCOL.unlink()
        shutil.rmtree(ROOT)
        print("UnityQt registration removed; legacy session and user files preserved.")
        return
    require(not any(exists(p) for p in (ROOT,ENTRY,PROTOCOL)),"Existing registration; refusing replacement")
    stock=pathlib.Path("/usr/share/wayland-sessions/plasma.desktop")
    require("Exec="+HELPER+" /usr/bin/startplasma-wayland" in stock.read_text().splitlines(),"Stock login changed")
    require(os.access(HELPER,os.X_OK),"Missing stock login helper")
    payload=pathlib.Path(sys.argv[2]).resolve(strict=True)
    manifest_file=pathlib.Path(sys.argv[3])
    raw=manifest_file.read_bytes()
    require(hashlib.sha256(raw).hexdigest()==MANIFEST_SHA,"Manifest is not the accepted staging evidence")
    manifest=json.loads(raw)
    verify_tree(payload,manifest)
    ROOT.parent.mkdir(parents=True,exist_ok=True)
    PROTOCOL.parent.mkdir(parents=True,exist_ok=True)
    with tempfile.TemporaryDirectory(prefix=".unityqt-",dir=ROOT.parent) as tmp:
        new=pathlib.Path(tmp)/"new"
        shutil.copytree(payload,new,symlinks=True)
        verify_tree(new,manifest)
        for p in [new,*new.rglob("*")]:
            p.chmod(0o755 if p.is_dir() else 0o644)
        for name in ("unityqt-shell","start-session"): (new/name).chmod(0o755)
        audit=pathlib.Path(__file__).resolve().parents[1]/"standalone/session-check.sh"
        shutil.copyfile(audit,new/"session-check.sh")
        (new/"session-check.sh").chmod(0o755)
        (new/".unityqt-owned").write_text(MARKER)
        created=[]
        try:
            new.rename(ROOT)
            created.append(ROOT)
            write_exclusive(PROTOCOL,ROOT/"org.unityqt.shell.desktop")
            created.append(PROTOCOL)
            write_exclusive(ENTRY,ROOT/"login-session.desktop")
            created.append(ENTRY)
        except BaseException:
            for p in reversed(created):
                if p==ROOT: shutil.rmtree(p)
                else: p.unlink()
            raise
    print("Registered UnityQt (Wayland, Standalone Experimental), revision",REVISION)
    print("No service or session restarted. Legacy UnityPlasma and stock Plasma unchanged.")

if __name__=="__main__":
    try:
        with open("/run/lock/unityqt-standalone-register.lock","a") as lock:
            fcntl.flock(lock,fcntl.LOCK_EX)
            main()
    except (RuntimeError,OSError,ValueError,subprocess.SubprocessError) as e:
        print("UnityQt registration:",e,file=sys.stderr)
        sys.exit(1)
