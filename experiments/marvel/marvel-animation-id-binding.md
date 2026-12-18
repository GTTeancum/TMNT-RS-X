# Marvel typed animation references at the native pack boundary

Marvel ParisEngine Animator2dData.Init assigns each name into an
OrdinalIgnoreCase map in physical row order. The final duplicate wins.
The existing native TMNT `source/animdata.c:animFind` instead scans the
pack's names and returns the first matching row. Do not change this
global function or reorder/discard any animation when opting into Marvel.

The existing `tools/TMNTExtract/Program.cs` exports animated rows in
authored order, and `tools/pack_anims.py` emits the TANM animation table by
enumerating those rows in the same order (packing texture pieces can
reorder placement, not animation indexes). Prep-only
`MarvelAnimationBinding.cs` applies the actual managed lookup rule to the
authored typed animation ID, checks actual source asset identity and retains
packer-provided row ordinals even for identical duplicate names, and hands
back a checked native index for the real actor asset. Explicit empty ID
remains absent. Unknown, stale or reordered assets are not guessed. Use
the stored resolved index with the existing animator; scope the binding
to the same mounted asset identity.

This is a compatibility helper for a source-backed difference versus the
existing native main, not a claim that retail TMNT used different managed
lookup semantics. No duplicate animation player, no change to TANM, no
assets, no build or testing.
