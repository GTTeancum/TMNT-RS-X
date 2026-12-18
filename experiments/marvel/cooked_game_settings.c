#include "cooked_game_settings.h"
#include <string.h>

#define PS "ParisSerializer."
typedef enum Wire {
    W_B,W_BYTE,W_I,W_F,W_S,W_G,W_COLOR,W_DIFI,W_DIFF,W_RANGE,W_V2,W_V3,W_IMP,W_RECT,
    W_ANIM,W_VAULT_ID,W_CHARACTER,W_PALETTE,W_MUSIC,W_KDID,
    W_GROUPS,W_MOVE_LIST,W_CORPS,W_STR_LIST,W_VAULT,W_DAMAGE,
    W_HERO_RANK,W_KNOCKDOWN,W_NETWORK,W_TEAM_RANK
} Wire;

typedef struct Desc { const char *name; Wire w; } Desc;
#define D(name,wire) {#name,W_##wire}
#define END {NULL,W_I}

/* GlobalSettings adds no fields before this ordered concrete reader. */
static const Desc settings[]={
    D(ArcadeScoreForContinue,I),  D(ArcadeStartingContinueCount,DIFI),
    D(ArmoredShakeAmplitude,F),  D(ArmoredShakeDuration,F),
    D(ArmoredShakeFrequency,F),  D(ArmorFadeOutDuration,F),
    D(ArmorFlashColor,COLOR),  D(AttackGroups,GROUPS),
    D(AttackRisingInputBufferDuration,F),  D(BackAttackBackDetectionDepth,RANGE),
    D(BackAttackBackDetectionLength,F),  D(BackAttackFrontDetectionDepth,RANGE),
    D(BackAttackFrontDetectionLength,F),  D(BasicMoveList,MOVE_LIST),
    D(BlockParryWindowDuration,DIFF),  D(BlockShakeAmplitude,F),
    D(BlockShakeDuration,F),  D(BlockShakeFrequency,F),
    D(BossHUDEnabled,B),  D(BossPostDeathWaitDuration,F),
    D(BurningFlashBlendDuration,F),  D(BurningFlashEndColor,COLOR),
    D(BurningFlashEndDuration,F),  D(BurningFlashHoldDuration,F),
    D(BurningFlashStartColor,COLOR),  D(BurningFlashStartDuration,F),
    D(CombatRingAttackSlots,DIFI),  D(CombatRingBuzzArea,RECT),
    D(CombatRingBuzzMinDistFromOtherSlots,F),  D(CombatRingBuzzMinDistFromOwner,F),
    D(CombatRingSlotCloseOffset,F),  D(CombatRingSlotFarOffset,F),
    D(CombatRingSlotMediumOffset,F),  D(CombatRingTokenBaseCooldown,DIFF),
    D(CombatRingTokenPlayerHighHPCooldown,F),  D(CombatRingTokenPlayerLowHPCooldown,F),
    D(CombatRingTokenPlayerMaxHPCooldown,F),  D(CombatRingTokenPlayerMedHPCooldown,F),
    D(CombatRingTokens,DIFI),  D(CombatRingWaitSlotOffset,V2),
    D(ComboExpirationTime,F),  D(ComboExpirationWarningBlinkFrequency,F),
    D(ComboExpirationWarningTime,F),  D(ComboStringToReach,I),
    D(CorpsFiles,CORPS),  D(CosmicCubePickups,STR_LIST),
    D(CosmicDamageAdditionalHits,I),  D(CosmicDamageInterval,F),
    D(CosmicVaultItems,VAULT),  D(DamageCriticalMultiplier,F),
    D(DamageDifficultyMultiplier,DIFF),  D(DamageDisplayPlayerAttackerArmorColor,COLOR),
    D(DamageDisplayPlayerAttackerArmorOutlineColor,COLOR),  D(DamageDisplayPlayerAttackerBurnColor,COLOR),
    D(DamageDisplayPlayerAttackerBurnOutlineColor,COLOR),  D(DamageDisplayPlayerAttackerColor,COLOR),
    D(DamageDisplayPlayerAttackerCosmicColor,COLOR),  D(DamageDisplayPlayerAttackerCosmicOutlineColor,COLOR),
    D(DamageDisplayPlayerAttackerCritColor,COLOR),  D(DamageDisplayPlayerAttackerShockColor,COLOR),
    D(DamageDisplayPlayerAttackerShockOutlineColor,COLOR),  D(DamageDisplayPlayerAttackerSonicColor,COLOR),
    D(DamageDisplayPlayerAttackerSonicOutlineColor,COLOR),  D(DamageDisplayPlayerDefenderColor,COLOR),
    D(DamageDisplayPlayerDefenderCritColor,COLOR),  D(DamagedTargetMaxRange,F),
    D(DamageResistMultiplier,F),  D(DamageTypes,DAMAGE),
    D(DeathBlinkDuration,F),  D(DeathBlinkInterval,F),
    D(DefaultAttackDepth,RANGE),  D(DefaultCharacters,STR_LIST),
    D(DefaultHurtDuration,F),  D(DefaultPushbackImpulse,IMP),
    D(DefaultVulnerabilityDepth,RANGE),  D(DiveKickGravity,F),
    D(DiveKickGroundImpactFreeze,F),  D(DiveKickGroundImpactHeight,F),
    D(DiveKickGroundImpactReach,V2),  D(DiveKickGroundImpactShakeDuration,F),
    D(DiveKickGroundImpactShakeIntensity,V2),  D(DiveKickInitialVerticalSpeed,F),
    D(DodgeAcceleration,F),  D(DodgeDeceleration,F),
    D(DodgePerfectWindowDuration,F),  D(DodgeSpeed,F),
    D(DoubleHPMultiplier,I),  D(EnemyComboLungeAccel,F),
    D(EnemyComboLungeExtraReach,F),  D(EnemyComboLungeSpeed,F),
    D(EnemyDeathDimEndColor,COLOR),  D(EnemyDeathDimFadeInDuration,F),
    D(EnemyDeathDimStartColor,COLOR),  D(EnemyDeathFlashBlendDuration,F),
    D(EnemyDeathFlashBlendStepCount,I),  D(EnemyDeathFlashEndDuration,F),
    D(EnemyDeathFlashEndStepCount,I),  D(EnemyDeathFlashFlashEndColor,COLOR),
    D(EnemyDeathFlashFlashStartColor,COLOR),  D(EnemyDeathFlashHoldDuration,F),
    D(EnemyDeathFlashPreFlashColor,COLOR),  D(EnemyDeathFlashStartDuration,F),
    D(EnemyDeathFlashStartStepCount,I),  D(EnemyReachableHeight,F),
    D(EnemyStrongGrabReactionDuration,F),  D(EnemyWeakGrabReactionDuration,F),
    D(EnergyPerBar,I),  D(EnergyRegenConcentrationMultiplier,I),
    D(EnergyRegenCount,I),  D(EnergyRegenInterval,F),
    D(ExtraJumpDoubleTapTime,F),  D(FallInHoleDamage,I),
    D(FallInHoleDuration,F),  D(FallInHoleMessageDelay,F),
    D(FasterEnemiesDefaultMoveSpeedFactor,F),  D(FirstStageName,S),
    D(FlightFloorOffset,F),  D(FlightHomingLengthScale,F),
    D(FlightHomingRadiusScale,F),  D(FlightHomingSpeedScale,F),
    D(FlyingDragAcceleration,F),  D(FlyingDragDeceleration,F),
    D(FlyingZAcceleration,F),  D(FlyingZMaxSpeed,F),
    D(GameContextEntryPoint,S),  D(GameContextLogo,S),
    D(GameContextMainMenu,S),  D(GrabFacingDistanceThreshold,F),
    D(GrabHUDFlashInterval,F),  D(GrabHUDOffset,V2),
    D(GrabReactionLengthReductionPerInput,F),  D(GrabReactionMinimumLengthFactor,F),
    D(GrabReactionPushAwayShakeAmplitude,F),  D(GrabReactionPushAwayShakeDuration,F),
    D(GrabReactionPushAwayShakeFrequency,F),  D(GrabReactionShakeAmplitude,F),
    D(GrabReactionShakeDuration,F),  D(GrabReactionShakeFrequency,F),
    D(GrabTriggerDelay,F),  D(GravityAcceleration,F),
    D(GravityMaxSpeed,F),  D(HeroRanks,HERO_RANK),
    D(HeroSwapAttackHitComboPointEnergyReward,I),  D(HeroSwapAttackLinkTimeWindow,F),
    D(HeroSwapCancelIntoPowerAttackTimeWindow,F),  D(HeroSwapEnergyCost,I),
    D(HeroSwapFadeColor,COLOR),  D(HeroSwapFlashColor,COLOR),
    D(HeroSwapFreezeFrameSpriteFlashDuration,F),  D(HeroSwapFreezeFrameSwapAnimationDuration,F),
    D(HeroSwapFXDuration,F),  D(HitShakeAmplitude,F),
    D(HitShakeDuration,F),  D(HitShakeFrequency,F),
    D(HPRefillTickTime,DIFF),  D(InCombatTimer,F),
    D(InputBackBufferDuration,F),  D(InputMenuPauseBackBufferDuration,F),
    D(JumpGravityAcceleration,F),  D(JumpImpulse,F),
    D(JumpMoveAcceleration,F),  D(JumpPeakRequiredSpeed,F),
    D(KnockdownTypes,KNOCKDOWN),  D(KODurationMulti,F),
    D(KODurationSingle,F),  D(KOFallenHeroPath,S),
    D(MaxEnergyBarCount,I),  D(MaxHeroLimitPerPlayer,I),
    D(MaxHopStepSize,F),  D(NetworkChannels,NETWORK),
    D(OldSchoolSuperCost,I),  D(OpeningVideoPath,S),
    D(ParryShakeAmplitude,F),  D(ParryShakeDuration,F),
    D(ParryShakeFrequency,F),  D(ParryStaggerImpulse,IMP),
    D(ParryStaggerRange,F),  D(ParticleHitBlockedVFXPath,STR_LIST),
    D(ParticleHitCosmicFXPath,STR_LIST),  D(ParticleHitElectricVFXPath,STR_LIST),
    D(ParticleHitFireFXPath,STR_LIST),  D(ParticleHitFocusVFXPath,STR_LIST),
    D(ParticleHitLightVFXPath,STR_LIST),  D(ParticleHitParryFXPath,STR_LIST),
    D(ParticleHitSonicFXPath,STR_LIST),  D(PassiveAbilitiesUnlockRank,I),
    D(PassiveAbilityDefaultFlashColor,COLOR),  D(PassiveAbilityFlashDefaultFadeInDuration,F),
    D(PassiveAbilityFlashDefaultFadeOutDuration,F),  D(PassiveAbilityFlashDefaultOpacityStepCount,I),
    D(PlayerDefaultActorTemplate,S),  D(PlayerFallbackKnockdownType,KDID),
    D(PlayerGetUpInvulnerabilityDuration,F),  D(PlayerMoveSpeedFactorWhenReversing,F),
    D(PlayerPickupCollectionDepth,RANGE),  D(PlayerRespawnInvulnerabilityDuration,F),
    D(QuickHitCountForPlayerKnockdown,I),  D(QuickHitWindowDurationForPlayerKnockdown,F),
    D(RegenFxFlashColor,COLOR),  D(RegenFxFlashDefaultOpacityStepCount,I),
    D(RegenSlashFadeInDuration,F),  D(RegenSlashFadeOutDuration,F),
    D(ReinforcedBreakFlashColor,COLOR),  D(ReinforcedBreakFlashFadeOutDuration,F),
    D(ReinforcedBreakFXPath,S),  D(ReinforcedBreakShakeAmplitude,F),
    D(ReinforcedBreakShakeDuration,F),  D(ReinforcedBreakShakeFrequency,F),
    D(ReinforcedFlashColor,COLOR),  D(ReinforcedFlashFadeOutDuration,F),
    D(RoundOffAcceleration,F),  D(RoundOffDeceleration,F),
    D(RoundOffSpeed,F),  D(ShadowType,I),
    D(ShowPlayerIdDoubleTapTimer,F),  D(SlowedMovementSpeedFactor,F),
    D(SlowFxFlashColor,COLOR),  D(SlowFxFlashDefaultOpacityStepCount,I),
    D(SlowFxFlashFadeInDuration,F),  D(SlowFxFlashFadeOutDuration,F),
    D(SpecialActivationScreenDimInOutDuration,F),  D(SpecialActivationScreenDimOpacity,F),
    D(SpecialAttackReminderBlinkInDuration,F),  D(SpecialAttackReminderBlinkInterval,F),
    D(SpecialAttackReminderBlinkOutDuration,F),  D(SpecialAttackReminderDuration,F),
    D(SpecialAttackReminderHUDOffset,V2),  D(SpecialAttackReminderInitialDelay,F),
    D(SpecialAttackReminderRepeatDelay,F),  D(SpecialHUDAnimationSet,S),
    D(SpecialReleaseBufferDuration,F),  D(SpecialReleaseTimeOutDuration,F),
    D(SpecialTeamUpHoldDelay,F),  D(SpecialTeamUpHoldDuration,F),
    D(SprintAnalogDoubleTapTime,F),  D(SprintAnalogFlickTime,F),
    D(SprintDeceleration,F),  D(SprintDigitalDoubleTapTime,F),
    D(SprintMaxVerticalSpeed,F),  D(SprintMinimumDuration,F),
    D(StaggerFxFlashColor,COLOR),  D(StaggerFxFlashDefaultOpacityStepCount,I),
    D(StaggerFxFlashFadeInDuration,F),  D(StaggerFxFlashFadeOutDuration,F),
    D(StaggerShakeAmplitude,F),  D(StaggerShakeDuration,F),
    D(StaggerShakeFrequency,F),  D(StaggerVFXDuration,F),
    D(StartingLifeCount,I),  D(StartingMaxEnergyBarCount,I),
    D(StartingMaxHP,I),  D(StrongGrabReactionPushbackImpulse,IMP),
    D(SuperJumpImpulseSprint,F),  D(TeamRanks,TEAM_RANK),
    D(TeamSpecialActivationFreezeFrameDuration,F),  D(TeamSwapTargetTimer,F),
    D(ThrownBounceShakeDuration,F),  D(ThrownBounceShakeIntensity,V2),
    D(VampireBossHitHealAmount,I),  D(VampireEnemyDefeatHealAmount,I),
    D(VampireHPLoss,I),  D(VampireHPLossTickTime,F),
    D(WeakGrabAbortPushbackImpulse,IMP),  D(WebPullBreakMissedAccelWeb,F),
    D(WebPullBreakMissedImpulseRange,RANGE),  D(WebPullBreakMissedMaxSpeedWeb,F),
    D(WebPullBreakMissedPartDelayRange,RANGE),  D(WebPullBreakWobbleCycleIntensity,F),
    D(WebPullBreakWobbleCycleLength,F),  D(WebPullDamageWhenImmuneToGrabs,I),
    D(WebPullDeliveredAttackRange,I),  D(WebPullDissolveFullDelay,F),
    D(WebPullDissolveFullDuration,F),  D(WebPullDissolvePartDelay,F),
    D(WebPullDissolvePartDuration,F),  D(WebPullExtendDuration,F),
    D(WebPullGrabOffsetInFrontOfTarget,I),  D(WebPullGrabTargetAcceleration,F),
    D(WebPullGrabTargetMaxSpeed,F),  D(WebPullRoperTaperLength,I),
    D(WebPullUnrollCurveCycleLength,F),  D(WebPullUnrollCurveIntensity,F),
    D(WebPullUnrollDuration,F),  D(WebPullWebDepth,RANGE),
    D(WebPullWebHeightFromGround,I),  D(WebPullWebReach,I),
    D(WebSwingAnchorOffset,V3),  D(WebSwingAnchorOffsetVisual,V3),
    D(WebSwingAngleAccelDegrees,F),  D(WebSwingAngleMaxSpeedDegrees,F),
    D(WebSwingAngleStartSpeedDegrees,F),  D(WebSwingAutoInputEnabled,B),
    D(WebSwingAutoInputMinimumFallTime,F),  D(WebSwingCanLeanWithController,B),
    D(WebSwingDeceleration,F),  D(WebSwingDistanceAccel,F),
    D(WebSwingDistanceMaxSpeed,F),  D(WebSwingDistanceStartSpeed,F),
    D(WebSwingDoubleTapFallTimeLimit,F),  D(WebSwingEndDistanceFromAnchor,F),
    D(WebSwingHitWallAutoInputCoooldown,F),  D(WebSwingHitWallSpeedX,F),
    D(WebSwingInputBackInputBackBufferDuration,F),  D(WebSwingInterruptStateCooldown,F),
    D(WebSwingKeepSpeedZWhenMovingTowardStart,B),  D(WebSwingKickAmountLimit,I),
    D(WebSwingKickAnchorOffsetVisual,V3),  D(WebSwingKickAngleAccelDegrees,F),
    D(WebSwingKickAngleMaxSpeedDegrees,F),  D(WebSwingKickAngleStartSpeedDegrees,F),
    D(WebSwingKickEndDistanceFromAnchor,F),  D(WebSwingKickFlyingStartHeightFromGround,I),
    D(WebSwingKickFlyingThresholdFalling,I),  D(WebSwingKickFlyingThresholdRising,I),
    D(WebSwingKickGroundStartHeightFromGround,I),  D(WebSwingKickReleaseSpeedZ,F),
    D(WebSwingKickRepeatCooldown,F),  D(WebSwingLaunchImpulse,F),
    D(WebSwingLeanSpeedMultiplier,F),  D(WebSwingMaxHeightFromGroundToStart,F),
    D(WebSwingMaximumFallSpeedZToStart,F),  D(WebSwingMinHeightFromGround,I),
    D(WebSwingMinimumDistanceFromTopToStart,F),  D(WebSwingPostStateCooldown,F),
    D(WebSwingPreSwingAdjustTime,F),  D(WebSwingPreventAutoInputAfterSwingEnded,B),
    D(WebSwingReleaseSpeedZ,F),  D(WebSwingRenderDebug,B),
    D(WebSwingReverseHeight,F),  D(WebSwingSpeedFactor,F),
    D(WebSwingSpeedRatioMax,F),  D(WebSwingSpeedRatioMin,F),
    D(WebSwingStartHeightFromGround,I),  D(WebSwingTimeWindowToSwingAgain,F),
    D(WebSwingTurnAroundThresholdAngleDegrees,F),  D(WebSwingTurnAroundThresholdX,F),
    {NULL, W_I}
};

