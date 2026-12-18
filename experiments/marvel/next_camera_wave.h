#ifndef MARVEL_NEXT_CAMERA_WAVE_H
#define MARVEL_NEXT_CAMERA_WAVE_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Stable scene-instance roles, not transient visual/physics slots.
 * Run LEFT/RIGHT denotes origin edge; the actor faces inward. */
enum MarvelNextRole {
    MARVEL_NEXT_EAT, MARVEL_NEXT_RUN_RIGHT_100, MARVEL_NEXT_ENV,
    MARVEL_NEXT_RUN_LEFT_140, MARVEL_NEXT_RUN_LEFT_100,
    MARVEL_NEXT_RUN_RIGHT_140, MARVEL_NEXT_RUN_RIGHT_80, MARVEL_NEXT_ROLE_COUNT
};
enum { MARVEL_NEXT_SOLO_ROWS=6, MARVEL_NEXT_AUTHORED_ROWS=10, MARVEL_NEXT_MAX_MEMBERS=2 };
#define MARVEL_NEXT_BIT(role) ((uint8_t)(1u << (role)))

typedef struct MarvelNextRowConfig {
    float delay_s;
    uint8_t threshold, count;
    enum MarvelNextRole ordered_members[MARVEL_NEXT_MAX_MEMBERS];
    bool starts_active;
} MarvelNextRowConfig;

typedef struct MarvelNextActorReport {
    bool resolved, active, start_active;
    /* Enemy: actual wave flag, not HP, visibility, or combat readiness.
     * Enviro: ignored; use env_controller_finished, never audio playback. */
    bool enemy_blocks;
} MarvelNextActorReport;

typedef struct MarvelNextReports {
    MarvelNextActorReport actors[MARVEL_NEXT_ROLE_COUNT];
    bool env_controller_finished;
} MarvelNextReports;

typedef struct MarvelNextCameraGate {
    bool block_authority, owning_camera_matches, allowed_to_activate;
} MarvelNextCameraGate;

enum MarvelNextPhase {
    MARVEL_NEXT_UNINITIALIZED, MARVEL_NEXT_DORMANT, MARVEL_NEXT_ADMITTING,
    MARVEL_NEXT_RUNNING, MARVEL_NEXT_DONE
};
enum MarvelNextEvents {
    MARVEL_NEXT_ENTER_ROW=1u, MARVEL_NEXT_THRESHOLD_READY=2u,
    MARVEL_NEXT_TIMEOUT_READY=4u, MARVEL_NEXT_BLOCK_DONE=8u
};

typedef struct MarvelNextAdmission {
    uint8_t events;
    int row; /* -1 before first row, 10 original authored end sentinel */
    uint8_t reset_member, activate, post_reset, retired_leases;
    /* Do resets/activation in order, then post-reset and targeted message
     * 36 for each needed member; always send 36 even to pre-active roles.
     * Receivers still apply their own dead/already-entered guards. */
    enum MarvelNextRole members[MARVEL_NEXT_MAX_MEMBERS];
    uint8_t member_count;
    uint8_t previous_blockers;
} MarvelNextAdmission;

typedef struct MarvelNextPropEvent {
    enum MarvelNextRole target;
    uint8_t message, value;
} MarvelNextPropEvent;

typedef struct MarvelNextCameraWave {
    MarvelNextRowConfig rows[MARVEL_NEXT_SOLO_ROWS];
    enum MarvelNextPhase phase;
    int row;
    uint8_t leases, admitted_count;
    float remaining_s;
    bool force_delay, garbage_sent;
} MarvelNextCameraWave;

bool marvel_next_wave_init(MarvelNextCameraWave *, const MarvelNextRowConfig *, size_t);
uint8_t marvel_next_wave_blockers(const MarvelNextCameraWave *, const MarvelNextReports *);

/* One per owning block actor tick. Authority + current camera ownership are
 * required for progression; an existing clock still decrements if denied.
 * Dormant begin additionally requires stock activation geometry/no delay.
 * All seven fixed roles must be resolved in the initialized scene. On
 * ENTER_ROW insert/apply the ordered members and settle on the same scene tick. */
bool marvel_next_wave_tick(MarvelNextCameraWave *, float dt, MarvelNextCameraGate,
                          const MarvelNextReports *, MarvelNextAdmission *);

/* Add this one object to waveContent in order before its Reset/Active effects;
 * caller must invoke once per resolved inline member in the returned plan. */
bool marvel_next_wave_admit_member(MarvelNextCameraWave *, enum MarvelNextRole);

/* Compute the positive-delay latch from fresh post-dispatch reports of the
 * new group, not from the retained survivors. Reply only to pending admission. */
bool marvel_next_wave_settle(MarvelNextCameraWave *, const MarvelNextReports *);

/* Called for the authored breakable's actual accepted PreDeath event. Does
 * not activate a row or lease anyone; receiver sees ordinary trigger #11,
 * value zero = do not insert into a wave. Can occur before camera acquisition. */
bool marvel_next_wave_garbage_predeath(MarvelNextCameraWave *, bool prop_authority,
                                      MarvelNextPropEvent *);
#endif
