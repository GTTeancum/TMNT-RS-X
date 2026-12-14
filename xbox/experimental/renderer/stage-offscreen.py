#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Prepare an app-private offscreen PBKit translation unit without modifying
the user's nxdk. The caller supplies the pinned open-source SDK; this file only
lists the project's own replacements. All offsets are line ranges in one exact
input, not general edits to arbitrary SDK releases. Original license retained
in the generated translation unit. The public xbox default does not use it."""
import argparse, hashlib
from pathlib import Path

NXDK_PBKIT_SHA='69984d6e98e246eaeeda183be6206f548a6df3603a66ef8794dc421551ad84b9'
OFFSCREEN_SHA='3d1114cc6517522aa602b275c919b9597dbd99f53475db786aedfd6e2f606568'
# (zero-based first line, exclusive end line, replacement text)
CHANGES=(
    (120, 124, ''),
    (132, 133, '/* Pinned, separate application. This mode never owns the CRTC flip. */\nstatic const unsigned liveOffscreenW=400,liveOffscreenH=240;\nstatic DWORD pb_FrameBuffersCount;\n'),
    (168, 169, ''),
    (229, 251, '    /* Offscreen adapter never retires a CRTC flip queue. */\n'),
    (298, 299, '            if(paramA<PCRTC_START-3u||paramA>PCRTC_START+3u) VIDEOREG(paramA)=paramB;\n'),
    (308, 314, '        case PB_FINISHED:\n            /* No queue accepts a display flip from PGRAPH. */\n'),
    (815, 822, '    /* Present belongs to the platform owner, never this IRQ. */\n'),
    (1924, 1926, '    return; /* never a display owner */\n'),
    (1930, 1932, '    return; /* never a display owner */\n'),
    (1936, 1938, '    return; /* never a display owner */\n'),
    (2020, 2040, '    return 1; /* no display queue */\n'),
    (2094, 2096, ''),
    (2179, 2180, '    /* Runtime restored its display before giving PBKit control of teardown. */\n'),
    (2323, 2325, ''),
    (2350, 2356, ''),
    (2897, 2897, '    /* Size the internal Kelvin targets, NOT the HAL video mode. */\n    vm.width=liveOffscreenW;\n    vm.height=liveOffscreenH;\n'),
    (2938, 2939, '    BackBufferCount=0;          //sole 400x240 offscreen color target\n'),
    (2961, 2971, '    /* Linear 400x240 pitch is exactly 1600 bytes, not a listed tile pitch. */\n'),
    (3015, 3023, '    /* Raw linear target, no tile and no compressed depth. */\n'),
    (3033, 3043, '    /* Linear 400x240 pitch is exactly 1600 bytes, not a listed tile pitch. */\n'),
    (3067, 3075, '    /* Raw linear target, no tile and no compressed depth. */\n'),
    (3285, 3286, '    pb_back_index=0;        //the only target is a private offscreen color buffer\n'),
    (3289, 3290, '    /* No screen flip and no change to the current HAL scanout register. */\n'),
    (3302, 3302, '\n\nvoid *nvlOffscreenDepth(void){return (void*)pb_DSAddr;}\nunsigned nvlOffscreenDmaBytes(void){return pb_FBGlobalSize+((pb_DSSize+0x3fffu)&~0x3fffu);}\n\n\n/* Distinguish a real VBlank event from fixed-game-clock pacing. The runtime\n * writes PCRTC itself on wake. No queue and no unbounded wait on a lost IRQ. */\nbool nvlOffscreenVBlank(void){\n    if(!pb_running || !pb_VBlankEvent)return false;\n    DWORD before=pb_vbl_counter;\n    LARGE_INTEGER wait;wait.QuadPart=-400000;\n    if(NtWaitForSingleObject(pb_VBlankEvent,FALSE,&wait)!=0)return false;\n    return pb_vbl_counter!=before;\n}\n'),
)
def materialize(src):
    if hashlib.sha256(src).hexdigest()!=NXDK_PBKIT_SHA:
        raise ValueError('Unexpected nxdk PBKit revision; the source was not changed.')
    lines=src.decode('utf-8').splitlines(keepends=True)
    new=[];previous=0
    for lo,hi,text in CHANGES:
        if not (previous<=lo<=hi<=len(lines)):
            raise ValueError('Malformed offscreen overlay extent.')
        new.extend(lines[previous:lo]);new.append(text);previous=hi
    new.extend(lines[previous:]);result=''.join(new).encode('utf-8')
    if hashlib.sha256(result).hexdigest()!=OFFSCREEN_SHA:
        raise ValueError('Unexpected generated surface/scanout implementation.')
    return result
if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('source',type=Path);p.add_argument('output',type=Path);a=p.parse_args()
    if a.source.resolve()==a.output.resolve() or a.output.exists():p.error('A fresh, separate output path is required.')
    content=materialize(a.source.read_bytes())
    with a.output.open('xb')as f:f.write(content)