static const Desc attack_groups[]={D(ID,G),D(Name,S),END};
static const Desc moves[]={D(Button,S),D(ExtraInfo,S),D(Name,S),END};
static const Desc corps[]={D(BackgroundImage,ANIM),D(FileName,S),D(ID,G),D(InternalName,S),D(UnlockedByCube,VAULT_ID),END};
static const Desc character_corps[]={D(Affiliation,S),D(Biography,S),D(FirstAppearance,S),D(Powers,S),D(RealName,S),END};
static const Desc music_corps[]={D(LevelDescription,S),D(MusicID,MUSIC),END};
static const Desc vault[]={D(ForcedID,I),D(ID,G),D(ItemType,I),D(Name,S),D(UnlockedPaletteCharacter,CHARACTER),
                           D(UnlockedPaletteID,PALETTE),D(VaultDescription,S),D(VaultTitle,S),END};
static const Desc hero_rank[]={D(Reward,I),D(XPRequirement,I),END};
static const Desc team_rank[]={D(Reward,I),D(UnlockedPaletteCharacter,CHARACTER),
                               D(UnlockedPaletteID,PALETTE),D(XPRequirement,I),END};
static const Desc network[]={D(Channel,BYTE),D(Name,S),END};
static const Desc plain_string[]={D(Value,S),END};

