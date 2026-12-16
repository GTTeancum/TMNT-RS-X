# Passive role and display helpers

These are optional, standalone observer helpers for an untimed diagnostic.
They do not hook gameplay, implement a renderer, read an input device, alter a
clock, provide a launch path, or qualify an Xbox build. Synthetic controls do
not establish native or real console performance.

`passive-roles-v2.h` checks a bounded plan against the original render loop's
ordered observations. A scroll role needs two consecutive same-direction
logical camera advances in the same eligible room, with no locked combat or
foes. The integration must explicitly exclude pause, applied shake, fades,
load, and scripted camera discontinuities. A combat role needs an actual locked
wave and two or more live, visible enemies. Test annotations live outside this
shared observer and never affect original entities, movement, or draw choices.
The first eligible frame is selected once; runtime failure is not a license
to silently substitute a later easier picture. The exceptional policy cannot
be named by an unspecified gate or wave and requires separate authorization.

`passive-capture-budget.h` separates manual display observation from independent
proof swaps. Both streams are finite, monotonically sequenced, and separately
namespace their files. Only real successful display swaps with fully sealed
evidence may consume an observation. Proof capture gets priority, and its two
consecutive swaps must be paired with the same held render and display owner.
Manual observations are useful for ordinary navigation, never a substitute for
proof. Neither channel may affect gameplay, time, or controls. The budget of
60 manual plus four proof requests, two swaps per request, limits raw 640×480
RGB data to about 113 MiB before any separate offline image conversion.

Test with a normal host C compiler:

```sh
cc -std=c11 -O2 -Wall -Wextra -Werror -pedantic test-passive-v2.c -o /tmp/tmn-passive-test
/tmp/tmn-passive-test
```

A verification deployment requires separate native/raw and actual-composed
color/depth checks. These source-only helpers neither grant approximate RGB
admission nor enable proof in an ordinary frame.
