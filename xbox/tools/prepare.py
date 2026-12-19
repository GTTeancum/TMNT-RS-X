#!/usr/bin/env python3
"""Stage the pinned, shared TMN3DS sources for Xbox without altering the checkout."""
import argparse
import hashlib
from pathlib import Path, PurePosixPath
import os
import subprocess
import tempfile

XBOX = Path(__file__).resolve().parents[1]
SKIP = {"libctru_apt.c", "crash.c", "drawcall.c", "pal.c"}
STAGE_COMPOSITION = "TMNX recovered composition v6: direct IGR and frame optimization"

def source_files(root):
    rows = []
    for line in (XBOX / "patches/engine.sha256").read_text().splitlines():
        sha, name = line.split("  ", 1)
        rel = PurePosixPath(name)
        if rel.is_absolute() or ".." in rel.parts or rel.parts[0] not in ("source","include"):
            raise SystemExit(f"Invalid source manifest path: {name}")
        p = root / rel
        if p.is_symlink() or not p.is_file() or hashlib.sha256(p.read_bytes()).hexdigest() != sha:
            raise SystemExit(f"Shared engine source changed or is missing: {rel}. Review and update the Xbox patch before building.")
        rows.append((rel,p))
    if len(rows) != 171 or len(set(n for n,p in rows)) != 171:
        raise SystemExit("Incomplete upstream source manifest")
    actual = {p.relative_to(root).as_posix() for d in ("source","include")
              for p in (root / d).rglob("*") if p.is_file() and p.suffix in (".c",".h",".inl",".pica")}
    if actual != {n.as_posix() for n,p in rows}:
        raise SystemExit("Unexpected shared engine files. Review them before rebasing the port.")
    return rows

def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--root", type=Path, default=XBOX.parent, help="checkout containing source/ and include/")
    p.add_argument("--stage", type=Path, help="output directory for patched sources (default: verify only)")
    p.add_argument("--local-coop", action="store_true", help="apply the separate, opt-in Xbox local-play overlay")
    a=p.parse_args()
    rows=source_files(a.root.resolve())
    with tempfile.TemporaryDirectory(prefix="tmnt-engine-") as tmp:
        stage=Path(tmp)
        for rel, src in rows:
            q=stage / rel; q.parent.mkdir(parents=True, exist_ok=True); q.write_bytes(src.read_bytes())
        subprocess.run(["patch","--batch","--fuzz=0","--forward","-s","-p1","-i",str(XBOX / "patches/engine-platform.patch")],cwd=stage,check=True)
        subprocess.run(["patch","--batch","--fuzz=0","--forward","-s","-p1","-i",str(XBOX / "patches/assets-zip.patch")],cwd=stage,check=True)
        subprocess.run(["patch","--batch","--fuzz=0","--forward","-s","-p1","-i",str(XBOX / "patches/save-exit-receipt.patch")],cwd=stage,check=True)
        if a.local_coop:
            subprocess.run(["patch","--batch","--fuzz=0","--forward","-s","-p1","-i",
                            str(XBOX / "patches/local-coop.patch")],cwd=stage,check=True)
        subprocess.run(["patch","--batch","--fuzz=0","--forward","-s","-p1","-i",str(XBOX / "patches/frame-trace.patch")],cwd=stage,check=True)
        subprocess.run(["patch","--batch","--fuzz=0","--forward","-s","-p1","-i",str(XBOX / "patches/igr-active.patch")],cwd=stage,check=True)
        subprocess.run(["patch","--batch","--fuzz=0","--forward","-s","-p1","-i",str(XBOX / "patches/stage-stable-merge.patch")],cwd=stage,check=True)
        sources=sorted(q for q in (stage / "source").glob("*.c") if q.name not in SKIP)
        if len(sources)!=60: raise SystemExit(f"Expected 60 shared translation units; got {len(sources)}")
        if a.stage:
            out=a.stage.resolve()
            originals = {a.root.resolve() / d for d in ("source", "include")}
            if out == a.root.resolve() or any(q == out or q in out.parents for q in originals):
                raise SystemExit("Refusing to overwrite original sources")
            # Carry only allowlisted files across; never delete anything outside this tree.
            marker=out/".tmnt-xbox-stage"
            if out.exists() and any(out.iterdir()) and (not marker.is_file() or marker.is_symlink()):
                raise SystemExit("Output directory already contains unrelated files")
            out.mkdir(parents=True,exist_ok=True)
            # Until all files below publish, the linker must reject this stage.
            marker.write_text("TMNT-RS-X stage update in progress\n")
            for rel,unused in rows:
                q=out / rel
                if q.is_symlink() or q.parent.resolve()!=out.joinpath(*rel.parts[:-1]):
                    raise SystemExit(f"Unsafe output path: {q}")
                q.parent.mkdir(parents=True,exist_ok=True)
                b=(stage/rel).read_bytes()
                if not q.is_file() or q.read_bytes()!=b: q.write_bytes(b)
            marker.write_text("TMNT-RS-X staged engine" + (" local co-op" if a.local_coop else "") + "\n" + STAGE_COMPOSITION + "\n")
    print("Verified 171 original engine sources/headers, Xbox platform, asset, exit-receipt, frame-trace, direct IGR and stable stage merge source patches, and 60 shared C units." +
          (" Local co-op overlay included." if a.local_coop else ""))
if __name__=="__main__": main()
