#!/usr/bin/env python3
"""Stage a reversible, separate Xbox platform experiment. Never edit source,
build a binary, start an emulator, access game files, or write to git."""
import argparse
import hashlib
from pathlib import Path
import shutil
import subprocess

HERE = Path(__file__).resolve().parent

def digest(p):
    return hashlib.sha256(p.read_bytes()).hexdigest()

def stage(game, dest, mode):
    platform = game / "xbox"
    for check, fingerprint in PINS.items():
        p = platform / check
        if not p.is_file() or p.resolve() != p:
            raise ValueError(f"missing or linked source: {check}")
        if digest(p) != fingerprint:
            raise ValueError(f"unsupported CPU renderer revision: {check}")
    if dest.exists() or dest.is_symlink() or not dest.parent.is_dir() or dest.is_relative_to(game):
        raise ValueError("use an absent sibling staging directory outside the checkout")
    entries = []
    for part in ("compat", "include", "patches", "render", "sound", "src", "tools"):
        src = platform / part
        if not src.is_dir() or src.resolve() != src:
            raise ValueError(f"linked or missing platform directory: {part}")
        for p in sorted(src.rglob("*")):
            if p.resolve() != p:
                raise ValueError("platform tree contains a linked path")
            if p.is_file():
                entries.append(p)
    entries += [platform / "Makefile"]
    for p in entries:
        if p.resolve() != p or (p.name != "Makefile" and p.suffix not in TEXT):
            raise ValueError(f"not platform source text: {p.relative_to(platform)}")
        b = p.read_bytes()
        if len(b) > (1 << 20) or b"\x00" in b:
            raise ValueError("refusing to copy a non-source file")
        b.decode("utf-8")
    # The complete new directory is isolated even if the build is interrupted.
    dest.mkdir(mode=0o700)
    for p in entries:
        q = dest / p.relative_to(platform)
        q.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(p, q)
    if mode == "enabled":
        subprocess.run(["patch", "--batch", "--forward", "--fuzz=0", "-p1",
                        "-i", str(HERE / "enable.patch")], cwd=dest, check=True)
        header = dest / "render/packed-span.inl"
        with header.open("xb") as f:
            f.write((HERE / header.name).read_bytes())
        build = dest / "tools/build.sh"
        text = build.read_text()
        token = "-DTMNX_DEPTH_LANES -c"
        if text.count(token) != 1:
            raise ValueError("ambiguous renderer-only option; not modifying other build flags")
        build.write_text(text.replace(token, "-DTMNX_DEPTH_LANES -DTMNX_PACKED_NEAREST_SPANS -c"))
    print(f"Staged {mode} in a separate tree; no binary or guest was created.")

TEXT = frozenset({".h", ".inc", ".inl", ".c", ".py", ".sh", ".md", ".patch", ".sha256"})
PINS = {
    "render/render.c": "074e1837d6432b9ddfbc519320fce951cdc61b03434ecf8626305c4615963c0c",
    "render/lane-kernels.inl": "f94778fbf8a90499a772fef79cf4b83231f4f7f85e04b60917e355c7d94db66c",
    "render/scanline.inl": "6d8c218d758bd38fad5a85ad88459dada08048d9abb7a104d82e932971a0db94",
    "render/sample.h": "30348a786e30cbb9fadf149238e55fa874f2690b507636a5b599946352b1d887",
    "tools/build.sh": "0aaca4e40f0f87e031e8ca9fddfdb10cff517d1b29e4f9ede538b598d123c40c",
    "render/rows.h": "a2f6dcadbf3f36de11fa0095df2ec20eb0c9555fa732d8aed1509cbff40b04a3",
    "render/textures.c": "e2fdfcb655997baf49f9ef81e8909845616c202c5502d7661154b0e0856e1fc3",
    "render/texel.h": "78bd5b1e35e2a9fc11b4662849f34d604521976e354b82f034ad405da9c6919e",
    "render/target-depth.inl": "50886148ba872d284e348520245fce2ad9d690286a41a23c9b77d6101b181209",
}
def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--game-root", required=True, type=Path)
    p.add_argument("--output", required=True, type=Path)
    p.add_argument("--mode", choices=("baseline", "enabled"), default="baseline")
    a = p.parse_args()
    # Preserve the last segment to reject a pre-existing symlink rather than
    # silently deriving a new destination from a differently named parent.
    dest = a.output.parent.resolve(strict=True) / a.output.name
    stage(a.game_root.resolve(strict=True), dest, a.mode)

if __name__ == "__main__":
    main()
