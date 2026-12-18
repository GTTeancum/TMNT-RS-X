# Authored HealthRegen is used: native host contract

Source-only map of the native owners needed by the authored Enemy healing rule.

## Positive authored evidence

Private inspector walked 524 owned content entries (458 Actor2d
entries and 66 Scene2d records), 6,772 top-level scene rows in
serializer order, 3,221 accepted Character prefix observations across
selected entries, and zero rejected prefixes. It derives Character
membership from serializer Read calls, validates bounded ParisObject
prefixes from the start and the typed fields immediately after the
regen controls. No marker search, asset-name kind mapping, or guessed
flags from derived tails. It does not certify every subtype tail or
runtime reachability of every placed instance.

| Typed positive fields | Templates | Inline scene rows | Amount | Interval | Radius |
| --- | ---: | ---: | ---: | ---: | ---: |
| EnemyEvasive / BugTank | 1 | 9 | 5 | 2 s | 150 |
| Enemy / SymbioteGoon | 1 | 24 | 1 | 8 s | 0 |
| Wolverine / IPlayer | 1 | 0 | 1 | 10 s | 0 |

All 36 have enabled, positive signed Int32 amount, ordered positive
interval and nonempty authored FX path. Wolverine **does not** admit
to generic regen: Character.Reset excludes IPlayer and Wolverine
separately overrides Player.HealthRefillDelay/Amount (actual InCombat
and passive-unlocked condition). Examples of strength of positive
proof: Level07_part02 ordered EnemyEvasive row 72, Level09 ordinary
Enemy row 44, both zero-based. No scene/actor identity is a rule.

## Actual host anchors, not mounts

- **Lifecycle:** Character.Reset owns typed indefinite status Add;
  Character.Tick owns status updates. Native enemyReset→charReset and
  Character Tick after shake are the corresponding single scheduling
  points. EnemyEvasive inherits the owner. Positive metadata cannot
  supply missing Character StatusEffectList, actual typed initialization,
  or supported reset/StartDeath; no separate clock in Enemy/Player.
- **Active scene / cohort:** current active Scene2d at pulse time, not
  actor's attached scene. Native game.c selected local scene pointer
  drives sceneTick (6117) and room transition (6169); expose that
  actual owner in selected product context, don't infer it just from
  callback Scene unless equality is proven for every enabled path.
  Enemy nonpool registration appends at enemy.c:5201, pool joins at
  scene.c:359. Scene append and stable removal/compaction at
  scene.c:72–114 provide a real ordered native list. Source walks
  cached cohort of assignable-to-Enemy from GameObject2dList, not
  current wave. A bounded visit of real registered Enemy handles
  can reuse this owner; fresh walk would need equivalent stable
  membership through virtual callbacks and FX registration. No
  persistent secondary registry. Native OBJ_ENEMY is outer dispatch,
  not proof of every derived game type or which virtuals are valid.
- **Eligibility:** Character.IsKO forwards nonvirtually to IsDead;
  source also checks actual live virtual IsDead separately. Base
  DamageTaker.IsDead is HP<=0. Native Character.hp supports that
  ordinary typed base case, not overridden or linked health. Source
  Actor2d.IsInsidePit reads actual body's retained flag; native
  col.insidePit is candidate under body parity, not a position guess.
  Actual IsDespawning is virtual; no blanket native spawn-state alias.
- **Two visibility values:** cohort uses retained IsVisibleOnScreen
  (native corresponding field obj.visibleOnScreen under proven
  matching cache owners; no fresh visibility query). PlayHealFX
  separately tests actual animator exists/animator.Visible, then Active.
  Native anim.visible plus valid animator is the analogous backing
  field, not render composite visible/blink gates and not cohort visibility.
- **HP:** Character HP/MaxHP come from its real IHealthStat via
  DamageTaker. Base Heal clamps signed amount to MaxHP−HP and uses
  actual setter even for a zero add. Native Character embedded hp/maxHP
  is candidate for typed ordinary health. Native player.c:4765–4768
  already applies matching base clamp arithmetic to a boss bounce;
  not a generic virtual healer, and no alias to Player seat HP or
  linked hurtOwner.
- **FX:** source Character.PlayFX spawns via actual recipient path
  at recipient live position plus unmirrored authored offset; sets zero
  attachment offset before linking, no facing inheritance, then plays
  Active once at speed 1 with empty animator mixer arg. Empty recipient
  path omits creation but visible/active branch still starts its flash.
  Native fxSpawn/fxSetLink/fxPlay are actual owners conditional on
  product path+pool compatibility. Character.Init builds heal flash
  mode 0 with own nontransparent RegenFlashFxCustomColor else
  actual GameSettings.RegenFxFlashColor. Also actual RegenSlash
  fade-in/out durations, zero holds, RegenFxFlashDefaultOpacityStepCount.
  Native createPulse (tintedflash.c:96) and
  charStartTintedFlash(..., FLASH_PLAY_ONCE) are candidate existing
  builder/owner; verify math and authored params, not player-low-HP
  blink or an alternate shader.

The exact combined Character/status, active context, typed roster,
authored HealthStat and FX providers are not mounted. Pinned native
port absence is distinct from original TMNT retail exclusivity
(not compared). No code splice, test, build or export.
