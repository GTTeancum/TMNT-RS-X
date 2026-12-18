#ifndef MARVEL_WEBPULL_CONTACT_H
#define MARVEL_WEBPULL_CONTACT_H

#include <stdbool.h>
#include <stdint.h>

typedef uint64_t MarvelWebIdentity; /* opaque actual registry ID; never a cast pointer */
typedef struct MarvelWebPullContact {
    MarvelWebIdentity attacker,enemy;
    unsigned box_index;
    bool has_authority,enemy_active,enemy_dead,visible,on_ground,virtual_ignore_web_pull;
    bool facing_box_owner,rect_intersects,depth_intersects;
    int32_t grab_rect_center_y,authored_in_front_offset;
} MarvelWebPullContact;
typedef enum MarvelWebPullOutcome {
    MARVEL_WEB_NO_CONTACT,MARVEL_WEB_PROBE_HIT,MARVEL_WEB_CAPTURE,MARVEL_WEB_GRAZE
} MarvelWebPullOutcome;
typedef enum MarvelWebGrazeOrigin {
    MARVEL_WEB_ORIGIN_BOX_OWNER,MARVEL_WEB_ORIGIN_ENEMY_BODY
} MarvelWebGrazeOrigin;
typedef enum MarvelWebContactSound {
    MARVEL_WEB_SOUND_GRAB_START,MARVEL_WEB_SOUND_GRAZED,MARVEL_WEB_SOUND_DEFLECTED,MARVEL_WEB_SOUND_GENERAL_HIT
} MarvelWebContactSound;
typedef struct MarvelWebNativeAttackResult {
    bool present,did_damage; /* genuine native result virtual DidDamage, not "damage call entered" */
} MarvelWebNativeAttackResult;

typedef struct MarvelWebPullContactOps {
    void *ctx;
    /* Product's actual derived route can choose the grazing attack origin
     * and pre-apply transition. Ordinary WebUsingPlayer uses owner and
     * Break(Grazed); ring-chain override uses body and its real Back state. */
    MarvelWebGrazeOrigin graze_origin;
    bool (*read_box_owner)(void *,MarvelWebIdentity enemy,unsigned box,MarvelWebIdentity *);
    bool (*read_world_x)(void *,MarvelWebIdentity actor,float *);
    bool (*facing_right)(void *,MarvelWebIdentity actor,bool *);
    bool (*refresh_reel_visual)(void *,MarvelWebIdentity attacker,int32_t source_distance);
    bool (*can_currently_be_grabbed)(void *,MarvelWebIdentity enemy,bool *);
    bool (*sound)(void *,MarvelWebIdentity attacker,MarvelWebContactSound);
    bool (*set_grab_link)(void *,MarvelWebIdentity attacker,MarvelWebIdentity enemy);
    bool (*mark_replicate_grab_target)(void *,MarvelWebIdentity attacker);
    bool (*publish_capture_134)(void *,MarvelWebIdentity attacker,MarvelWebIdentity enemy);
    bool (*enter_native_pull_state)(void *,MarvelWebIdentity attacker);
    bool (*clear_rope_distortion)(void *,MarvelWebIdentity attacker);
    bool (*begin_virtual_graze_return)(void *,MarvelWebIdentity attacker,MarvelWebIdentity live_box_owner);
    /* Apply the attack through the shared native direct-hit entry, with
     * actual attacker/row, enemy victim + original box index, and source
     * world position of origin_actor. Do not use HP delta or function success
     * as a replacement for the real AttackResultEx.DidDamage. */
    bool (*apply_authored_graze)(void *,MarvelWebIdentity attacker,MarvelWebIdentity enemy,unsigned box,
                               MarvelWebIdentity origin_actor,MarvelWebNativeAttackResult *);
    bool (*is_character)(void *,MarvelWebIdentity candidate,bool *);
    bool (*start_freeze)(void *,MarvelWebIdentity actor,float duration,bool setting);
    bool (*start_block_shake)(void *,MarvelWebIdentity character);
    /* Uses authored CapturedAttack value solely for DamageInfoEx.Setup and
     * visual AttackResultEx.SpawnHitFX. Center is world owner X±offset and
     * integer GrabRect.Center.Y, using the native -8,-8,16,16 FX overlap. */
    bool (*spawn_visual_hit)(void *,MarvelWebIdentity attacker,MarvelWebIdentity owner,
                            unsigned visual_result,float center_x,int32_t center_y);
} MarvelWebPullContactOps;

/* Call on each real ordered scene native candidate, not a separate target
 * search. A non-NO_CONTACT receipt is first-match and the caller stops
 * enumerating. Probe returns before inspecting grabbability or spawning FX. */
bool marvel_webpull_contact(const MarvelWebPullContactOps *,MarvelWebPullContact candidate,bool process_hit,
                             MarvelWebPullOutcome *);

#endif
