#!/usr/bin/env python3
"""Run the pinned, staged video selector/init with mocked Xbox hardware calls."""
import os
from pathlib import Path
import re
import shlex
import subprocess
import sys
import tempfile


xbox = Path(__file__).resolve().parents[1]
sdk = Path(sys.argv[1]).resolve()
with tempfile.TemporaryDirectory(prefix="tmnx-video-hal-") as raw:
    tmp = Path(raw)
    staged = tmp / "hal_single_scanout.c"
    subprocess.run([sys.executable, str(xbox / "tools/stage-sdk-video.py"),
                    str(sdk / "lib/hal/video.c"), str(staged)], check=True)
    s = staged.read_text()

    def part(first, last):
        start = s.index(first)
        return s[start:s.index(last, start)]

    # Keep the mode table, encoder query, timing switch and init function
    # verbatim. Exclude unrelated interrupt and unmockable MMIO routines.
    c = part("// Defines for video regions", "static unsigned char*")
    c += part("typedef struct _VIDEO_MODE_SETTING", "static void __stdcall DPC")
    c += part("DWORD XVideoGetEncoderSettings(void)", "unsigned char* XVideoGetFB(void)")
    c += part("VIDEO_MODE XVideoGetMode(void)", "void XVideoSetVideoEnable(BOOL enable)")
    (tmp / "video-under-test.inc").write_text(c)

    kernel = (sdk / "lib/xboxkrnl/xboxkrnl.h").read_text()
    packs = re.findall(r"^#define AV_PACK_\w+ +0x[0-9A-Fa-f]+$", kernel, re.M)
    assert len(packs) == 7
    # The real HAL video header uses this small subset of Xbox kernel types.
    # Video constants come from the SDK; host functions replace only I/O.
    stub = tmp / "xboxkrnl"
    stub.mkdir()
    (stub / "xboxkrnl.h").write_text(
        "#pragma once\n#include <stdint.h>\n#include <stddef.h>\n"
        "typedef uint32_t DWORD,ULONG; typedef void *PVOID; typedef size_t SIZE_T;\n"
        "typedef int BOOL,BOOLEAN;\n#define TRUE 1\n#define FALSE 0\n"
        "#define PAGE_READWRITE 4\n#define PAGE_WRITECOMBINE 0x400\n" +
        "\n".join(packs) + "\n"
    )
    exe = str(tmp / "hal-test")
    subprocess.run([*shlex.split(os.environ.get("CC", "cc")), "-std=gnu11", "-O2",
                    "-Wall", "-Wextra", "-Werror",
                    # The SDK builds for 32-bit; cursor and physical-address
                    # casts in this host-only test never carry host pointers.
                    "-Wno-int-to-pointer-cast", "-Wno-pointer-to-int-cast",
                    "-I" + str(tmp), "-I" + str(sdk / "lib"),
                    str(xbox / "tools/test-video-hal.c"), "-o", exe], check=True)
    subprocess.run([exe], check=True)
