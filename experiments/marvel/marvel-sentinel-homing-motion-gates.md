# Sentinel cannon-to-homing decisions

The exact Sentinel subtype first runs the existing inherited idle tick,
then uses the captured and live ages to detect a single ordered threshold
crossing. On crossing it installs the authored three-axis deceleration
override through the real body owner. This condition is distinct from
the separate virtual homing admission, which follows the original
unordered-admitting comparison.

In admitted movement, use the actual target minus the live projectile
position and dot this with live body speed. Strictly positive selects
the retained ordinary homing maximum; no target, zero, negative, or
unordered selects authored slowdown. The result is a scalar input to
the existing inherited movement, not an assignment to current velocity
or a three-axis max-speed vector. Do not use packed cannon speed instead
of the retained value after actual target selection.

Source-only math and comparisons. The original counters, target owner,
typed class, body overrides and actual inherited homing are not
materialized by this leaf. No scheduler, compile, or test.
