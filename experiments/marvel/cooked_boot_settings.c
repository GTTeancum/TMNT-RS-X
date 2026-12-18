#include "cooked_boot_settings.h"
#include <string.h>
#define PS "ParisSerializer."

typedef enum Kind {W_TEXT,W_FLOAT,W_INT,W_I64_OMIT,W_BOOL,W_RGBA,W_VEC2,W_OPTIONAL_COLOR,
                   W_COLORS,W_STRINGS,W_MUSIC,W_SOUND} Kind;
typedef struct Field { Kind kind; size_t offset; } Field;
#define OMIT ((size_t)-1)
#define WIRE(kind) {W_##kind,OMIT}
#define ENGINE(kind,member) {W_##kind,offsetof(MarvelCookedBootEngineSettings,member)}
#define MENU(kind,member) {W_##kind,offsetof(MarvelCookedBootMenuSettings,member)}

/* Unselected fields still have their exact source wire layouts. Platform-only
 * fields are discarded locally rather than exposing them in the port. */
static const Field engine[]={
    ENGINE(TEXT,action_sets), /* ActionSets */
    ENGINE(BOOL,allows_controller_hotswap_on_pc), /* AllowHotswappingInputsOnPC */
    WIRE(BOOL), /* AssertOnPlayfieldCollisionStepTooSmall */
    ENGINE(FLOAT,default_attack_freeze_duration), /* AttackFreezeDuration */
    WIRE(FLOAT), /* AutoScrollActiveCharacterSpeedFactor */
    WIRE(FLOAT), /* AutoScrollAirHazardSpeedFactor */
    WIRE(FLOAT), /* AutoScrollDeadCharacterSpeedFactor */
    WIRE(FLOAT), /* AutoScrollDespawnBorder */
    WIRE(FLOAT), /* AutoScrollEdgeSpawnOffset */
    WIRE(FLOAT), /* AutoScrollGroundHazardSpeedFactor */
    WIRE(FLOAT), /* AutoScrollHazardWarningTimeThreshold */
    WIRE(FLOAT), /* AutoScrollParticleSpeedFactor */
    WIRE(FLOAT), /* AutoScrollPickupScrollSpeedFactor */
    WIRE(FLOAT), /* BigRumble */
    WIRE(VEC2), /* ButtonDisplayButtonOffset */
    WIRE(BOOL), /* ButtonDisplayButtonVerticalCenter */
    WIRE(OPTIONAL_COLOR), /* ButtonDisplayDropShadowColor */
    WIRE(VEC2), /* ButtonDisplayIconOffset */
    WIRE(BOOL), /* ButtonDisplayIgnoreButtonSize */
    WIRE(OPTIONAL_COLOR), /* ButtonDisplayOutlineColor */
    WIRE(INT), /* ButtonDisplayTextCase */
    WIRE(OPTIONAL_COLOR), /* ButtonDisplayTextColor */
    WIRE(OPTIONAL_COLOR), /* ButtonDisplayTextGradientColor */
    WIRE(VEC2), /* ButtonDisplayTextOffset */
    ENGINE(VEC2,camera_deadzone_horizontal), /* CameraDeadzoneHorizontal */
    ENGINE(VEC2,camera_deadzone_vertical), /* CameraDeadzoneVertical */
    WIRE(INT), /* CircleDegreeIncrement */
    WIRE(FLOAT), /* DamageTakerInvulnerabilityBlinkFrequency */
    WIRE(FLOAT), /* DamageTakerInvulnerabilityHurtDuration */
    ENGINE(BOOL,default_3d_scenes), /* Default3DScenes */
    ENGINE(TEXT,default_camera_template), /* DefaultCameraTemplate */
    WIRE(RGBA), /* DefaultFontGradientColor */
    WIRE(RGBA), /* DefaultFontGradientColor2 */
    WIRE(BOOL), /* DefaultFontGradientSmooth */
    ENGINE(TEXT,default_hud), /* DefaultHUD */
    WIRE(FLOAT), /* DefaultMusicVolume */
    WIRE(FLOAT), /* DefaultSoundVolume */
    WIRE(FLOAT), /* DefaultVoiceOverVolume */
    WIRE(COLORS), /* DefinedColors */
    WIRE(I64_OMIT), /* platform-only field */
    WIRE(FLOAT), /* DLCMissingPopupOverlayFadeDuration */
    ENGINE(FLOAT,input_double_tap_time), /* DoubleTapTime */
    WIRE(TEXT), /* platform-only field */
    WIRE(TEXT), /* platform-only field */
    WIRE(TEXT), /* EpicDevIDDev */
    WIRE(TEXT), /* EpicDevIDRetail */
    WIRE(TEXT), /* EpicDevIDStaging */
    WIRE(TEXT), /* EpicProductID */
    WIRE(TEXT), /* EpicSandboxID */
    WIRE(TEXT), /* EpicSandboxIDDev */
    WIRE(TEXT), /* EpicSandboxIDStaging */
    WIRE(TEXT), /* platform-only field */
    WIRE(TEXT), /* platform-only field */
    WIRE(TEXT), /* GameCursor */
    ENGINE(TEXT,font_list), /* GameFontList */
    ENGINE(VEC2,logical_resolution), /* GameResolution */
    WIRE(TEXT), /* platform-only field */
    WIRE(BOOL), /* HasOnlineMultiplayer */
    WIRE(BOOL), /* HasUGC */
    WIRE(FLOAT), /* LightRumble */
    ENGINE(BOOL,local_players_authoritative), /* LocalPlayersAuthoritative */
    ENGINE(INT,max_players), /* MaxPlayers */
    ENGINE(BOOL,menu_allow_mouse), /* MenuAllowMouse */
    WIRE(FLOAT), /* MidRumble */
    WIRE(FLOAT), /* NetworkActorPositionCorrectionThreshold */
    ENGINE(INT,save_slots), /* SaveSlots */
    ENGINE(TEXT,save_filename), /* SaveSystemFilename */
    WIRE(INT), /* SceneSectorReach */
    WIRE(VEC2), /* SceneSectorSize */
    WIRE(FLOAT), /* ShadowOpacity */
    WIRE(TEXT), /* ShadowPriority */
    ENGINE(BOOL,share_save_per_account), /* ShareSavePerAccount */
    WIRE(BOOL), /* ShouldSpawnDropFromCeiling */
    WIRE(TEXT), /* SoundsSettings */
    WIRE(FLOAT), /* StartTriggeredFadeDuration */
    WIRE(FLOAT), /* StopTriggeredFadeDuration */
    WIRE(BOOL), /* ToastSetAchievementName */
    WIRE(FLOAT), /* ToastShowDuration */
    WIRE(FLOAT), /* ToastSlideInDuration */
    WIRE(FLOAT), /* ToastSlideOutDuration */
    WIRE(INT), /* ToastStartDirection */
    WIRE(INT), /* UGCLimitToKeepIfNotOwner */
    WIRE(STRINGS), /* UGCTagsToKeep */
    WIRE(FLOAT), /* VideoVolumeFactor */
};

