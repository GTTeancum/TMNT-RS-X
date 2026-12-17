#!/usr/bin/env python3
"""Exercise the Xbox launch preflight using synthetic menu and map headers."""
import os
from pathlib import Path
import shlex
import struct
import subprocess
import tempfile

root = Path(__file__).resolve().parents[2]
with tempfile.TemporaryDirectory() as tmp:
    tmp = Path(tmp)
    runner = tmp / "runner.c"
    runner.write_text("""
#include "install-check.h"
#include <stdio.h>
int main(int argc, char **argv) {
    if (argc != 2) return 99;
    const char *file;
    int status = tmnxCheckInstall(argv[1], &file);
    if (file) puts(file);
    return status;
}
""")
    exe = tmp / "check"
    subprocess.run([*shlex.split(os.environ.get("CC", "cc")), "-std=c11", "-Wall",
                    "-Wextra", "-Werror", "-I" + str(root / "include"),
                    "-I" + str(root / "xbox/src"), str(runner),
                    str(root / "xbox/src/install-check.c"), "-o", str(exe)], check=True)

    def check(code, path=""):
        result = subprocess.run([exe, str(tmp / "TMN3DS") + "/"],
                                capture_output=True, text=True, check=False)
        assert (result.returncode, result.stdout.strip()) == (code, path), result

    front, menu, character, world, waypoints, world_menu = [tmp / "TMN3DS" / name for name in (
        "menu/Frontend.txt", "menu/MainMenu.mnu", "menu/CharacterSelect.mnu", "stage/WorldMap.stg",
        "worldmap.txt", "menu/WorldMap.mnu")]
    check(1, "menu/Frontend.txt")
    front.parent.mkdir(parents=True)
    world.parent.mkdir()
    front.write_text("not converted data\n")
    check(2, "menu/Frontend.txt")
    front.write_text("string\tTest\tHello\ncharacter\tTest\tTest\n")
    check(1, "menu/MainMenu.mnu")
    menu.write_bytes(b"TMNU" + struct.pack("<I", 0xffffffff) + bytes(252))
    check(2, "menu/MainMenu.mnu")
    valid_menu = b"TMNU" + struct.pack("<I", 1) + bytes(252)
    menu.write_bytes(valid_menu)
    check(1, "menu/CharacterSelect.mnu")
    character.write_bytes(valid_menu)
    check(1, "stage/WorldMap.stg")
    world.write_bytes(b"TSTG" + struct.pack("<HH", 4, 3) + bytes(56))
    check(2, "stage/WorldMap.stg")
    # The upper two bytes are the sheet count, not part of the version.
    world.write_bytes(b"TSTG" + struct.pack("<HH", 5, 3) + bytes(56))
    valid_waypoints = "W\tL\tStage01" + "\t-" * 13 + "\n"
    waypoints.write_text(valid_waypoints)
    world_menu.write_bytes(valid_menu)
    check(0)
    waypoints.unlink()
    check(1, "worldmap.txt")
    # A truncated record and another record's tabs cannot combine.
    waypoints.write_text("W\tL\tStage01\n" + "T" + "\t-" * 20 + "\n")
    check(2, "worldmap.txt")
    waypoints.write_text(valid_waypoints.rstrip("\n"))
    world_menu.unlink()
    check(1, "menu/WorldMap.mnu")
    world_menu.write_bytes(b"TMNU" + struct.pack("<I", 1) + bytes(251))
    check(2, "menu/WorldMap.mnu")
    world_menu.write_bytes(valid_menu)
    check(0)
print("Install preflight: clean, missing, invalid, truncated/count, and version cases passed.")
