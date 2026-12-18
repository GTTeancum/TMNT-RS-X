# Beam attack-box geometry on the existing collider

The real Beam subclass, not the native laser or a Shot, supplies a dynamic
box to the shared collider. Rotated mode exposes zero boxes. Other modes
report one; an unknown axis returns an empty rectangle, not a different
count. The box uses live clamped emitter world X/Y, live actor world X and
the actual main animator's 2D Y. Do not substitute projected render
endpoints. Emitter clamping is owned by the original post-tick phase.

Horizontal queries set the retained inflation to 16; vertical queries
read it, including the original constructor default 8 or a later 16.
The visibility service is a real box reader and can cause that same
change. Do not reset inflation after each query or cache a box by frame.
The bounded geometry leaf admits finite representable integer inputs,
uses the original truncation and integer half-thickness, and declines
unsupported values rather than producing an unrelated box.

The shared attack-box ingress remains unwired until actual subtype,
animator, emitter, retained state and inherited damage/authority
providers exist. No separate collision pass, renderer, build or test.
