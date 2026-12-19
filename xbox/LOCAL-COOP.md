# Local co-op development build

This private experiment keeps the pinned game logic and owned assets. The ordinary Xbox build does not enable it. To stage a separate local-play-only build, use `make -C xbox LOCAL_COOP=1 BUILD=/path/to/private/build stage`. The normal Xbox link script recognizes that stage's opt-in marker. No Xbox Live or System Link changes are made.

Story and Arcade use their existing Character Select. With multiple controllers attached it shows the first four original panels. Extra players press Start or A to join, choose an available hero, and ready individually. P1 launches once all joined players have readied. Survival and the tutorial retain their own controls, and the one-player menu and gameplay route remain unchanged.

The original Xbox White button uses the existing cheer/revive action. Left trigger still taunts. Controller disconnection clears input but leaves that player's slot assigned; reconnect on the same verified physical port, release held controls, and then play on. No late join from an unassigned mid-stage slot. Joined controllers can pause, and one failed player does not trigger team game-over. A team continue retains each player's score and restarts lives using the existing continue flow.

The test target is four pads connected directly to the Xbox's numbered ports. The opt-in adapter matches a unique SDL instance to a current pinned nxdk XID UID while holding the same joystick lock as USB detection. It copies only the port label from a direct root connection, or the stock single internal four-port hub topology when the kernel identifies it. It rejects missing, ambiguous, or external-hub paths rather than treating SDL's enumeration fallback as a physical port. No SDK or default-path change is needed. Real four-port XID behavior still needs console validation.

### Private xemu controller-hub profile (off by default)

For a separate CPU test build only, use
`make -C xbox LOCAL_COOP=1 XEMU_XID_HUB=1 BUILD=/path/to/private/build`
with the normal pinned SDK. This requires a local co-op stage and adds one
runtime-only define. It does not change the normal, solo or stock co-op builds.

xemu 0.8.140 maps both keyboard-backed and SDL-backed controllers behind
a three-port expansion hub on each daughterboard port. This profile
recognizes only the pinned virtual Duke and S descriptor pairs on leaf 1,
below the matching three-port hub and a flagged four-port daughterboard
on OHCI 1. It verifies both hub descriptors, keeps the unique UID and
console-root checks, and never treats leaf 2/3, a keyboard or an SDL index
as a console port. Seats retain first-admission order; after reconnect
each verified console port retains its prior seat. A previous direct-path
test did not exercise this extra hop.

This does **not** identify physical controller hubs. Before widening stock
admission, capture each genuine S and Duke directly on each port of Xbox
boards with and without the internal USB hub flag. Record actual parent
chains, hub counts, USB IDs/revisions, XID descriptors and mapped roots
before and after replug, including expansion devices. Check an ordinary
external hub as a negative control. Do not promote an indistinguishable
external topology. Verify P1 input, P2 neutral replug, independent P3/P4
actions and the original HUD in an occupied stage before claiming live play.

Use only a private, prepared asset directory for the headless controls:

```sh
bash xbox/tools/test-local-coop.sh /path/to/TMN3DS /path/to/this/checkout/host-coop-tests /path/to/private/build/stage
```

For the native Linux original-app proof, use SDL 2.24+ and zlib development
headers, Python 3.9+, and a C compiler. Keep the pinned nxdk debug font
available through its lib directory:

```sh
python3 -B xbox/tools/test-local-coop-native.py /path/to/private/build/stage \
  /path/to/TMN3DS /usr/include "$PWD/coop-host-test-2p" \
  --headers "$NXDK_DIR/lib" --seats 1,2
python3 -B xbox/tools/test-local-coop-native.py /path/to/private/build/stage \
  /path/to/TMN3DS /usr/include "$PWD/coop-host-test-3p" \
  --headers "$NXDK_DIR/lib" --seats 1,3,4 --replug-seat 3
```

The original title, character selection and an authored occupied Episode 1
fight passed with two, three and four independent virtual pads. Two and
three selected the same opening wave with the 2–3-player category. The
sparse three-player run removed and reattached a real SDL virtual device
without shifting the actors or HUD. The fixture supplies its root identity;
it is not evidence about physical XID enumeration. The host model also
checks slot independence, shared wave selection, revive, team wipe, and
room carry against the pinned game code.

The opt-in build refuses a party that cannot reserve eight MiB after
loading, rather than silently substituting a solo stage. Three additional
player/HUD objects cost about 177 KiB plus roughly 6 MiB of resident voice
banks for the proved four-turtle party, before textures, room loading
overlap, and GPU targets. The reserve is not a measured guarantee.

Before enabling by default, validate on a stock 64 MiB Xbox:

1. Join four direct pads from the real menu and check a busy Episode 1 fight.
2. Unplug P2 while it holds attack and P3/P4 do distinct actions. Replug P2
   at the same root port while held. The original slot/HUD should remain
   stable, and resume only after release and a fresh press. Check pause
   and the White-button cooperative revive on real controllers.
3. Measure peak memory and allocation failures during cold loading, a
   room transfer and repeated retry/return cycles with GPU and audio active.
   Confirm the reserve and no memory growth before making a hardware claim.

### Stereo-fix integration candidate

This branch combines the same standard, analog-AC97 stereo sound-effect fix
used in the solo Episode 1 clear with the existing local-co-op engine overlay.
Use a new build directory for each profile:

```sh
# Full-data xemu candidate, including the pinned xemu controller hub recognition.
make -C xbox LOCAL_COOP=1 XEMU_XID_HUB=1 BUILD="$PWD/build-coop-xemu" all

# Original Xbox profile; does not accept the emulator-only nested-hub signature.
make -C xbox LOCAL_COOP=1 BUILD="$PWD/build-coop-console" all
```

Use the same owned, complete campaign data; the co-op build changes the
executable only. There is no extra audio buffer, debug map jump, telemetry,
GPU experiment, or save/data migration in this branch. The ordinary build
remains available without `LOCAL_COOP=1`. Use the xemu profile for xemu
controller mapping, not as a physical Xbox compatibility verdict.

Integration evidence: both Xbox profiles link. The exact integrated staged
engine passed the Linux original-menu-to-Episode-1 scenario with four separate
SDL virtual pads, distinct actions, four HUDs, and P2 detach/reattach with
release gating while the other players continued. The solo gameplay trace
matched 220 rows, and the Story/Arcade logic checks passed. The xemu Xbox
executable was passively booted with opening audio; this is not a live
four-controller xemu run, physical console validation, or a stutter verdict.
