#!/usr/bin/env python3
"""Root-owned staged UnityQt runtime transaction. Does not control services."""
import hashlib,json,os,pathlib,shutil,subprocess,sys,time
ROOT=pathlib.Path("/usr/local/share/unityqt-standalone")
TX=ROOT.parent/".unityqt-live-transaction"
MARKER="UnityQt standalone experimental registration v1\n"
def require(ok,msg):
    if not ok: raise RuntimeError(msg)
def owned(p):
    require(p.is_dir() and not p.is_symlink() and p.stat().st_uid==0,"Unsafe installation "+str(p))
    require((p/".unityqt-owned").read_text()==MARKER,"Unknown installation "+str(p))
def exists(p): return p.exists() or p.is_symlink()
def sha(p): return hashlib.sha256(p.read_bytes()).hexdigest()
def inventory(p):
    out={}
    require(p.is_dir() and not p.is_symlink(),"Invalid staged root")
    for f in p.rglob("*"):
        require(not f.is_symlink() and (f.is_file() or f.is_dir()),"Foreign object "+str(f))
        if f.is_file(): out[str(f.relative_to(p))]=sha(f)
    return out
def transaction():
    require(TX.is_dir() and not TX.is_symlink() and TX.stat().st_uid==0,"No owned transaction")
    require((TX/"marker").read_text()=="UnityQt live transaction v1\n","Unknown transaction")
def prepare(payload,manifest):
    owned(ROOT)
    require(not exists(TX),"Existing live transaction: recover first")
    expected=json.loads(manifest.read_text())
    require(inventory(payload)==expected,"Staged manifest mismatch")
    for name in ("start-session","login-session.desktop","org.unityqt.shell.desktop","versions.json"):
        require((payload/name).read_bytes()==(ROOT/name).read_bytes(),"Login/dependencies changed; separate login maintenance required: "+name)
    for n,v in json.loads((payload/"versions.json").read_text()).items():
        installed=subprocess.check_output(["dpkg-query","-W","-f=${Version}",n],text=True).strip()
        require(installed==v,"Installed version changed: "+n)
    TX.mkdir(mode=0o700)
    (TX/"marker").write_text("UnityQt live transaction v1\n")
    try:
        copied=TX/"staged"
        shutil.copytree(payload,copied,symlinks=True)
        require(inventory(copied)==expected,"Copied payload mismatch")
        new=TX/"candidate"
        shutil.copytree(ROOT,new,symlinks=True)
        inventory(new)
        for name in ("panel","launcher","licenses"):
            if (new/name).exists(): shutil.rmtree(new/name)
            shutil.copytree(copied/name,new/name)
            for f in [new/name,*list((new/name).rglob("*"))]:
                f.chmod(0o755 if f.is_dir() else 0o644)
        for name in ("unityqt-shell","revision"):
            shutil.copyfile(copied/name,new/name)
            (new/name).chmod(0o755 if name=="unityqt-shell" else 0o644)
        # Retain registration, audit script, login route and installed settings.
        require(sha(new/"unityqt-shell")==expected["unityqt-shell"],"Executable mismatch")
        owned(new)
        shutil.rmtree(copied)
        print("Prepared", (new/"revision").read_text().strip(),flush=True)
    except BaseException:
        shutil.rmtree(TX)
        raise
def switch():
    transaction();owned(ROOT);owned(TX/"candidate")
    require(not exists(TX/"previous"),"Already switched")
    ROOT.rename(TX/"previous")
    try: (TX/"candidate").rename(ROOT)
    except BaseException:
        (TX/"previous").rename(ROOT);raise
def rollback():
    transaction()
    if exists(TX/"previous"):
        owned(TX/"previous")
        if exists(ROOT):
            owned(ROOT);ROOT.rename(TX/"failed")
        try: (TX/"previous").rename(ROOT)
        except BaseException:
            if exists(TX/"failed"): (TX/"failed").rename(ROOT)
            raise
    else: owned(ROOT)
    shutil.rmtree(TX)
    print("Previous runtime restored")
def finish():
    transaction();owned(ROOT);owned(TX/"previous")
    backup=ROOT.parent/(".unityqt-live-previous-"+str(time.time_ns()))
    (TX/"previous").rename(backup)
    shutil.rmtree(TX)
    print("Previous runtime retained:",backup)
def main():
    require(os.geteuid()==0,"Explicit sudo required")
    if len(sys.argv)==4 and sys.argv[1]=="prepare":
        prepare(pathlib.Path(sys.argv[2]),pathlib.Path(sys.argv[3]))
        return
    require(len(sys.argv)==2 and sys.argv[1] in ("switch","rollback","finish"),"Invalid operation")
    {"switch":switch,"rollback":rollback,"finish":finish}[sys.argv[1]]()
if __name__=="__main__":
    try: main()
    except (OSError,RuntimeError,ValueError,subprocess.SubprocessError) as e:
        print("UnityQt transaction:",e,file=sys.stderr);sys.exit(1)
