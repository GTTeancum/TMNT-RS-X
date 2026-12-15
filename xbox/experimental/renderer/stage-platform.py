#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Apply the optional graphics overlay to a fresh BUILD directory. Never edit
the working copy or the user-supplied Xbox SDK. Hashes can be regenerated on
deliberate source updates; a failed comparison leaves the normal build alone.
"""
import argparse, hashlib, json, os, pathlib, shutil, subprocess, sys
P=pathlib.Path
HERE=P(__file__).resolve().parent;META=HERE/'files.json'
def need(ok,detail):
 if not ok: raise ValueError(detail)
def digest(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def exact(p,s):
 need(p.is_file() and not p.is_symlink() and digest(p)==s,f'Unexpected checkout/source: {p.name}')
def path(name):
 rel=P(name)
 need(not rel.is_absolute() and '..' not in rel.parts and '.' not in rel.parts and len(rel.parts) in (2,3),f'Invalid platform file {name!r}')
 return rel
def once(s,old,new):
 need(s.count(old)==1,'The original build recipe is not the expected revision')
 return s.replace(old,new)
def main(xbox,out):
 meta=json.loads(META.read_text());need(meta.get('version')==1 and HERE==xbox/'experimental/renderer','Expected this checkout’s xbox/experimental/renderer directory')
 need(not out.exists() and not out.is_symlink() and not any(out.is_relative_to(xbox/q) for q in ('src','include','compat','render','sound','tools','patches','experimental')),'Fresh build platform directory required')
 exact(xbox/'tools/build.sh',meta['base_build'])
 for n,sha in meta['base'].items():exact(xbox/path(n),sha)
 for n,sha in meta['add'].items():exact(HERE/'code'/path(n),sha)
 for n,sha in meta['shared'].items():exact(xbox/'experimental'/path(n),sha)
 exact(HERE/'platform.patch',meta['platform_patch'])
 out.mkdir()
 for n in ('src','render','compat','include','tools','sound'):
  shutil.copytree(xbox/n,out/n)
 # Existing runtime/renderer edits are readable as one patch. New code files
 # contain no retail data. Output verification covers both paths.
 subprocess.run(['patch','--batch','--fuzz=0','--forward','-s','-p1','-i',str(HERE/'platform.patch')],cwd=out,check=True)
 for n in meta['add']:shutil.copyfile(HERE/'code'/path(n),out/path(n))
 for n in meta['shared']:shutil.copyfile(xbox/'experimental'/path(n),out/'render'/P(n).name)
 for n,sha in meta['staged'].items():exact(out/path(n),sha)
 # Never modify the selected backend in place. This alternate transaction
 # affects only the separate opt-in renderer's fresh stage.
 deferred=os.environ.get('TMNT_GPU_DEFER_UPLOAD','0')
 need(deferred in ('0','1'),'TMNT_GPU_DEFER_UPLOAD must be 0 or 1')
 window=os.environ.get('TMNT_GPU_L8_WINDOW','0')
 need(window in ('0','1') and (window=='0' or deferred=='1'),
      'TMNT_GPU_L8_WINDOW=1 requires TMNT_GPU_DEFER_UPLOAD=1')
 if deferred=='1':
  exact(HERE/'deferred-upload.patch',meta['deferred_patch'])
  subprocess.run(['patch','--batch','--fuzz=0','--forward','-s','-p1','-i',str(HERE/'deferred-upload.patch')],cwd=out,check=True)
  for n,h in meta['deferred_output'].items():exact(out/path(n),h)
 if window=='1':
  exact(HERE/'texture-window.patch',meta['window_patch'])
  subprocess.run(['patch','--batch','--fuzz=0','--forward','-s','-p1','-i',str(HERE/'texture-window.patch')],cwd=out,check=True)
  exact(out/'render/whole.inl',meta['window_output'])
 pressure=os.environ.get('TMNT_GPU_REDUCE_EVICTIONS','0')
 need(pressure in ('0','1') and (pressure=='0' or window=='1'),
      'TMNT_GPU_REDUCE_EVICTIONS=1 requires TMNT_GPU_L8_WINDOW=1 and TMNT_GPU_DEFER_UPLOAD=1')
 if pressure=='1':
  exact(HERE/'pressure-window.patch',meta['pressure_patch'])
  subprocess.run(['patch','--batch','--fuzz=0','--forward','-s','-p1','-i',str(HERE/'pressure-window.patch')],cwd=out,check=True)
  exact(out/'render/whole.inl',meta['pressure_output'])
 queue=os.environ.get('TMNT_GPU_PACKET_QUEUE','0')
 need(queue in ('0','1'),'TMNT_GPU_PACKET_QUEUE must be 0 or 1')
 if queue=='1':
  exact(HERE/'bounded-queue.patch',meta['queue_patch'])
  subprocess.run(['patch','--batch','--fuzz=0','--forward','-s','-p1','-i',str(HERE/'bounded-queue.patch')],cwd=out,check=True)
  exact(out/'render/driver.c',meta['queue_output'])
 # The original build script still compiles and links every ordinary shared
 # game unit, original mixer, filesystem and controller logic. Only compile
 # graphics and their explicit dependencies in experimental mode.
 script=(xbox/'tools/build.sh').read_text()
 for name,marker in [('runtime','-DTMNX_ADAPTIVE_SCANOUT'),('render','-DTMNX_TD_TARGET -DTMNX_A8_DEPTH_EXPERIMENT'),('textures','-DTMNX_TD_TARGET -DTMNX_SCX_DEFLATE')]:
  script=once(script,marker, '-DTMNX_WHOLE_GPU -DTMNX_GPU_MULTIREGION '+marker)
 # The reserve must not depend on whether reclamation is enabled; the
 # option changes only when a completed GPU-side texture mirror is retired.
 setup='''case "${TMNT_GPU_CACHE_TRIM:-0}" in
  0) trim_flags=();;
  1) trim_flags=(-DTMNX_GPU_ADMISSION_TRIM);;
  *) echo "TMNT_GPU_CACHE_TRIM must be 0 or 1" >&2; exit 2;;
esac
'''
 marker='-DTMNX_WHOLE_GPU -DTMNX_GPU_MULTIREGION -DTMNX_TD_TARGET -DTMNX_A8_DEPTH_EXPERIMENT'
 script=once(script,'platform=(',setup+'platform=(')
 script=once(script,marker,('-DTMNX_GPU_DEFER_UPLOAD ' if deferred=='1' else '')+('-DTMNX_GPU_L8_WINDOW ' if window=='1' else '')+'"${trim_flags[@]}" '+marker)
 script=once(script,'nxdk-link -include:_automount_d_drive', '''# Use user-supplied compiler sources to assemble the checked-in vertex program.
cc -O1 -std=gnu99 "$NXDK_DIR"/tools/vp20compiler/{main,nvvertparse,prog_instruction}.c -o "$obj/vp20compiler"
"$obj/vp20compiler" "$x/render/pixel.vp" > "$obj/pixel.inl"
python3 -B "$x/tools/stage-offscreen.py" "$lib/pbkit/pbkit.c" "$obj/pbkit-offscreen.c"
nxdk-cc "${flags[@]}" -O2 -I"$lib/pbkit" -c "$obj/pbkit-offscreen.c" -o "$obj/pbkit-offscreen.obj"
nxdk-cc "${flags[@]}" -O2 -DTMNX_SINGLE_ARGB -I"$obj" -c "$x/render/driver.c" -o "$obj/graphics-driver.obj"
objects+=("$obj/pbkit-offscreen.obj" "$obj/graphics-driver.obj")
nxdk-link -include:_automount_d_drive''')
 shutil.copyfile(HERE/'stage-offscreen.py',out/'tools/stage-offscreen.py')
 if queue=='1':
  script=once(script,'-DTMNX_SINGLE_ARGB -I"$obj"','-DTMNX_SINGLE_ARGB -DTMNX_GPU_FIFO_APPEND -DTMNX_GPU_RESTORE_NEXT -I"$obj"')
 (out/'tools/build.sh').write_text(script)
if __name__=='__main__':
 ap=argparse.ArgumentParser(description=__doc__);ap.add_argument('xbox',type=P);ap.add_argument('out',type=P);a=ap.parse_args()
 try:main(a.xbox.resolve(),a.out.resolve())
 except (ValueError,OSError,subprocess.CalledProcessError)as ex:ap.exit(2,str(ex)+'\n')
