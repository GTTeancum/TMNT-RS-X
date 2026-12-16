# Untimed SDL software viewport witness

This opt-in host-only companion reads the actual default window drawing target
between the normal renderer copy and `SDL_RenderPresent`, then associates the
readback with the ordinary completed present and TCR2 stamp. It never reads an
Xbox framebuffer, claims physical scanout, collects audio, or selects game input.
The renderer must be SDL2 software with the default window target; a different
texture render target, invalid identity or failed read fails closed. The ordinary
makefiles and platform defaults do not select this source.

The default 400×240 logical view occupies a 640×384 viewport inside the 640×480
window in the qualified configuration. The SDL2 readback may intentionally leave
pixels outside the viewport untouched; sentinel pixels are not observed bars.
This probe checks real window-target color only: original full logical RGBA and
D24 are checked independently by ordered TCR2 replay. No capture-qualified
execution can be used as a performance benchmark.

To test only detached synthetic pixels, use an empty scratch directory and SDL2
development headers. Build `owner-witness.c` and `test-owner-witness.c` together
with `cc -std=c11 -O2 -Wall -Wextra -Werror $(pkg-config --cflags sdl2) …
$(pkg-config --libs sdl2)` and run with `SDL_VIDEODRIVER=dummy` and
`SDL_RENDER_DRIVER=software`. Tests check spatial sampling, output identity,
consecutive association and refusal of an explicit foreign target. They do not
run any title, player input, guest, or proprietary asset. Do not distribute
readback files or private runtime/launcher additions as source.