typedef struct Reader {
    MarvelCookedReader r;
    MarvelCookedGameSettingsResult result;
    MarvelCookedGameSettingsIssue *issue;
    const MarvelCookedGameSettingsOps *ops;
    MarvelCookedStage01Globals core;
} Reader;

static bool fail(Reader *r,MarvelCookedGameSettingsResult why,size_t at,MarvelCookedBytes tag)
{
    if (r->result==MARVEL_GAME_SETTINGS_OK) {
        r->result=why;
        if (r->issue) *r->issue=(MarvelCookedGameSettingsIssue){at,tag};
    }
    return false;
}
static bool bad(Reader *r)
{
    return fail(r,MARVEL_GAME_SETTINGS_MALFORMED,r->r.at,(MarvelCookedBytes){0});
}
static bool reject(Reader *r)
{
    return fail(r,MARVEL_GAME_SETTINGS_REJECTED,r->r.at,(MarvelCookedBytes){0});
}
static bool expected(Reader *r,const char *name,MarvelCookedBytes *out)
{
    MarvelCookedBytes tag;
    const size_t at=r->r.at;
    if (!marvel_cooked_string(&r->r,&tag)) return bad(r);
    if (!marvel_cooked_string_equals(tag,name)) return fail(r,MARVEL_GAME_SETTINGS_UNSUPPORTED,at,tag);
    if(out) *out=tag;
    return true;
}
static bool take(Reader *r,size_t n,uint8_t *out)
{
    MarvelCookedBytes b;
    if (!marvel_cooked_read_bytes(&r->r,n,&b)) return bad(r);
    memcpy(out,b.data,n);
    return true;
}
static bool flag(Reader *r,bool *out) {return marvel_cooked_flag(&r->r,out)||bad(r);}
static bool i32(Reader *r,int32_t *out) {return marvel_cooked_i32(&r->r,out)||bad(r);}
static bool f32(Reader *r,float *out) {return marvel_cooked_f32(&r->r,out)||bad(r);}
static bool string(Reader *r,MarvelCookedBytes *out) {return marvel_cooked_string(&r->r,out)||bad(r);}
static bool guid(Reader *r,MarvelCookedGuid *out) {return marvel_cooked_guid(&r->r,out)||bad(r);}
static bool impulse(Reader *r,MarvelCookedImpulse *out)
{
    return f32(r,&out->speed)&&f32(r,&out->deceleration);
}
static bool emit(Reader *r,const MarvelCookedGlobalField *f)
{
    return !r->ops || !r->ops->field || r->ops->field(r->ops->ctx,f) || reject(r);
}

