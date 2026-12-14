# Experimental graphics paths

These modules are being evaluated for the original Xbox renderer. The ordinary Xbox target still uses the cached CPU renderer. The tests below verify the specified source operations; they do not establish game speed or visual parity on a console.

**Texture uploads.** An original 3DS texture and an Xbox 8-bit swizzled texture use the same Morton order *inside* an 8×8 tile. The helper copies complete 64-byte tiles to their Xbox addresses instead of scattering individual byte writes across a write-combined destination. It handles uncompressed L8/A8, packed L4, and the port's lossless L8 tile dictionaries without a second full-size image. The host control compares each output index and the used-color bitmap to a scalar implementation, including on rectangular textures.

**Material classification.** The material helper records which palette entries have fractional alpha and conservatively restricts them by the draw's alpha test and clipped sampling bounds. It does not enable approximate hardware blending, edit assets or change the game's draw order.

Run the host controls from the repository root (a POSIX host and C compiler are sufficient):

    cc -O2 -std=gnu11 -I xbox/render xbox/experimental/texture-upload/native-check.c xbox/experimental/texture-upload/control.c -o /tmp/tmnt-tile-check
    /tmp/tmnt-tile-check
    cc -O2 -std=gnu11 xbox/experimental/material/test.c -o /tmp/tmnt-material-check
    /tmp/tmnt-material-check