static const Field menu[]={
    WIRE(SOUND), /* ArmoredBarDepletedSound */
    WIRE(MUSIC), /* BossFightMusic */
    WIRE(SOUND), /* BossIntroLetterboxSound */
    WIRE(SOUND), /* ChallengeCompletedSound */
    WIRE(RGBA), /* ChallengeDescriptionColorCompleted */
    WIRE(RGBA), /* ChallengeDescriptionColorFailed */
    WIRE(RGBA), /* ChallengeDescriptionColorUpdate */
    WIRE(RGBA), /* ChallengeDescriptionOutlineColorCompleted */
    WIRE(RGBA), /* ChallengeDescriptionOutlineColorFailed */
    WIRE(RGBA), /* ChallengeDescriptionOutlineColorUpdate */
    WIRE(SOUND), /* ChallengeFailedSound */
    WIRE(RGBA), /* ChallengeTitleColorCompleted */
    WIRE(RGBA), /* ChallengeTitleColorFailed */
    WIRE(RGBA), /* ChallengeTitleColorUpdate */
    WIRE(RGBA), /* ChallengeTitleOutlineColorCompleted */
    WIRE(RGBA), /* ChallengeTitleOutlineColorFailed */
    WIRE(RGBA), /* ChallengeTitleOutlineColorUpdate */
    MENU(SOUND,character_confirm), /* CharacterSelectConfirmSound */
    MENU(SOUND,character_move), /* CharacterSelectMoveCursorSound */
    WIRE(MUSIC), /* CreditsMusic */
    WIRE(MUSIC), /* FinalBossFightMusic */
    WIRE(MUSIC), /* GameOverMusic */
    WIRE(SOUND), /* GoIndicatorSound */
    MENU(MUSIC,hero_and_map_music), /* HeroAndMapSelectionMusic */
    MENU(MUSIC,main_menu_music), /* MainMenuMusic */
    MENU(SOUND,menu_confirm), /* MenuConfirmSound */
    WIRE(SOUND), /* MenuDeleteSaveWarningSound */
    WIRE(SOUND), /* MenuDeniedSound */
    WIRE(SOUND), /* MenuEndScreenGlobalTallySound */
    WIRE(SOUND), /* MenuEndScreenPlayerTallySound */
    MENU(SOUND,menu_exit), /* MenuExitSound */
    WIRE(SOUND), /* MenuHorizontalMoveCursorSound */
    MENU(SOUND,cursor_move), /* MenuMoveCursorSound */
    WIRE(SOUND), /* MenuPauseSound */
    WIRE(SOUND), /* MenuQuitWarningSound */
    WIRE(SOUND), /* MenuRankUpSound */
    WIRE(SOUND), /* MenuToggleSound */
    WIRE(SOUND), /* MenuVaultUnlockingSound */
    WIRE(SOUND), /* MenuVaultUnlockSound */
    WIRE(SOUND), /* MenuWarningSound */
    WIRE(SOUND), /* ModifiersSound */
    MENU(SOUND,palette_change), /* PaletteChangeSound */
    WIRE(SOUND), /* PartyUpSound */
    MENU(SOUND,player_join[1]), /* Player2JoinSound */
    MENU(SOUND,player_join[2]), /* Player3JoinSound */
    MENU(SOUND,player_join[3]), /* Player4JoinSound */
    WIRE(SOUND), /* PlayerAmmoDepletedSound */
    WIRE(SOUND), /* PlayerDefaultKOSound */
    MENU(SOUND,player_swap), /* PlayerHeroSwapSound */
    MENU(SOUND,player_join[0]), /* PlayerJoinSound */
    WIRE(SOUND), /* PlayerTeamSpecialActivationSound */
    WIRE(MUSIC), /* PressAnyButtonMusic */
    WIRE(SOUND), /* PressAnyButtonSound */
    WIRE(MUSIC), /* StageEndMusic */
    WIRE(MUSIC), /* VaultAchievementsMusic */
    WIRE(MUSIC), /* VaultCorpsFilesMusic */
    WIRE(MUSIC), /* VaultCosmicMatrixMusic */
    WIRE(MUSIC), /* VaultHeroLabMusic */
};

