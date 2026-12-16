# Local co-op development build

This private experiment keeps the pinned game logic and owned assets. The ordinary Xbox build does not enable it. To stage a separate local-play-only build, use `make -C xbox LOCAL_COOP=1 BUILD=/path/to/private/build stage`. The normal Xbox link script recognizes that stage's opt-in marker. No Xbox Live or System Link changes are made.

Story and Arcade use their existing Character Select. With multiple controllers attached it shows the first four original panels. Extra players press Start or A to join, choose an available hero, and ready individually. P1 launches once all joined players have readied. Survival and the tutorial retain their own controls, and the one-player menu and gameplay route remain unchanged.

The original Xbox White button uses the existing cheer/revive action. Left trigger still taunts. Controller disconnection clears input but leaves that player's slot assigned; reconnect on the same physical port, release held controls, and then play on. No late join from an unassigned mid-stage slot. Joined controllers can pause, and one failed player does not trigger team game-over. A team continue retains each player's score and restarts lives using the existing continue flow.

Use only a private, prepared asset directory for the headless controls:

```sh
bash xbox/tools/test-local-coop.sh /path/to/TMN3DS /path/to/this/checkout/host-coop-tests /path/to/private/build/stage
```

The controls distinguish original game state and authored wave selection from live visual, audio, and hardware verification. The optional build refuses a party that cannot reserve eight MiB after loading, rather than silently substituting a solo stage. The reserve is a fail-closed policy, not a measured guarantee of four-player load peaks or Xbox frame rate.