static void set_core(MarvelCookedStage01Globals *out,const MarvelCookedGlobalField *f)
{
    const char *n=f->name;
    /* Field name and wire kind reside in one schema: mapping never seeks a
     * payload value/name. Unselected globals still reach the typed visitor. */
#define F(source,dest) if (!strcmp(n,#source)) {out->dest=f->u.floats[0]; return;}
#define I(source,dest) if (!strcmp(n,#source)) {out->dest=f->u.ints[0]; return;}
#define S(source,dest) if (!strcmp(n,#source)) {out->dest=f->u.text[0]; return;}
#define PAIR(source,dest) if (!strcmp(n,#source)) {out->dest[0]=f->u.floats[0]; out->dest[1]=f->u.floats[1]; return;}
#define DI(source,dest) if (!strcmp(n,#source)) {out->dest=(MarvelCookedDifficultyI32){f->u.ints[0],f->u.ints[1],f->u.ints[2]}; return;}
#define DF(source,dest) if (!strcmp(n,#source)) {out->dest=(MarvelCookedDifficultyF32){f->u.floats[0],f->u.floats[1],f->u.floats[2]}; return;}
    S(FirstStageName,first_stage) S(PlayerDefaultActorTemplate,player_default_template) S(KOFallenHeroPath,ko_fallen_hero_path)
    F(GravityAcceleration,gravity_acceleration) F(GravityMaxSpeed,gravity_max_speed)
    F(JumpGravityAcceleration,jump_gravity_acceleration) F(JumpImpulse,jump_impulse)
    F(JumpMoveAcceleration,jump_move_acceleration) F(JumpPeakRequiredSpeed,jump_peak_required_speed)
    PAIR(DefaultAttackDepth,default_attack_depth) PAIR(DefaultVulnerabilityDepth,default_vulnerability_depth)
    F(DefaultHurtDuration,default_hurt_duration)
    F(AttackRisingInputBufferDuration,attack_rising_input_buffer) F(InputBackBufferDuration,input_back_buffer)
    F(InCombatTimer,in_combat_timer) F(ComboExpirationTime,combo_expiration_time)
    F(PlayerGetUpInvulnerabilityDuration,getup_invulnerability_duration)
    F(PlayerRespawnInvulnerabilityDuration,respawn_invulnerability_duration)
    F(QuickHitWindowDurationForPlayerKnockdown,quick_hit_window) F(KODurationSingle,ko_duration_single)
    F(KODurationMulti,ko_duration_multi) F(DeathBlinkDuration,death_blink_duration)
    F(DeathBlinkInterval,death_blink_interval) F(DamageCriticalMultiplier,damage_critical_multiplier)
    F(DamageResistMultiplier,damage_resist_multiplier) F(DodgeAcceleration,dodge_acceleration)
    F(DodgeDeceleration,dodge_deceleration) F(DodgeSpeed,dodge_speed) F(DodgePerfectWindowDuration,dodge_perfect_window)
    F(PlayerMoveSpeedFactorWhenReversing,move_speed_reversing) F(SprintDeceleration,sprint_deceleration)
    F(SprintMinimumDuration,sprint_minimum_duration) F(SprintMaxVerticalSpeed,sprint_max_vertical_speed)
    F(SprintAnalogDoubleTapTime,sprint_analog_double_tap) F(SprintAnalogFlickTime,sprint_analog_flick)
    F(SprintDigitalDoubleTapTime,sprint_digital_double_tap) F(SuperJumpImpulseSprint,super_jump_impulse_sprint)
    F(CombatRingTokenPlayerLowHPCooldown,token_player_low_hp_cooldown)
    F(CombatRingTokenPlayerMedHPCooldown,token_player_med_hp_cooldown)
    F(CombatRingTokenPlayerHighHPCooldown,token_player_high_hp_cooldown)
    F(CombatRingTokenPlayerMaxHPCooldown,token_player_max_hp_cooldown)
    F(CombatRingSlotCloseOffset,slot_close_offset) F(CombatRingSlotMediumOffset,slot_medium_offset)
    F(CombatRingSlotFarOffset,slot_far_offset) PAIR(CombatRingWaitSlotOffset,wait_slot_offset)
    F(CombatRingBuzzMinDistFromOtherSlots,buzz_min_dist_other_slots) F(CombatRingBuzzMinDistFromOwner,buzz_min_dist_owner)
    DF(DamageDifficultyMultiplier,damage_multiplier) DF(CombatRingTokenBaseCooldown,token_base_cooldown)
    DF(BlockParryWindowDuration,block_parry_window) DF(HPRefillTickTime,hp_refill_tick_time)
    DI(ArcadeStartingContinueCount,arcade_continue_count) DI(CombatRingAttackSlots,combat_ring_attack_slots)
    DI(CombatRingTokens,combat_ring_tokens)
    I(StartingMaxHP,starting_hp) I(StartingLifeCount,starting_lives)
    I(StartingMaxEnergyBarCount,starting_energy_bars) I(MaxEnergyBarCount,max_energy_bars)
    I(MaxHeroLimitPerPlayer,max_heroes_per_seat) I(QuickHitCountForPlayerKnockdown,quick_hit_count)
    I(HeroSwapEnergyCost,hero_swap_cost)
#undef F
#undef I
#undef S
#undef PAIR
#undef DI
#undef DF
    if(!strcmp(n,"CombatRingBuzzArea"))
        out->buzz_area=(MarvelCookedGlobalRect){f->u.ints[0],f->u.ints[1],f->u.ints[2],f->u.ints[3]};
    else if(!strcmp(n,"DefaultPushbackImpulse"))
        out->default_pushback=(MarvelCookedImpulse){f->u.floats[0],f->u.floats[1]};
    else if(!strcmp(n,"PlayerFallbackKnockdownType")) {
        out->player_fallback_knockdown_id[0]=f->u.text[0];
        out->player_fallback_knockdown_id[1]=f->u.text[1];
    }
}

