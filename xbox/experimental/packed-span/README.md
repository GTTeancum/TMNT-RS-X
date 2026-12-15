# Experimental CPU packed-texture spans

This optional Xbox renderer change accelerates one shared path for nearest-neighbor, binary-alpha, indexed color on compact L8 texture sheets. It resolves each dictionary block once across its consecutive output span, instead of finding the same block every pixel. It preserves the original palette, sampling coordinates, order, color and 24-bit depth. The pre-existing conservative depth-bound check must already have removed any need to read old depth. All other cases, including rotated atlas axes, graded alpha and draws still requiring a depth comparison, use the existing path. There are no character, encounter, room or level exceptions. No heap allocation or persistent texture cache is added.

**Status:** opt-in, verified in one 64 MiB xemu play. Exact RGBA and depth were compared in separate host fixtures from three original Episode 1 encounter areas and another authored scene; the independent oracle covers flipped, scaled and clipped spans, depth rules and all packed dictionary widths. In ordinary xemu play, 95th-percentile frame times over the same three authored fights fell from 20.74 / 26.04 / 19.81 ms to 17.79 / 18.56 / 18.12 ms. These were separate natural plays with the same game and input policy, not identical frames or stock Xbox measurements. The opt-in build cleared four fights and did not finish the episode. Original gameplay, existing audio and the default build are unchanged. No executable or asset is distributed here.

Run the source-only regression test from the checkout:

    bash xbox/experimental/packed-span/check-host.sh "$PWD"

For a separate experimental source staging tree (must not already exist; provide an absolute game root when building):

    python3 xbox/experimental/packed-span/stage-platform.py --game-root "$PWD" --output /path/to/fresh-platform --mode enabled
    make -C /path/to/fresh-platform GAME_ROOT="$PWD" check

Use the baseline mode for the untouched counterpart. Existing Xbox build requirements apply if you then use the normal Makefile; this staging recipe itself generates no game executable or data. No emulator, textures, firmware, SDK, recordings or test build are distributed here.
