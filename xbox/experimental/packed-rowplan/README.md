# Experimental packed CPU row plan

This option builds on the packed-span CPU renderer rather than adding a new renderer or changing game code. It masks the compact texture’s column offsets once per draw and reuses dictionary block addresses while consecutive output rows refer to the same dictionary row base. Color, 24-bit depth, drawing order, filtering, alpha behavior and the previous depth-test guard are unchanged. Buffers belong to one draw only: 3,076 bytes of temporary plan data on 32-bit x86, no heap allocation, resident texture copy or extra framebuffer. Other materials run the same path as in packed-span.

**Status: opt-in.** A synthetic address/undefined-behavior check matched 60,234,921 independent output pixels. Host-only comparison of the real authored room layers and existing adaptive scanout algorithm matched every byte of logical RGBA/depth and the pitched output, across 240 frames from ten views. Host frame medians improved 8–12%; 95th-percentile improvement ranged from 1.7–15.9%. These timings include local output conversion but not live enemies, game simulation, actual Xbox framebuffer traffic or audio. They do not establish hardware speed.

The first test had worse 99th-percentile and worst frames in one early view. Two-core, alternating follow-up runs over 192 exact frames each in that view and a later busy room view improved typical tails, but the maximum still regressed in one comparison. Same-binary controls also showed variable peaks. Keep the existing defaults rather than assuming smoother whole-game or stock Xbox playback. Tests do not show a runtime memory watermark; the option only adds draw-local scratch.

Run the synthetic host oracle from the checkout:

    bash xbox/experimental/packed-rowplan/check-host.sh "$PWD"

Stage two separate platforms in fresh directories outside the checkout:

    python3 xbox/experimental/packed-rowplan/stage-platform.py --game-root "$PWD" --output /path/to/packed-control --mode packed
    python3 xbox/experimental/packed-rowplan/stage-platform.py --game-root "$PWD" --output /path/to/rowplan-opt-in --mode rowplan
    make -C /path/to/rowplan-opt-in GAME_ROOT="$PWD" check

The `packed` comparison is the existing optional packed-span renderer, not a change to the normal game build. No executable, game data, firmware, texture data, recordings or native output is included.
