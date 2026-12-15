#!/usr/bin/env python3
"""Stage one opt-in renderer optimization on top of packed-span, outside git.
No binaries, original source files, game data or device are changed."""
import argparse
import hashlib
from pathlib import Path
import subprocess
import sys

HERE = Path(__file__).resolve().parent
PACKED_LANES = "c43a02901c65c5f158c88e6024a5a3980542aa7841b0ba3255cb7ecaf3ed8f3f"
PACKED_HEADER = "af0200e2f1eaa9c0a884dfe4c6d8b62ff8446f1abd5f1100a0a0cb58395cabe7"

def pin(p, expected):
    if not p.is_file() or p.resolve() != p or hashlib.sha256(p.read_bytes()).hexdigest() != expected:
        raise ValueError(f"unsupported packed-span dependency: {p.name}")

def stage(root, dest, mode):
    source = root / "xbox" / "experimental" / "packed-span" / "stage-platform.py"
    if source.resolve() != source or not source.is_file():
        raise ValueError("the reviewed packed-span experiment must be present in the checkout")
    subprocess.run([sys.executable, "-B", str(source), "--game-root", str(root),
                    "--output", str(dest), "--mode", "enabled"], check=True)
    pin(dest / "render" / "lane-kernels.inl", PACKED_LANES)
    pin(dest / "render" / "packed-span.inl", PACKED_HEADER)
    if mode == "rowplan":
        subprocess.run(["patch", "--fuzz=0", "--batch", "--forward", "-p1", "-i",
                        str(HERE / "enable.patch")], cwd=dest, check=True)
        header = dest / "render" / "packed-rowplan.inl"
        with header.open("xb") as f:
            f.write((HERE / header.name).read_bytes())
        build = dest / "tools" / "build.sh"
        text = build.read_text()
        token = "-DTMNX_PACKED_NEAREST_SPANS -c"
        if text.count(token) != 1:
            raise ValueError("the existing renderer-only flag is missing or ambiguous")
        build.write_text(text.replace(token, "-DTMNX_PACKED_NEAREST_SPANS -DTMNX_PACKED_ROWPLAN -c"))
    print(f"Staged {mode} in an isolated directory; no executable or guest was created.")

def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--game-root", type=Path, required=True)
    p.add_argument("--output", type=Path, required=True)
    p.add_argument("--mode", choices=("packed", "rowplan"), default="packed")
    a = p.parse_args()
    dest = a.output.parent.resolve(strict=True) / a.output.name
    stage(a.game_root.resolve(strict=True), dest, a.mode)

if __name__ == "__main__":
    main()
