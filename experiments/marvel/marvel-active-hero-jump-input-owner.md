# Exact owner for Marvel's airborne Jump-held latch

**Reusable native carrier: PlayerInput.** The current frame already carries
both effective device-side held and newly pressed Jump bits. Flight does not
need another device read, timer, release event, or controller counter.
However, the actual active hero / player-seat / typed CharacterInfo binding
is not installed in pinned native main, so no live patch is justified.

## Binding and effective controller predicates

- Managed Player.SetPlayerInfo 0x000e stores actual seat PlayerInfo.
  It sets this actor's _heroInfo from that seat's Heroes[PlayerIndex]
  (0x001b–0x0032), and _characterInfo from that **particular hero record**
  (0x0061–0x006d). It does not reselect the seat's current hero for every
  actor query. Player.get_Controller derives GamePlayerController from
  registered seat PlayerInfo. Hero presence, authored Flying, active
  role and controller presence are different facts. Player.Reset nulls
  those actor links; handoff is not implied by retained native input.
- Player.IsActiveHero: real actor Active, actual FSM not source Inactive
  state 0, real seat present, seat CurrentHeroIndex equals this actor's
  PlayerIndex. Player.IsActivePlayerObject then asks actual HP > 0.
  Seat CurrentHeroIndex changes through the actor switch owner (and
  replication/reset, unbound here). Outgoing hero can still be active
  visually and carry same seat controller, but cannot pass the held
  action gate. Reuse existing pure Marvel partner predicates once actual
  owners exist. Native playerHasControl (player.c:9076–9079) gates other
  state numbers and has no seat-slot ownership check; neither it nor
  Scene's active-player list authenticates current hero.
- Player.IsTriggered(JumpAction) (held) checks real controller, virtual
  IsActivePlayerObject, then false if Scene HUD is a paused MainHUD;
  otherwise delegates to that controller's actual mapped action.
  Player.IsJustTriggered used for buffer refresh has controller and
  paused MainHUD checks, but **not** that active-player predicate.
  Source ShouldJump applies its own HasControl/flight/room-exit/authority/
  KO policy before nonconsuming retained buffer. Do not unify the held,
  new-press, or retained-buffer policies. Missing typed provider/frame
  publication is not proof of no controller.

## Latch lifetime and native data seam

- Source StateJump constructor 0x0144–0x0156 **assigns** effective
  Jump-held. On each actual StateJump Tick 0x01c1–0x01d6 samples the
  same effective held predicate; false clears and true leaves existing
  latch unchanged. This occurs **before** CheckHeroSwap at 0x01dc,
  movement and the eventual negative-speed branch reading it at 0x03a8.
  A release followed by a re-press cannot rearm this latch during that
  Jump; re-press can still populate the distinct ordinary Jump buffer.
  Pause is not a fabricated release: only a real StateJump Tick samples
  an effective false. No state tick means no latch mutation. Actor
  activation clears actual back buffers (Activate 0x011c) before
  SelectActivatedState; don't copy outgoing latch as part of seat
  identity switch or treat clearing the buffer as synthesizing a latch
  field clear. A genuine new Jump constructor samples independently.
- Native player.h:102–120 declares PlayerInput.held & pressed masks
  including PLAYER_BUTTON_JUMP. game.c:280–304 maps actual sampled
  physical input to those masks; game.c:6092–6117 constructs the frame
  (recording input substitution occurs first when enabled) and publishes
  it with playerSetInput before Scene.Tick. Native Player already borrows
  input via in (player.h:190), read by ctxOf/held/pressed
  (player.c:96,265–266). This is frame input, not ownership or a
  persistent source latch. Use it inside the existing frame's dispatch;
  never retain its pointer across ticks, copy outgoing hero's pointer
  into seat storage, or poll controller again to reconstruct held input.
- Source held latch must be persistent on the actual Player Jump owner;
  retain only the bool across ticks. Native isFullJump release heuristic
  (player.c:1930,2323,9229) does not sample on each Jump constructor, binds
  raw held, and is written elsewhere. It is not a qualified inverse.
  When actual actor/seat/context are installed, read current frame's held
  bit through the managed virtual held gates at native StateJump
  constructor (1895+) and first actual tick (1927+) before using the
  established flight descent leaf. Keep paused/active-role proof separate
  from raw frame availability; no generic body query or clock changes.
- Native action buffer stays BUFFER_JUMP (symbol, native 2 vs managed 3);
  uses PlayerInput.pressed to refresh at player.c:344–345 and current
  timer >0 to consume at 268–275. Retained pre-refresh exit reads that
  same buffer, not the new held latch or another poll. Physical landing
  and scene-freeze logic remain native; scene.c:965–976 takes a distinct
  freeze-frame-only branch, not normal Jump state tick.

Missing binding is explicit: product current-seat and actor-index/HP/FSM
predicate, typed hero ownership/capability, real frame-input registration
for that same controller/actor, and matching actual MainHUD/paused gate
when state ticks. Do not implement per-actor global pointers, assumed
virtual defaults, or duplicate active-hero/input systems to paper over
them. No native edit, build, test, asset export or push.
