#!/usr/bin/env bash
# Read-only /proc performance sample, with temporary native Dash open/close.
set -euo pipefail
cd "$(dirname "$0")"
unit=plasma-plasmashell.service
[[ -f "$XDG_RUNTIME_DIR/systemd/user/$unit.d/99-unityqt-session.conf" ]]
mkdir -p evidence
dir=$(mktemp -d "$PWD/evidence/standalone-performance-XXXXXXXX")
archive="$HOME/unityplasma-${dir##*/}.zip"
finish() {
    rc=$?
    trap - EXIT
    printf '%s\n' "$rc" > "$dir/exit-status.txt"
    python3 - "$dir" "$archive" <<'PY'
import pathlib,sys,zipfile
with zipfile.ZipFile(sys.argv[2],"x",compression=zipfile.ZIP_DEFLATED) as z:
    for p in sorted(pathlib.Path(sys.argv[1]).iterdir()):
        if p.is_file(): z.write(p,p.name)
PY
    echo "Evidence: $archive"
    exit "$rc"
}
trap finish EXIT
read -r -p 'Close Dash if open, then press Enter. Leave the desktop idle for approximately 25 seconds: ' _
python3 - "$dir" <<'PY'
import collections,json,os,pathlib,re,subprocess,sys,time
out=pathlib.Path(sys.argv[1])
unit="plasma-plasmashell.service"
def command(*args):
    return subprocess.check_output(args,text=True).strip()
def show(service,property):
    return command("systemctl","--user","show",service,"-p",property,"--value")
def toggle():
    if command("busctl","--user","call","org.unityqt.Shell","/Shell","org.unityqt.Shell","ToggleDash")!="b true":
        raise RuntimeError("Dash toggle not accepted")
inv=show(unit,"InvocationID")
pids={"shell":int(show(unit,"MainPID")),"kwin":int(show("plasma-kwin_wayland.service","MainPID"))}
assert min(pids.values())>0
hz=os.sysconf("SC_CLK_TCK")
def proc(pid):
    base=pathlib.Path("/proc")/str(pid)
    # comm may include spaces/parentheses; fields after final ')' start at field 3.
    f=(base/"stat").read_text().rsplit(")",1)[1].split()
    memory={}
    try:
        for line in (base/"smaps_rollup").read_text().splitlines():
            m=re.fullmatch(r"(Rss|Pss|Private_Clean|Private_Dirty):\s+(\d+) kB",line)
            if m: memory[m[1]]=int(m[2])
    except (OSError,PermissionError):
        for line in (base/"status").read_text().splitlines():
            m=re.fullmatch(r"VmRSS:\s+(\d+) kB",line)
            if m: memory["Rss"]=int(m[1])
    return {"ticks":int(f[11])+int(f[12]),"start_ticks":int(f[19]),"memory_kib":memory}
def snapshot():
    return {name:proc(pid) for name,pid in pids.items()}
def sample(label):
    print("Sampling",label,flush=True)
    begin_time=time.monotonic()
    begin_epoch=time.time()
    before=snapshot()
    time.sleep(10)
    after=snapshot()
    elapsed=time.monotonic()-begin_time
    end_epoch=time.time()
    results={}
    for name in pids:
        a,b=before[name],after[name]
        assert a["start_ticks"]==b["start_ticks"], "Process identity changed"
        results[name]={"pid":pids[name],"cpu_percent_one_core":round((b["ticks"]-a["ticks"])/hz/elapsed*100,2),
                       "memory_before_kib":a["memory_kib"],"memory_after_kib":b["memory_kib"]}
    # Count only known log categories; never include journal payloads, app or file names.
    logs=subprocess.run(["journalctl","--user","--no-pager","-o","cat","_SYSTEMD_INVOCATION_ID="+inv,
                         "--since=@"+str(int(begin_epoch)),"--until=@"+str(int(end_epoch)+1)],
                         text=True,capture_output=True,check=False)
    markers=collections.Counter()
    if logs.returncode==0:
        for line in logs.stdout.splitlines():
            m=re.search(r"\bUNITYQT_([A-Z_]+)\b",line)
            if m: markers[m[1]]+=1
    return {"duration_s":round(elapsed,3),"processes":results,
            "journal_available":logs.returncode==0,"shell_log_marker_counts":dict(markers)}
report={"installed_revision":pathlib.Path("/usr/local/share/unityqt-standalone/revision").read_text().strip(),
        "logical_processors":os.cpu_count(),"samples":{}}
report["samples"]["idle"]=sample("idle")
toggle()
try:
    time.sleep(2)
    report["samples"]["dash_visible"]=sample("Dash open")
finally:
    toggle()
assert show(unit,"InvocationID")==inv
assert int(show(unit,"MainPID"))==pids["shell"]
assert int(show("plasma-kwin_wayland.service","MainPID"))==pids["kwin"]
(out/"performance.json").write_text(json.dumps(report,indent=2)+"\n")
for label,row in report["samples"].items():
    for name,p in row["processes"].items():
        m=p["memory_after_kib"]
        print(f"{label}: {name} CPU {p['cpu_percent_one_core']:.2f}% of one core; RSS {m.get('Rss','unknown')} KiB; PSS {m.get('Pss','unknown')} KiB")
print("PASS: sampled same running shell and KWin; no stock Plasma or GPU comparison.")
PY