static bool scalar_field(Reader *r,const Desc *d,const char *owner,const char *list,size_t index)
{
    MarvelCookedGlobalField f={.owner=owner,.name=d->name,.list=list,.index=index,.width=1};
    const char *tag=NULL;
    switch(d->w) {
    case W_B: f.kind=MARVEL_GLOBAL_BOOL; break;
    case W_BYTE: f.kind=MARVEL_GLOBAL_U8; break;
    case W_I: f.kind=MARVEL_GLOBAL_I32; break;
    case W_F: f.kind=MARVEL_GLOBAL_F32; break;
    case W_S: f.kind=MARVEL_GLOBAL_STRING; break;
    case W_G: f.kind=MARVEL_GLOBAL_GUID; break;
    case W_COLOR: f.kind=MARVEL_GLOBAL_RGBA; f.width=4; break;
    case W_DIFI: f.kind=MARVEL_GLOBAL_DIFFICULTY_I32; f.width=3; break;
    case W_DIFF: f.kind=MARVEL_GLOBAL_DIFFICULTY_F32; f.width=3; break;
    case W_RANGE: f.kind=MARVEL_GLOBAL_RANGE; f.width=2; break;
    case W_V2: case W_V3: f.kind=MARVEL_GLOBAL_VECTOR; f.width=(d->w==W_V2?2u:3u); break;
    case W_IMP: f.kind=MARVEL_GLOBAL_IMPULSE; f.width=2; break;
    case W_RECT: f.kind=MARVEL_GLOBAL_RECT; f.width=4; break;
    case W_ANIM: f.kind=MARVEL_GLOBAL_STRING; tag=PS "AnimationIDReadWriter"; break;
    case W_VAULT_ID: f.kind=MARVEL_GLOBAL_GUID; f.width=2; tag=PS "CosmicVaultItemIDReadWriter"; break;
    case W_CHARACTER: f.kind=MARVEL_GLOBAL_STRING; tag=PS "CharacterIDReadWriter"; break;
    case W_PALETTE: f.kind=MARVEL_GLOBAL_STRING; tag=PS "CharacterPaletteIDReadWriter"; break;
    case W_MUSIC: f.kind=MARVEL_GLOBAL_STRING; tag=PS "MusicIDReadWriter"; break;
    case W_KDID: f.kind=MARVEL_GLOBAL_STRING; f.width=2; tag=PS "KnockdownTypeIDReadWriter"; break;
    default: return bad(r);
    }
    if(tag&&!expected(r,tag,&f.wire_type)) return false;
    switch(f.kind) {
    case MARVEL_GLOBAL_BOOL: if(!flag(r,&f.u.flag)) return false; break;
    case MARVEL_GLOBAL_U8: if(!take(r,1,&f.u.u8)) return false; break;
    case MARVEL_GLOBAL_RGBA: if(!take(r,4,f.u.rgba)) return false; break;
    case MARVEL_GLOBAL_I32: case MARVEL_GLOBAL_DIFFICULTY_I32: case MARVEL_GLOBAL_RECT:
        for(size_t i=0;i<f.width;++i) if(!i32(r,f.u.ints+i)) return false;
        break;
    case MARVEL_GLOBAL_F32: case MARVEL_GLOBAL_DIFFICULTY_F32: case MARVEL_GLOBAL_RANGE:
    case MARVEL_GLOBAL_VECTOR: case MARVEL_GLOBAL_IMPULSE:
        for(size_t i=0;i<f.width;++i) if(!f32(r,f.u.floats+i)) return false;
        break;
    case MARVEL_GLOBAL_STRING:
        for(size_t i=0;i<f.width;++i) if(!string(r,f.u.text+i)) return false;
        break;
    case MARVEL_GLOBAL_GUID:
        for(size_t i=0;i<f.width;++i) if(!guid(r,f.u.guid+i)) return false;
        break;
    default: return bad(r);
    }
    if(!list) set_core(&r->core,&f);
    return emit(r,&f);
}

