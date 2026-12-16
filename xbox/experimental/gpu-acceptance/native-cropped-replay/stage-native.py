#!/usr/bin/env python3
"""Pin the separate one-ticket driver on the published exact GPU donor."""
import argparse,hashlib,subprocess
from pathlib import Path

p=argparse.ArgumentParser();p.add_argument("wip",type=Path);p.add_argument("out",type=Path);a=p.parse_args()
pin='612ff9c213f0e14e4bd9d30999bc412417042059'
out=a.out.parent.resolve(strict=True)/a.out.name
assert not out.exists() and not out.is_relative_to(a.wip.resolve(strict=True))
out.mkdir(mode=0o700)
def copy(root,files,target):
    target.mkdir(mode=0o700)
    for f in files:
        raw=subprocess.check_output(["git","-C",a.wip,"show",f"{pin}:xbox/experimental/{root}/{f}"])
        (target/f).write_bytes(raw)
driver=out/"donor";retire=out/"recipe"
copy("renderer/code/render",("driver.c","driver.h","whole-api.h","wire.h","texture-backing.h","pixel.vp"),driver)
copy("nv2a-exact-blend",("stage-retire.py","retire-lease.h","retire-native.h","retire-test.c"),retire)
s=(retire/"stage-retire.py").read_text()
old="62d526dddddc6b4d5dfc5dc65b478d07a99bdd022d6589ab07276447e28b6816"
new="4d3913fe61bcd0a90ba85ba91904c9c21e562c47f61cb9c9033cd8b03abe25e7"
assert hashlib.sha256((driver/"driver.c").read_bytes()).hexdigest()==new and s.count(old)==1
(retire/"stage-retire.py").write_text(s.replace(old,new))
subprocess.run(["python",retire/"stage-retire.py",driver,out/"ticket"],check=True)
# Retained original exact anchors. The diagnostic maintains >=8 MiB after
# allocation checks; it does not change the public renderer's bootstrap.
patch=out/"ticket"/"driver.c";s=patch.read_text()
needle='7u*1024u*1024u)'
assert s.count(needle)==2
require_argb='#if defined(TMNX_PRIVATE_COMBAT_PROOF) && !defined(TMNX_SINGLE_ARGB)\n#error Private proof needs the published ARGB window clip\n#endif\n'
patch.write_text(require_argb+s.replace(needle,'8u*1024u*1024u)'))
