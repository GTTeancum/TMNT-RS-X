# Native 32-bit SDL atomics (optional)

The pinned nxdk version of SDL2 normally implements integer and pointer atomics with a small shared table of locks. This experiment compiles SDL's own native 32-bit implementation for the original Xbox CPU instead. It is a synchronization change, not a renderer or audio rewrite.

The normal Xbox build remains unchanged. To test this option, activate the same nxdk/LLVM environment described in `xbox/README.md`, with `llvm-ar` and `llvm-nm` on PATH. Start at the repository root:

```sh
git apply --check xbox/experimental/native-atomics/enable.patch
git apply xbox/experimental/native-atomics/enable.patch
make -C xbox check
TMNT_SDL_ATOMICS=native32 make -C xbox BUILD="$PWD/build-native32"
```

The patch adds an opt-in build switch. Even with the patch applied, omitting the switch builds with the original SDK library. To remove the switch from your working tree, use `git apply -R xbox/experimental/native-atomics/enable.patch`.

The build recompiles the pinned, unmodified `SDL_atomic.c`; it does not modify the installed SDK. It checks the Xbox type widths and alignment, native lock-free width, and the SDL exports. Before substituting a local library, it verifies that the old object matches the active compiler and that every other archive member and the order are unchanged. A mismatch stops the build. The archive is a build artifact; do not commit it or include the SDK in a source distribution.

A POSIX host can run the API regression checks separately:

```sh
bash xbox/experimental/native-atomics/check-host.sh
```

These tests cover return values, unsuccessful compare-and-swap, integer and pointer updates, contended counters, and ordered publication in both backends. They are not an Xbox speed test. The candidate has completed ordinary Episode 1 combat and a normal Game Over → Retry path in a 64 MiB emulator. That does not establish the cause of earlier freezes, a complete playthrough, or physical-console performance.
