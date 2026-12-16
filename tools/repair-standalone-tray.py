#!/usr/bin/env python3
import hashlib,os,pathlib,shutil,sys,tempfile
root=pathlib.Path("/usr/local/share/unityqt-standalone")
def require(ok,msg):
    if not ok: raise RuntimeError(msg)
def sha(p): return hashlib.sha256(p.read_bytes()).hexdigest()
def main():
    require(os.geteuid()==0 and len(sys.argv)==2,"Use repair-standalone-tray.sh")
    require(root.is_dir() and not root.is_symlink() and root.stat().st_uid==0,"Unknown installation")
    require((root/".unityqt-owned").read_text()=="UnityQt standalone experimental registration v1\n","Unknown marker")
    dst=root/"unityqt-shell"
    require(dst.is_file() and not dst.is_symlink() and dst.stat().st_uid==0 and sha(dst)==sys.argv[1],"Binary changed before repair")
    src=pathlib.Path(__file__).resolve().parents[1]/"build/standalone/unityqt-shell"
    require(src.is_file() and not src.is_symlink() and src.open("rb").read(4)==b"\x7fELF","Missing build")
    backup=root/".pre-tray-fix"
    require(not backup.exists() and not backup.is_symlink(),"Previous backup exists")
    shutil.copy2(dst,backup)
    with tempfile.TemporaryDirectory(dir=root,prefix=".tray-repair-") as tmp:
        p=pathlib.Path(tmp)/"unityqt-shell";shutil.copyfile(src,p);p.chmod(0o755)
        os.replace(p,dst)
    print("Replaced only UnityQt executable; backup retained")
if __name__=="__main__":
    try: main()
    except (OSError,RuntimeError) as e:
        print("UnityQt:",e,file=sys.stderr);sys.exit(1)