static bool object(Reader *r,const Desc *d,const char *owner,const char *list,size_t index)
{
    for(;d->name;++d) if(!scalar_field(r,d,owner,list,index)) return false;
    return true;
}

static bool damage(Reader *r,size_t i)
{
    MarvelCookedDamageType d={0};
    if(!string(r,&d.burning_fx)||!i32(r,&d.burning_fx_pool)||!flag(r,&d.can_be_blocked)||
       !flag(r,&d.can_be_parried)||!flag(r,&d.can_inflict_cosmic_hold)||!flag(r,&d.can_inflict_slowed)||
       !flag(r,&d.can_ko)||!flag(r,&d.can_slow_color_flash)||!string(r,&d.cosmic_hold_fx)||
       !i32(r,&d.cosmic_hold_fx_pool)||!flag(r,&d.does_knockdown)||!i32(r,&d.elemental)||
       !f32(r,&d.freeze_duration)||!f32(r,&d.hurt_duration)||!f32(r,&d.hurt_duration_from_enemy)||
       !flag(r,&d.is_heavy_hit)||!flag(r,&d.is_shield_breaker)||!string(r,&d.name)||
       !impulse(r,&d.pushback)||!f32(r,&d.slowed_duration)||!string(r,&d.slowed_fx)||!i32(r,&d.slowed_fx_pool))
        return false;
    return !r->ops||!r->ops->damage||r->ops->damage(r->ops->ctx,i,&d)||reject(r);
}
static bool knockdown(Reader *r,size_t i)
{
    MarvelCookedKnockdownType k={0};
    if(!flag(r,&k.is_thrown)||!f32(r,&k.ground_bounce_factor)||
       !impulse(r,&k.ground_horizontal_override)||!impulse(r,&k.ground_vertical_override)||
       !impulse(r,&k.horizontal)||!impulse(r,&k.vertical)||!f32(r,&k.vertical_reposition_height)||
       !string(r,&k.name))
        return false;
    return !r->ops||!r->ops->knockdown||r->ops->knockdown(r->ops->ctx,i,&k)||reject(r);
}

