# Local co-op development build

This private experiment keeps the pinned game logic and owned assets. The ordinary Xbox build does not enable it. To stage a separate local-play-only build, use `make -C xbox LOCAL_COOP=1 BUILD=/path/to/private/build stage`. The normal Xbox link script recognizes that stage's opt-in marker. No Xbox Live or System Link changes are made.

Story and Arcade use their existing Character Select. With multiple controllers attached it shows the first four original panels. Extra players press Start or A to join, choose an available hero, and ready individually. P1 launches once all joined players have readied. Survival and the tutorial retain their own controls, and the one-player menu and gameplay route remain unchanged.

The original Xbox White button uses the existing cheer/revive action. Left trigger still taunts. Controller disconnection clears input but leaves that player's slot assigned; reconnect on the same verified physical port, release held controls, and then play on. No late join from an unassigned mid-stage slot. Joined controllers can pause, and one failed player does not trigger team game-over. A team continue retains each player's score and restarts lives using the existing continue flow.

The test target is four pads connected directly to the Xbox's numbered ports. The opt-in adapter matches a unique SDL instance to a current pinned nxdk XID UID while holding the same joystick lock as USB detection. It copies only the port label from a direct root connection, or the stock single internal four-port hub topology when the kernel identifies it. It rejects missing, ambiguous, or external-hub paths rather than treating SDL's enumeration fallback as a physical port. No SDK or default-path change is needed. Real four-port XID behavior still needs console validation.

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
