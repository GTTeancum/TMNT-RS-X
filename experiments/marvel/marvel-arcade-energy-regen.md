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
  getters in that order. A real hero passive can change this value (the
  CaptainAmerica override proves it); no null/default partner or hero
  special case is synthesized here.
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
