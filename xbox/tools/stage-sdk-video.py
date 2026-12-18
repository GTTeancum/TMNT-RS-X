#!/usr/bin/env python3
"""Stage the pinned HAL's single scanout and expose its actual encoder mode word."""
from pathlib import Path
from hashlib import sha256
import sys

src, dst = map(Path, sys.argv[1:])
b = src.read_bytes()
if sha256(b).hexdigest() != '3441a2d933b475a05d4edb1ff02bcdbc160f76b970d847169c0c4ca7d261dc2f':
    raise SystemExit('new SDK video HAL requires explicit source review')

s = b.decode()
start = s.index('\tframebufferMemory = MmAllocateContiguousMemoryEx(screenSize,')
end = s.index('\n\tassert(framebufferMemory != NULL);', start)
orig = s[start:end]
assert orig.count('0x7FFFFFFF') == orig.count('MmAllocateContiguousMemoryEx') == 1 and 'PAGE_WRITECOMBINE' in orig
cap = orig.replace('0x7FFFFFFF', '0x02FFFFFF')
s = s[:start] + cap + '\n\tif (framebufferMemory == NULL) {\n\t' + orig + '\n\t}\n' + s[end:]


def substitute(old, new):
    global s
    assert s.count(old) == 1
    s = s.replace(old, new, 1)


# Report the word actually sent to the kernel, not a guess based on 640x480
# or the EEPROM's capability bits. Do not modify the timing selector.
substitute('static int iVidModes =', '''static DWORD tmnxModeWord;
DWORD tmnxVideoActiveModeWord(void) { return tmnxModeWord; }

static int iVidModes =''')
substitute('} while(Step);', '} while(Step);\n\n\ttmnxModeWord = dwMode;')
substitute('memset(&vmCurrent, 0x00, sizeof(VIDEO_MODE));',
           'tmnxModeWord = 0;\n\tmemset(&vmCurrent, 0x00, sizeof(VIDEO_MODE));')
dst.write_text(s)