static bool tag(MarvelCookedReader *r,const char *s)
{
    MarvelCookedBytes b;
    return marvel_cooked_string(r,&b)&&marvel_cooked_string_equals(b,s);
}
static bool string_array(MarvelCookedReader *r,bool colors)
{
    int32_t n;
    if(!marvel_cooked_i32(r,&n)||n<0||(size_t)n>(r->bytes.size-r->at)/(colors?6u:1u)) return false;
    for(int32_t i=0;i<n;++i) {
        MarvelCookedBytes v;
        if(colors&&(!tag(r,PS "TemplateColorsReadWriter")||!marvel_cooked_read_bytes(r,4,&v))) return false;
        if(!marvel_cooked_string(r,&v)) return false;
    }
    return true;
}
static bool consume(MarvelCookedReader *r,const Field *d,uint8_t *out)
{
    MarvelCookedBytes b;
    float f[2];
    int32_t i;
    bool v;
    const void *p=NULL;
    size_t n=0;
    switch(d->kind) {
    case W_MUSIC:
    case W_SOUND:
        if(!tag(r,d->kind==W_MUSIC?PS "MusicIDReadWriter":PS "SoundIDReadWriter")) return false;
        /* Both typed wrappers contain one string. */
        if(!marvel_cooked_string(r,&b)) return false;
        p=&b;n=sizeof b;break;
    case W_TEXT:
        if(!marvel_cooked_string(r,&b)) return false;
        p=&b;n=sizeof b;break;
    case W_FLOAT:
        if(!marvel_cooked_f32(r,f)) return false;
        p=f;n=sizeof f[0];break;
    case W_VEC2:
        if(!marvel_cooked_f32(r,f)||!marvel_cooked_f32(r,f+1)) return false;
        p=f;n=sizeof f;break;
    case W_INT:
        if(!marvel_cooked_i32(r,&i)) return false;
        p=&i;n=sizeof i;break;
    case W_BOOL:
        if(!marvel_cooked_flag(r,&v)) return false;
        p=&v;n=sizeof v;break;
    case W_I64_OMIT: return marvel_cooked_read_bytes(r,8,&b);
    case W_RGBA: return marvel_cooked_read_bytes(r,4,&b);
    case W_OPTIONAL_COLOR:
        return tag(r,PS "OptionalColorIDReadWriter")&&marvel_cooked_read_bytes(r,4,&b)&&
               tag(r,PS "ColorIDReadWriter")&&marvel_cooked_string(r,&b);
    case W_COLORS: return string_array(r,true);
    case W_STRINGS: return string_array(r,false);
    default: return false;
    }
    if(d->offset!=OMIT) memcpy(out+d->offset,p,n);
    return true;
}
static bool read(MarvelCookedBytes b,const char *type,const Field *f,size_t n,uint8_t *out)
{
    MarvelCookedReader r={b,0};
    if(!b.data||!tag(&r,type)) return false;
    for(size_t i=0;i<n;++i) if(!consume(&r,f+i,out)) return false;
    return r.at==b.size;
}
bool marvel_cooked_boot_engine_settings(MarvelCookedBytes b,MarvelCookedBootEngineSettings *out)
{
    MarvelCookedBootEngineSettings s={0};
    if(!out||!read(b,PS "EngineSettingsReadWriter",engine,sizeof engine/sizeof engine[0],(uint8_t *)&s)) return false;
    *out=s;return true;
}
bool marvel_cooked_boot_menu_settings(MarvelCookedBytes b,MarvelCookedBootMenuSettings *out)
{
    MarvelCookedBootMenuSettings s={0};
    if(!out||!read(b,PS "MenuSettingsReadWriter",menu,sizeof menu/sizeof menu[0],(uint8_t *)&s)) return false;
    *out=s;return true;
}