static bool corps_item(Reader *r,const char *list,size_t i)
{
    MarvelCookedBytes tag;
    const size_t at=r->r.at;
    if(!string(r,&tag)) return false;
    if(marvel_cooked_string_equals(tag,PS "CharacterCorpsFileInfoReadWriter"))
        return object(r,corps,"CorpsFileInfo",list,i)&&object(r,character_corps,"CharacterCorpsFileInfo",list,i);
    if(marvel_cooked_string_equals(tag,PS "MusicCorpsFileInfoReadWriter"))
        return object(r,corps,"CorpsFileInfo",list,i)&&object(r,music_corps,"MusicCorpsFileInfo",list,i);
    return fail(r,MARVEL_GAME_SETTINGS_UNSUPPORTED,at,tag);
}

static bool row(Reader *r,const Desc *d,size_t i)
{
#define TYPED(tag,block) return expected(r,PS #tag "ReadWriter",NULL)&&object(r,block,#tag,d->name,i)
    switch(d->w) {
    case W_GROUPS: TYPED(EnemyAttackGroupSettings,attack_groups);
    case W_MOVE_LIST: TYPED(MoveListInfo,moves);
    case W_CORPS: return corps_item(r,d->name,i);
    case W_STR_LIST: return object(r,plain_string,"String",d->name,i);
    case W_VAULT: TYPED(CosmicVaultItem,vault);
    case W_DAMAGE: return expected(r,PS "DamageTypeReadWriter",NULL)&&damage(r,i);
    case W_HERO_RANK: TYPED(HeroRank,hero_rank);
    case W_KNOCKDOWN: return expected(r,PS "KnockdownTypeReadWriter",NULL)&&knockdown(r,i);
    case W_NETWORK: return object(r,network,"NetworkChannelInfo",d->name,i);
    case W_TEAM_RANK: TYPED(TeamRank,team_rank);
    default: return bad(r);
    }
#undef TYPED
}

