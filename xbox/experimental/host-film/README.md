# Untimed native-host diagnostic recording

This is an opt-in Linux application-output recorder, not an Xbox or
release feature. It stores only the logical RGBA bytes submitted to
SDL's software presenter and the final stereo samples the original SDL
audio callback would submit. It does not use a mixed-in track, claim a
physical window or DAC recording, or measure hardware frame pacing.
The normal game, its source art, its menus and its audio mix are not
implemented here.

The host integration starts the recorder before playing, observes a
successful presentation, copies the final audio buffer without blocking
its callback, and uses one monotonic clock. Recording and storage errors
fail closed. The editor retains only actual source frames, maps the
frame timestamps onto the captured device sample clock, and stores
untouched recorded PCM intervals before AAC encoding. When the explicit
diagnostic clock marked operator inspection waits, the editor can remove
those intervals from *both* streams using the same clock. No time spent
inspecting is playable progress. Any delivered native diagnostic clip
must disclose that treatment.

Run the independent synthetic frame/audio synchronization and
fail-closed packaging control on Linux with SDL2 development headers,
a C11 compiler and FFmpeg/ffprobe:

    python3 test-synthetic-film.py

That test is not original gameplay and must not be presented as
footage. The game mode of the encoder separately needs original title,
main-menu and actual live-action markers from the original port and
does not accept the synthetic data. Keep every capture, raw audio and
texture command tape private. No production default references this
diagnostic.
