#!/usr/bin/env python3
"""Materialize one opt-in Linux platform object, never edit original game files."""
from pathlib import Path as P
import hashlib,sys
orig=P(sys.argv[1]); dst=P(sys.argv[2])
b=orig.read_bytes()
assert hashlib.sha256(b).hexdigest()==sys.argv[3], 'wrong sealed runtime'
s=b.decode()
def change(a,v):
 global s
 if s.count(a)!=1:raise ValueError('unexpected runtime anchor '+repr(a))
 s=s.replace(a,v,1)
s='''#ifdef TMNX_XBOX
#error Private native manual clock is Linux-only
#endif
#include "manual.h"
'''+s
change('u64 svcGetSystemTick(void){clockInit();return scaled(SDL_GetPerformanceCounter()-bootCounter,SYSCLOCK_ARM11);}',
       'uint64_t tmhRawCounter(void){return SDL_GetPerformanceCounter();}\nu64 svcGetSystemTick(void){clockInit();return scaled(tmhEffectiveCounter()-bootCounter,SYSCLOCK_ARM11);}')
change('u64 osGetTime(void){clockInit();return bootMs+scaled(SDL_GetPerformanceCounter()-bootCounter,1000);}',
       'u64 osGetTime(void){clockInit();return bootMs+scaled(tmhEffectiveCounter()-bootCounter,1000);}')
change('void hidScanInput(void){events();checkpad();SDL_GameControllerUpdate();u32 n=0;int dx=0,dy=0;',
       'void hidScanInput(void){events();if(!alive)exit(0);u32 n=0;int dx=0,dy=0;\n'
       ' if(!tmhInputBoundary(&n,where,frame))exit(0);\n#if 0')
change(' pad.dx=(s16)(dx*156/32768);pad.dy=(s16)(dy*156/32768);',
       '#endif\n pad.dx=(s16)(dx*156/32768);pad.dy=(s16)(dy*156/32768);')
change('SDL_RenderPresent(pr);\n#if defined(TMNX_XBOX) && defined(TMNX_COM_DIAGNOSTICS)',
       'SDL_RenderPresent(pr);tmhObservedPresent();\n#if defined(TMNX_XBOX) && defined(TMNX_COM_DIAGNOSTICS)')
with dst.open('x',encoding='utf8')as f:f.write(s)
print('private runtime SHA-256',hashlib.sha256(s.encode()).hexdigest())
