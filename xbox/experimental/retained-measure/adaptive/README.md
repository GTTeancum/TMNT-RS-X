# Opt-in adaptive retained comparison (offline only)

Do not add to an ordinary build. The standalone TCR2 tool retains exact
prior source descriptors and body bytes; similar camera positions never
stand in for contributing draw identity. Missing history bails to direct
packed paint, with no checkpoint capture. When fewer than half the logical
pixels are provably on unchanged tiles, or the provable dirty suffix is
too long, direct paint likewise skips all checkpoint writes. Direct
presentation invalidates the affected page's retained generation.

A sufficiently stable window can attempt one seed per stable stretch.
After comparing the prior ordered lists, direct paint saves only dirty
tiles' agreed prefixes at original draw ordinals. There is no lookahead
or second render. If later draw identity still matches through a saved
prefix, replay from that exact raw RGBA and D24; optional conservative
depth upper-bound metadata also remains local to the checkpoint.

```sh
cc -std=c11 -Wall -Wextra -Werror -fsanitize=undefined -o /tmp/admission test-admission.c
/tmp/admission
python build-host.py <verified-wip-repo> <verified-checkpoint-raster-private> <fresh-output>
<output>/host-replay --measure-adaptive 50 30 <p1> <p2> <p3> <p4>
```

The caller separately pins original tape provenance. Use two to four
consecutive 400×240 tape parts; three parts minimum for any potential
warm alternating page. CSV charges host planning, paint, copies and
offline byte identity. Admission: 0 cold direct; 1 changed direct; 2 seed
direct; 3 retained; 4 already tried direct. Live implementation would
need bounded source lifetime/generation tracking, not cross-tape memory
identity scanning. Renderer remains detached from the ordinary build.

Full logical color/D24 and modeled 640×480 output were exact in all
validated original samples. The actual scroll selected direct on all four
frames for three tested layouts, with zero checkpoint bytes. It still
paid ~0.1–0.25 ms host cost in valid but rejected comparisons. At 50×30,
title warmed materially, but original early combat savings were small
(0.06–0.13 ms across the observed warmed frames), with an upfront cost to
seed. Fine combat tiles still lost after admission. This does not justify
a switch, measure Gate 164, or establish stock speed. Keep pending harder
authentic frames and a cheaper safe validity gate.
