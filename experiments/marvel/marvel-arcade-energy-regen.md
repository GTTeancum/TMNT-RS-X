# HardFocus and Concentration: existing Player energy recovery

`Player.DoRegen` is downstream of actual Player.Tick, not an independent
clock or an attack result. In the live-current-hero positive-HP slice of
Tick, after health recovery and the passive-action branch, 0x041a calls
DoRegen on this actor. This is not inside the passive action HasControl
test. 0x041f–043b independently checks the actual SecondaryPlayer and its
raw Active flag, then calls its real virtual DoRegen when present/inactive.
Do not borrow the health Vampire option's separate reserve exclusion here.
No new player/scene order, network admission or freeze policy is introduced.

- HardFocus is live Arcade ActiveProfile positive slot 5. It only bypasses
  the energy branch if actual inherited EnableHealthRegen is false.
  Otherwise obtain this actor's bound HeroInfo, add full dt to that slot's
  float EnergyRegenTimer, and select real Character.HealthRegenInterval if
  enabled or authored GameSettings.EnergyRegenInterval otherwise. Do not
  gate the timer on energy being below max. A due comparison includes
  equality and excludes unordered values. At most one increment occurs,
  and the exact original reset after the energy setter discards overshoot.
- Re-read EnableHealthRegen before choosing the due amount. Enabled uses
  Character.HealthRegenAmount; otherwise call real GetDuoEnergyRegenAmount,
  which is signed Max of current and secondary virtual EnergyRegenAmount
  getters in that order. The second getter resolves actual active scene
  registration keyed by this PlayerInfo, indexed by
  `(seat.CurrentHeroIndex + 1) % HeroLimit`, not by this body's fixed index.
  Thus when Tick also calls DoRegen on that same inactive reserve and ownership
  is unchanged, reserve DoRegen reads the **same reserve's virtual amount
  twice**. Do not compute a symmetric two-member max, cache the second read,
  or look up a new partner relative to the executing body. A real virtual
  hero passive can change either call (the CaptainAmerica override proves
  it); no null/default partner or hero special case is synthesized here.
- Concentration is independently live Arcade ActiveProfile positive slot 2.
  If enabled, multiply whichever integer amount was selected by the authored
  integer GameSettings.EnergyRegenConcentrationMultiplier. Signed integer
  addition and multiply are unchecked I4 in the originating IL. Do not
  change interval/timer or blend gains. Read/set via actual Player.Energy:
  it owns cheat/max clamp and the retained HeroInfo setter/notification.
  Zero the original captured HeroInfo timer after the setter, not before.
- Finish through actual RegenAmmo every admitted call, even when HardFocus
  suppressed energy or energy wasn't due. Re-read the actor's current
  attached HeroInfo for this call rather than reusing the timer reference.
  Shared authoritative ammo gates, PowerAttack state, due cooldown/refill
  and symbolic message remain that existing owner. StartLevel's local-owner
  timer zero is another existing lifecycle operation, not this Arcade rule.

Native main player.c (3346e69) retains its own ninja power path:
`updateNinjaPowerStacks`/gain feedback and combat charging are not this
passive dual-hero timer or energy owner, and stay untouched. The source-only
leaf plugs into the opted-in Marvel Player Tick's existing callback phase,
only once a real fixed HeroInfo provider, actual product settings/modifier
and held-player services exist. It uses no cooked types, fake reserve,
timer storage, guessed authored values or ammo replacement. No testing,
build, export, playback or push.

## Actual setter and feedback binding (no second store)

- The three alternate gain inputs are Character properties populated by
  `CharacterReadWriter.Read` (EnableHealthRegen, HealthRegenAmount,
  HealthRegenInterval). They are *reads* in this feature, not permission to
  call common Character HP/regen setters. `Player.SetPlayerInfo` binds the
  fixed HeroInfo by this body's PlayerIndex; its CurrentHeroInfo accessor
  returns that attachment, not a re-resolution through the active seat.
- Reuse `Player.Energy` at this call site, then the same raw fixed
  `GamePlayerHeroInfo.Energy` setter that charge/start-level code already
  needs. Actor read considers the actual visible cheat and actor max; actor
  write clamps against actual actor max before invoking the fixed setter.
  The fixed setter reads authored EnergyPerBar first, derives previous
  bar quotient from raw backing Energy, clamps/stores raw Energy to slot
  bounds, derives new quotient, and only if increased sends the actual
  EnergyBarFilled event synchronously (null sender, actual owning
  GamePlayerInfo payload, local/nonreliable). It divides by authored EnergyPerBar
  directly; malformed zero is not licensed to use a fallback. A local typed
  CharacterSelectionPanel compares owner identity and energy-bar visibility
  before using its actual flash. The timer zero follows these effects.
- Do not conflate that event with actor `PostTick` refresh. After shared
  Character post-work and scene freeze gate, that observer checks
  _oldEnergy and uses actor-visible Energy with GetEnergyBarCount
  (divisor max(1, EnergyPerBar), unlike the slot setter). A genuine bar gain
  after initialized old value requests controller rumble, then the authored
  per-hero bar 1/2/other sound. Refresh + trailing caller re-read update
  the existing presentation observer; no resource storage belongs there.
  Current native `playerPostTick` is a viable existing insertion *phase*
  for this missing opted-in product observer, not evidence it owns these
  values already. Its NinjaPower gain helper emits separate TMNT FX,
  stack sounds, and flash; reuse shared sound/dispatch primitives, not this
  helper. Native `sceneBroadcast` is synchronous reverse-linked but has
  its own listener surface; wire the typed product recipient/seat/context
  before using it, never route a raw retail message number to it.
- Actual ammo continuation uses virtual `CanRegenAmmo`: base authority,
  Ammo != MaxAmmo, and not this actor's virtual PowerAttackState. Existing
  subtype rules still run (BetaRayBill inspects its real hammer). On allowed
  path mutate retained slot AmmoRefillCooldown by -dt, and on ordered <=0
  use this same captured slot's clamping Ammo setter to MaxAmmo before
  synchronous local AmmoRefilled with the actual PlayerInfo. Do not go
  through a new generic cooldown/input loop, a fresh active hero,
  or Energy/NinjaPower storage. Actor's later StartAmmoGainFX does nothing
  in original source and is not a second refill or flash.

No extra adapter is supplied: the sole missing ownership is the actual typed
fixed-slot resource and its dispatch provider; the existing regen leaf should
call that when it exists.