static bool list_field(Reader *r,const Desc *d)
{
    int32_t n;
    if(!i32(r,&n)) return false;
    /* Every item consumes at least one wire byte, before any callback. */
    if(n<0||(size_t)n>r->r.bytes.size-r->r.at) return bad(r);
    MarvelCookedGlobalField f={.owner="GameSettings",.name=d->name,.kind=MARVEL_GLOBAL_LIST_COUNT};
    f.u.count=(size_t)n;
    if(d->w==W_DAMAGE) r->core.damage_count=(size_t)n;
    if(d->w==W_KNOCKDOWN) r->core.knockdown_count=(size_t)n;
    if(!emit(r,&f)) return false;
    for(size_t i=0;i<(size_t)n;++i) if(!row(r,d,i)) return false;
    return true;
}

MarvelCookedGameSettingsResult marvel_cooked_game_settings_read(
    MarvelCookedBytes data,const MarvelCookedGameSettingsOps *ops,MarvelCookedStage01Globals *out,
    MarvelCookedGameSettingsIssue *issue)
{
    Reader r={.r={data,0},.result=MARVEL_GAME_SETTINGS_OK,.issue=issue,.ops=ops};
    if(issue) *issue=(MarvelCookedGameSettingsIssue){0};
    if(!data.data) {bad(&r); return r.result;}
    if(!expected(&r,PS "GameSettingsReadWriter",NULL)) return r.result;
    for(const Desc *d=settings;d->name;++d) {
        if(d->w>=W_GROUPS) {
            if(!list_field(&r,d)) return r.result;
        } else if(!scalar_field(&r,d,"GameSettings",NULL,0)) return r.result;
    }
    if(r.r.at!=data.size) {bad(&r); return r.result;}
    if(out) *out=r.core;
    return r.result;
}
