#!/usr/bin/env python3
"""Independent model; not a native proof, shader, or calibration provider."""
import json
ROWS=[]
for a in (1,127,128,143,199,246,254):
    rn=lambda x:(x+127)//255
    equal=[]
    mismatches=0
    alpha=0
    for s in range(256):
        errors=sum(rn(s*a)+rn(d*(255-a))!=rn(s*a+d*(255-a)) for d in range(256))
        mismatches+=errors
        if s==a:alpha=errors*256
        if not errors:equal.append(s)
    ROWS.append(dict(a=a,expected_split_rgb_per_lane=mismatches,
                    expected_split_alpha=alpha,universal_source_bytes=equal,
                    universal_alpha=(a in equal)))
assert [r['expected_split_rgb_per_lane'] for r in ROWS]==[16256]*5+[16254,16256]
assert [r['expected_split_alpha'] for r in ROWS]==[256,16384,16384,12544,19456,20736,256]
assert not any(r["universal_alpha"] for r in ROWS)
print(json.dumps(ROWS))
