# FollowGroup: original camera target selection and reduction

**Experimental reference only, not a retail launch dependency.** The
owned retail BeatEmUpCamera projection getter reads the cheat value;
the shipped getter returns 0 (LineDrag). FollowGroup is a separate mode
present in source, not an authored camera field or the normal route.
Keep its reducer out of product runtime selection. The ordinary camera
target registration and per-hero eligibility findings still apply at
their own source sites.


The original registers the actual Player actor on Reset, removes that
reference on its real removal/Uninit, and clears the camera's list on
camera reset/disable. Swapping changes eligibility, not list membership.
The sample requires the actual registered object to be active and to
pass its virtual camera-target rule. The normal Player route uses real
active-hero identity and retained HP; some actual subtypes separately
exclude their own Special state. A registered list with zero eligible
actors is not an empty list or a reason to restart the camera.

FollowGroup consumes the current floored camera center and a single
ordered snapshot of actual qualified projected points rounded to even
at ties. The fold preserves ordered near/far thresholds, X span
suppression before the separate Y check, previously latched direction
on eligible ties, and per-axis extrema. An ordinary missing axis
retains its prior target; actual force reset drops prior direction
and writes both axes with center fallback where needed. The calculation
is not an arithmetic mean or a replacement for the old mode.

Use only with the real registered target owner, optional point override,
actual body center and permitted pit-ignoring floor projection, real camera
phase and force/reset sources. The result is the group target, not the
physical camera position or path progress. The native path, render,
zoom and stage defaults remain unchanged. No builds or tests.

For the stock route, see the [LineDrag sign audit](marvel-retail-line-drag-sign.md).
