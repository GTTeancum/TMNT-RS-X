# Retail LineDrag: directed path offset

The owned Game assembly's BeatEmUpCamera projection getter references
ParisEngine's actual CheatManager.GetValue implementation, which returns
zero. The normal update therefore takes LineDrag. The camera-specific
serializer does not author a projection mode. Flat is explicitly used
for certain resets and transitions; the FollowGroup reducer is not a
normal retail launch requirement.

On the ordered positive-distance path, the original compares the signs
of offset X and the **current segment direction X** before dividing by
path length. Different signs negate the distance; matching signs
preserve it. Plus and minus zero have sign zero. A nonpositive or
unordered distance skips this branch. A NaN sign operand on the
positive-distance branch is unsupported, not treated as zero. Native's
offset-X-only rule does not express this comparison on decreasing or
vertical segments.

The existing dragAlongPath utility remains a reuse candidate for the
qualified ordinary camera call, but also serves climb-out path queries
and differs in when it publishes drag state. Do not patch it globally.
The exact source path segment, position, roster point and update/reset
owners remain required; this leaf validates neither arbitrary waypoint
paths nor native drag sequencing. No runtime enablement, build or test.
