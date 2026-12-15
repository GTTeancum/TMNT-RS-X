#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Opt-in: build SDL's existing native 32-bit atomics in a private copy of nxdk's library."""
import argparse
import hashlib
import os
from pathlib import Path
import shutil
import subprocess
import tempfile

SDL_SHA256 = '6f54a70806f6b565d726a048d4e247b7e21e8c5b841d65b9cd1a749e4cf52ac1'
TARGET = 'SDL_atomic.obj'
API = {'_SDL_Atomic' + name for name in ('Add', 'CAS', 'CASPtr', 'Get', 'GetPtr', 'Set', 'SetPtr')}
API |= {'_SDL_MemoryBarrierAcquireFunction', '_SDL_MemoryBarrierReleaseFunction'}

def need(condition, reason):
    if not condition:
        raise SystemExit(reason)

def capture(*args):
    return subprocess.check_output([os.fspath(n) for n in args])

def names(archive):
    result = capture('llvm-ar', 't', archive).decode().splitlines()
    # Some nxdk libraries store absolute member names and others only basenames.
    base = [Path(n).name for n in result]
    need(len(set(base)) == len(base) and base.count(TARGET) == 1,
         'Ambiguous SDK member name or missing ' + TARGET)
    return result, base

def contents(archive, member):
    return capture('llvm-ar', 'pP', archive, member)

def normalized_coff(buf):
    need(len(buf) >= 20 and buf[:2] == b'\x4c\x01', 'Expected an i386 COFF object.')
    # Compilation timestamps are not loaded by the game.
    return buf[:4] + b'\0' * 4 + buf[8:]

def stage(sdk, output):
    sdk = sdk.resolve(strict=True)
    output = output.absolute()
    parent = output.parent.resolve(strict=True)
    need(sdk != parent and sdk not in parent.parents and not output.is_symlink(),
         'Output must be a build file, never a path inside the SDK or a symlink.')
    need(output.name == 'libSDL2-native32.lib', 'Unexpected output library name.')
    sdl = sdk / 'lib/sdl/SDL2'
    source = sdl / 'src/atomic/SDL_atomic.c'
    library = sdk / 'lib/libSDL2.lib'
    need(hashlib.sha256(source.read_bytes()).hexdigest() == SDL_SHA256,
         'Unsupported SDL atomic source: use the nxdk commit pinned in xbox/README.md.')
    before, ordered = names(library)
    with tempfile.TemporaryDirectory(prefix='sdl-native32-', dir=parent) as tmp:
        work = Path(tmp)
        compiler = sdk / 'bin/nxdk-cc'
        common = [compiler, '-DXBOX', '-I' + str(sdl/'include')]
        fallback = work / 'control.obj'
        native = work / TARGET
        subprocess.run([*common, '-c', source, '-o', fallback], check=True)
        old = contents(library, before[ordered.index(TARGET)])
        need(normalized_coff(old) == normalized_coff(fallback.read_bytes()),
             'Installed SDL object and active compiler disagree; rebuild nxdk SDL with this toolchain.')
        flags = ['-DHAVE_GCC_ATOMICS=1']
        subprocess.run([*common, *flags, '-std=gnu11', '-I' + str(sdl/'src'), '-I' + str(sdl/'src/audio'),
                        '-fsyntax-only', Path(__file__).with_name('target-abi.c')], check=True)
        subprocess.run([*common, *flags, '-c', source, '-o', native], check=True)
        symbols = capture('llvm-nm', '--defined-only','--extern-only',native).decode().splitlines()
        need({row.split()[-1] for row in symbols if row.strip()} == API, 'Unexpected SDL exports.')
        need(normalized_coff(native.read_bytes()) != normalized_coff(old), 'No backend change was compiled.')
        candidate = work / 'libSDL2.lib'
        shutil.copyfile(library, candidate)
        subprocess.run(['llvm-ar', '--format=coff', 'rDs', candidate, native], check=True)
        after, after_order = names(candidate)
        need(after_order == ordered, 'Archive order changed.')
        for i, name in enumerate(ordered):
            expected = native.read_bytes() if name == TARGET else contents(library, before[i])
            need(contents(candidate, after[i]) == expected, 'Unexpected archive change: ' + name)
        os.replace(candidate, output)
    print('Native 32-bit SDL atomics prepared. The original SDK was not modified.')

if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('sdk', type=Path)
    parser.add_argument('output', type=Path)
    args = parser.parse_args()
    stage(args.sdk, args.output)
