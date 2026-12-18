#include "next_scene_block.h"

#include <math.h>

static const char * const role_guid[MARVEL_NEXT_ROLE_COUNT] = {
    [MARVEL_NEXT_EAT] = "4f293e80-faed-41a2-a82b-54636f10ce74",
    [MARVEL_NEXT_RUN_RIGHT_100] = "bfcd51ba-7c54-4c68-80d8-535371651160",
    [MARVEL_NEXT_ENV] = "91106bc9-69d3-47e8-974f-6fdcaabea293",
    [MARVEL_NEXT_RUN_LEFT_140] = "c8371b4e-a808-49fc-8b92-e78b1400dc4a",
    [MARVEL_NEXT_RUN_LEFT_100] = "f2999f5b-39dc-4f1f-a695-daa04c72ca52",
    [MARVEL_NEXT_RUN_RIGHT_140] = "7256e517-9506-4f95-a544-62900f3255cd",
    [MARVEL_NEXT_RUN_RIGHT_80] = "4b575e91-5c6f-4713-8bb0-e9f6c40a175c"
};
static const char * const inactive_guid[MARVEL_NEXT_INELIGIBLE_ROWS] = {
    "4e7d7d8b-67e5-4cd7-8af1-798f58bef9f8",
    "f64f1225-9ec3-4aab-ad91-c03f94fe2065",
    "cf5e0b3f-8a59-4509-94a1-1225216893ba",
    "da2b3468-76ea-4bd4-b89a-02dbd455298c",
};
static const char * const block_guid = "4c787ba4-7a6b-4e74-b310-89f9e2a15d79";
static const char * const garbage_guid = "bfb8f38d-7fd4-4552-9e92-0c2d691879f7";
static const enum MarvelNextRole run_role[MARVEL_NEXT_RUN_COUNT] = {
    MARVEL_NEXT_RUN_RIGHT_100, MARVEL_NEXT_RUN_LEFT_140, MARVEL_NEXT_RUN_LEFT_100,
    MARVEL_NEXT_RUN_RIGHT_140, MARVEL_NEXT_RUN_RIGHT_80
};
static const MarvelRunRoute run_route[MARVEL_NEXT_RUN_COUNT] = {
    MARVEL_RUN_100_NO_WAIT, MARVEL_RUN_140_ATTACK, MARVEL_RUN_100_NO_WAIT,
    MARVEL_RUN_140_ATTACK, MARVEL_RUN_80_NO_WAIT
};

typedef struct ActorAdapter {
    MarvelNextSceneBlock *scene;
    MarvelNextSceneId id;
} ActorAdapter;

static bool fail(MarvelNextSceneBlock *s)
{
    if (s)
        s->fault = true;
    return false;
}

static bool usable(const MarvelNextSceneBlock *s)
{
    return s && s->bound && !s->fault;
}

static bool world(MarvelNextSceneBlock *s, MarvelNextSceneId id, MarvelNextWorldOp op,
                  MarvelNextSceneId related, bool b)
{
    if (!usable(s) || !s->ops.world_effect(s->ops.world, id, op, related, b))
        return fail(s);
    return usable(s);
}

static bool enviro_ops(MarvelNextSceneBlock *s, MarvelEnviroOps *out)
{
    if (!usable(s) || !s->ops.env_ops(s->ops.world, s->id[MARVEL_NEXT_ENV], out))
        return fail(s);
    return true;
}

static bool enviro_reset(MarvelNextSceneBlock *s)
{
    MarvelEnviroOps e;
    return enviro_ops(s, &e) && marvel_enviro_city_reset(&s->enviro, &e);
}

static bool message(MarvelNextSceneBlock *s, MarvelNextSceneId id, MarvelNextSceneId sender,
                    uint8_t type, uint8_t value)
{
    if (!usable(s) || !s->ops.base_message(s->ops.world, id, sender, type, value))
        return fail(s);
    if (id == s->id[MARVEL_NEXT_ENV]) {
        MarvelEnviroOps e;
        if (!enviro_ops(s, &e) || !marvel_enviro_city_message(&s->enviro, &e, type))
            return fail(s);
    }
    return usable(s);
}

static bool broadcast(MarvelNextSceneBlock *s, uint8_t type)
{
    if (!usable(s) || !s->ops.global_message(s->ops.world, s->block_id, type))
        return fail(s);
    return usable(s);
}

static bool report(MarvelNextSceneBlock *s, MarvelNextSceneId id, MarvelNextMemberView *v)
{
    if (!usable(s) || !s->ops.member(s->ops.world, id, v) || !v->resolved)
        return fail(s);
    return true;
}

static int find_run_by_id(const MarvelNextSceneBlock *s, MarvelNextSceneId id)
{
    for (int i = 0; i < MARVEL_NEXT_RUN_COUNT; ++i)
        if (id == s->id[run_role[i]])
            return i;
    return -1;
}

static bool reset_run(MarvelNextSceneBlock *s, int i)
{
    const MarvelRunSpawnConfig c = {
        .route=run_route[i], .run_speed=280.0f, .run_acceleration=1440.0f,
        .gravity_acceleration=800.0f, .gravity_max_speed=-1800.0f
    };
    return marvel_run_spawn_init(&s->run[i], c);
}

static bool ids_distinct(const MarvelNextSceneBlock *s)
{
    MarvelNextSceneId all[MARVEL_NEXT_ROLE_COUNT + MARVEL_NEXT_INELIGIBLE_ROWS + 2];
    size_t n = 0;
    for (unsigned i = 0; i < MARVEL_NEXT_ROLE_COUNT; ++i) all[n++] = s->id[i];
    for (unsigned i = 0; i < MARVEL_NEXT_INELIGIBLE_ROWS; ++i) all[n++] = s->inactive[i];
    all[n++] = s->block_id;
    all[n++] = s->garbage_id;
    for (size_t i = 0; i < n; ++i) {
        if (all[i] == 0)
            return false;
        for (size_t j = 0; j < i; ++j)
            if (all[i] == all[j])
                return false;
    }
    return true;
}

bool marvel_next_scene_bind(MarvelNextSceneBlock *s, MarvelNextSceneOps ops,
                             const MarvelNextRowConfig *rows, size_t count)
{
    if (!s || !ops.resolve || !ops.member || !ops.enemy || !ops.prop || !ops.base_message ||
        !ops.set_wave_index || !ops.global_message || !ops.world_effect || !ops.run_effect || !ops.eat_effect ||
        !ops.prop_effect || !ops.env_data || !ops.env_ops)
        return fail(s);
    *s = (MarvelNextSceneBlock){.ops=ops};
    if (!marvel_next_wave_init(&s->wave, rows, count))
        return fail(s);
    for (unsigned i = 0; i < MARVEL_NEXT_ROLE_COUNT; ++i) {
        MarvelNextObjectClass c = i == MARVEL_NEXT_ENV ? MARVEL_NEXT_OBJ_CUTSCENE
                                                      : MARVEL_NEXT_OBJ_ENEMY;
        if (!ops.resolve(ops.world, role_guid[i], c, &s->id[i]))
            return fail(s);
    }
    for (unsigned i = 0; i < MARVEL_NEXT_INELIGIBLE_ROWS; ++i)
        if (!ops.resolve(ops.world, inactive_guid[i], MARVEL_NEXT_OBJ_ENEMY, &s->inactive[i]))
            return fail(s);
    if (!ops.resolve(ops.world, block_guid, MARVEL_NEXT_OBJ_BLOCK, &s->block_id) ||
        !ops.resolve(ops.world, garbage_guid, MARVEL_NEXT_OBJ_PROP, &s->garbage_id) ||
        !ids_distinct(s))
        return fail(s);
    for (int i = 0; i < MARVEL_NEXT_RUN_COUNT; ++i)
        if (!reset_run(s, i))
            return fail(s);
    marvel_eat_init(&s->eat);
    marvel_garbage_init(&s->garbage);
    MarvelEnviroData env_data;
    if (!ops.env_data(ops.world, s->id[MARVEL_NEXT_ENV], &env_data) ||
        !marvel_enviro_city_init(&s->enviro, &env_data))
        return fail(s);
    s->bound = true;
    return true;
}

static bool authored_reset_message(MarvelNextSceneBlock *s, MarvelNextSceneId id,
                                   bool starts_active)
{
    /* CameraBlockTrigger.ResetWave preserves starts-active roles as they were,
     * but actively disables both flags for the later groups. Both get #35. */
    if (!starts_active &&
        (!world(s, id, MARVEL_NEXT_SET_ACTIVE, 0, false) ||
         !world(s, id, MARVEL_NEXT_SET_START_ACTIVE, 0, false)))
        return false;
    return message(s, id, s->block_id, 35, 0);
}

bool marvel_next_scene_block_post_reset(MarvelNextSceneBlock *s, MarvelNextSceneId block,
                                        bool authority)
{
    if (!usable(s) || block != s->block_id || !authority || s->post_reset ||
        !s->ops.set_wave_index(s->ops.world, s->block_id, 0))
        return fail(s);
    for (unsigned i = 0; i < MARVEL_NEXT_SOLO_ROWS; ++i) {
        MarvelNextRowConfig *r = &s->wave.rows[i];
        for (unsigned j = 0; j < r->count; ++j)
            if (!authored_reset_message(s, s->id[r->ordered_members[j]], r->starts_active))
                return false;
    }
    for (unsigned i = 0; i < MARVEL_NEXT_INELIGIBLE_ROWS; ++i)
        if (!authored_reset_message(s, s->inactive[i], false))
            return false;
    /* This exact block has no EndOfBlockActivation groups. */
    s->post_reset = true;
    return true;
}

bool marvel_next_scene_block_activating_enter(MarvelNextSceneBlock *s, MarvelNextSceneId block)
{
    if (!usable(s) || !s->post_reset || block != s->block_id)
        return fail(s);
    /* Actual authored wander offsets are all zero; camera phase/clock belongs
     * to the real current BeatEmUpCamera/CameraBlockTrigger adapter. */
    return world(s, s->block_id, MARVEL_NEXT_BLOCK_ZERO_WANDER, 0, true);
}

static bool observe_run(void *opaque, MarvelRunActorView *out)
{
    ActorAdapter *a = opaque;
    MarvelEatActorView v;
    if (!usable(a->scene) ||
        !a->scene->ops.enemy(a->scene->ops.world, a->id, &v))
        return fail(a->scene);
    *out = v.body;
    return true;
}
static bool apply_run(void *opaque, MarvelRunEffect effect)
{
    ActorAdapter *a = opaque;
    if (!usable(a->scene) ||
        !a->scene->ops.run_effect(a->scene->ops.world, a->id, effect))
        return fail(a->scene);
    return usable(a->scene);
}
static bool observe_eat(void *opaque, MarvelEatActorView *out)
{
    ActorAdapter *a = opaque;
    if (!usable(a->scene) ||
        !a->scene->ops.enemy(a->scene->ops.world, a->id, out))
        return fail(a->scene);
    return true;
}
static bool apply_eat(void *opaque, MarvelEatEffect effect)
{
    ActorAdapter *a = opaque;
    MarvelNextSceneBlock *s = a->scene;
    switch (effect.kind) {
    case MARVEL_EAT_REMEMBER_CAMERA_SENDER:
        return world(s, a->id, MARVEL_NEXT_ACTOR_CAMERA_SENDER, s->block_id, true);
    case MARVEL_EAT_CHANGE_OUTER_SPAWNING:
        return world(s, a->id, MARVEL_NEXT_ACTOR_CHANGE_SPAWNING, 0, true);
    case MARVEL_EAT_SET_ACTIVE:
        return world(s, a->id, MARVEL_NEXT_SET_ACTIVE, 0, true);
    default:
        if (!usable(s) || !s->ops.eat_effect(s->ops.world, a->id, effect))
            return fail(s);
        return usable(s);
    }
}
static bool observe_prop(void *opaque, bool *frozen, bool *authority)
{
    ActorAdapter *a = opaque;
    if (!usable(a->scene) ||
        !a->scene->ops.prop(a->scene->ops.world, a->id, frozen, authority))
        return fail(a->scene);
    return true;
}

static bool send_eat_signal(MarvelNextSceneBlock *s, MarvelNextSceneId sender,
                            MarvelEatSignal signal)
{
    ActorAdapter a = {s, s->id[MARVEL_NEXT_EAT]};
    const MarvelEatEnvironment e = {&a, observe_eat, apply_eat};
    MarvelEatDelivery disposition;
    if (!message(s, a.id, sender, signal == MARVEL_EAT_PROP_11 ? 11 : 36, 0) ||
        !marvel_eat_deliver(&s->eat, &e, signal, &disposition))
        return false;
    if (disposition == MARVEL_EAT_ACCEPTED) {
        MarvelEatActorView v;
        if (!observe_eat(&a, &v) || !v.in_outer_spawning || !v.body.active ||
            s->eat.action != MARVEL_EAT_WAIT)
            return fail(s); /* native FSM entry must have happened on this stack */
    }
    return true;
}

static bool apply_prop(void *opaque, MarvelGarbageEffect effect)
{
    ActorAdapter *a = opaque;
    MarvelNextSceneBlock *s = a->scene;
    if (effect.kind == MARVEL_GARBAGE_SEND_TARGETED_11) {
        /* Actual accepted PreDeath invokes this synchronously while the
         * owning prop's native attack callback is still on the stack. */
        MarvelNextPropEvent event;
        if (!marvel_next_wave_garbage_predeath(&s->wave, true, &event) ||
            event.target != MARVEL_NEXT_EAT || event.message != 11 || event.value != 0 ||
            !send_eat_signal(s, a->id, MARVEL_EAT_PROP_11))
            return fail(s);
        return true;
    }
    if (!usable(s) || !s->ops.prop_effect(s->ops.world, a->id, effect))
        return fail(s);
    return usable(s);
}

static bool send_wave_36(MarvelNextSceneBlock *s, enum MarvelNextRole role)
{
    if (role == MARVEL_NEXT_EAT)
        return send_eat_signal(s, s->block_id, MARVEL_EAT_CAMERA_36);
    const MarvelNextSceneId id = s->id[role];
    if (!message(s, id, s->block_id, 36, 0))
        return false;
    if (role == MARVEL_NEXT_ENV)
        return true; /* Its only special receiver case is #11, not #36. */
    const int i = find_run_by_id(s, id);
    ActorAdapter a = {s, id};
    const MarvelRunEnvironment e = {&a, observe_run, apply_run};
    MarvelRunActorView v;
    if (i < 0 || !observe_run(&a, &v))
        return fail(s);
    if (v.dead || v.entered_combat)
        return true;
    if (!v.authority ||
        !world(s, id, MARVEL_NEXT_ACTOR_CAMERA_SENDER, s->block_id, true) ||
        !marvel_run_spawn_reset_for_message36(&s->run[i], &e) ||
        !world(s, id, MARVEL_NEXT_ACTOR_CHANGE_SPAWNING, 0, true) ||
        !world(s, id, MARVEL_NEXT_SET_ACTIVE, 0, true) ||
        !observe_run(&a, &v) || !v.active ||
        s->run[i].stage != MARVEL_RUN_TRAVERSING)
        return fail(s);
    return true;
}

static bool collect(MarvelNextSceneBlock *s, MarvelNextReports *out)
{
    *out = (MarvelNextReports){0};
    for (unsigned i = 0; i < MARVEL_NEXT_ROLE_COUNT; ++i) {
        MarvelNextMemberView m;
        if (!report(s, s->id[i], &m))
            return false;
        out->actors[i] = (MarvelNextActorReport){
            .resolved=true, .active=m.active, .start_active=m.start_active,
            .enemy_blocks=m.enemy_active_in_wave
        };
        if (i == MARVEL_NEXT_ENV)
            out->env_controller_finished = marvel_enviro_city_controller_finished(&s->enviro);
    }
    return true;
}

static bool admit(MarvelNextSceneBlock *s, const MarvelNextAdmission *admission)
{
    const MarvelNextRowConfig *row = &s->wave.rows[admission->row];
    /* Insert the real member before its Reset/Active operations, not the
     * whole row atomically. Reobserve the next object after preceding
     * callbacks, so a synchronous observer sees the same registry/order. */
    for (unsigned i = 0; i < admission->member_count; ++i) {
        enum MarvelNextRole role = admission->members[i];
        MarvelNextSceneId id = s->id[role];
        MarvelNextMemberView m;
        if (!marvel_next_wave_admit_member(&s->wave, role) || !report(s, id, &m))
            return false;
        if (row->starts_active || m.start_active)
            continue;
        if (role != MARVEL_NEXT_ENV) {
            if (!m.authority || m.active)
                return fail(s); /* not the verified local authored branch */
            const int run = find_run_by_id(s, id);
            if (run < 0 || !reset_run(s, run))
                return fail(s); /* no mid-wave _C1_01 Reset on authored row 0 */
        }
        /* Ordinary Reset for Enviro too. Unlike Enemy, source permits its
         * active object on entry and the inline do-reset branch has no per-
         * actor authority check. */
        const bool reset_ok = role == MARVEL_NEXT_ENV
            ? enviro_reset(s) : world(s, id, MARVEL_NEXT_RESET_ACTOR, 0, true);
        if (!reset_ok || !world(s, id, MARVEL_NEXT_SET_ACTIVE, 0, true))
            return false;
    }

    for (unsigned i = 0; i < admission->member_count; ++i) {
        enum MarvelNextRole role = admission->members[i];
        MarvelNextSceneId id = s->id[role];
        MarvelNextMemberView m;
        if (!report(s, id, &m) ||
            (!row->starts_active && !m.start_active &&
             !world(s, id, MARVEL_NEXT_POST_RESET_ACTOR, 0, true)) ||
            !send_wave_36(s, role))
            return false;
    }
    MarvelNextReports after;
    return collect(s, &after) && marvel_next_wave_settle(&s->wave, &after);
}

static bool publish_done(MarvelNextSceneBlock *s)
{
    /* Actual StateActive.Exit notification, then enter Done (do not clear
     * owning camera). Done owner resets wander and sends all members #37,
     * not just surviving leases/eligible solo rows. Authored EndActivation
     * list is empty; role in this bounded offline path has no #72 sync. */
    if (!broadcast(s, 22) ||
        !world(s, s->block_id, MARVEL_NEXT_BLOCK_DONE_FSM, 0, true))
        return false;
    s->native_done = true;
    if (!world(s, s->block_id, MARVEL_NEXT_BLOCK_ZERO_WANDER, 0, true))
        return false;
    for (unsigned i = 0; i < MARVEL_NEXT_SOLO_ROWS; ++i) {
        const MarvelNextRowConfig *r = &s->wave.rows[i];
        for (unsigned j = 0; j < r->count; ++j)
            if (!message(s, s->id[r->ordered_members[j]], s->block_id, 37, 0))
                return false;
    }
    for (unsigned i = 0; i < MARVEL_NEXT_INELIGIBLE_ROWS; ++i)
        if (!message(s, s->inactive[i], s->block_id, 37, 0))
            return false;
    return world(s, s->block_id, MARVEL_NEXT_SCENE_PLAY_MUSIC_NON_BOSS, 0, true);
}

bool marvel_next_scene_block_tick(MarvelNextSceneBlock *s, MarvelNextSceneId block,
                                  MarvelNextCameraGate gate, float dt, MarvelNextAdmission *out)
{
    if (!usable(s) || !s->post_reset || s->in_block_tick || block != s->block_id || !out)
        return fail(s);
    s->in_block_tick = true;
    const bool initial = s->wave.phase == MARVEL_NEXT_DORMANT;
    MarvelNextReports before;
    if (!collect(s, &before) || !marvel_next_wave_tick(&s->wave, dt, gate, &before, out))
        return fail(s);
    if ((out->events & (MARVEL_NEXT_ENTER_ROW | MARVEL_NEXT_BLOCK_DONE)) &&
        (!s->ops.set_wave_index(s->ops.world, s->block_id, out->row) || !usable(s)))
        return fail(s);
    if ((out->events & MARVEL_NEXT_ENTER_ROW) &&
        (!admit(s, out) ||
         (initial && (!world(s, s->block_id, MARVEL_NEXT_BLOCK_ACTIVE_FSM, 0, true) ||
                      !broadcast(s, 21)))))
        return fail(s);
    if ((out->events & MARVEL_NEXT_BLOCK_DONE) && !publish_done(s))
        return fail(s);
    s->in_block_tick = false;
    return true;
}

bool marvel_next_scene_actor_phase(MarvelNextSceneBlock *s, MarvelNextSceneId id,
                                    MarvelNextActorPhase phase, float dt)
{
    if (!usable(s) || !id || !isfinite(dt) || dt < 0.0f)
        return fail(s);
    ActorAdapter binding = {s, id};
    bool ok = true;
    if (id == s->id[MARVEL_NEXT_EAT]) {
        const MarvelEatEnvironment e = {&binding, observe_eat, apply_eat};
        switch (phase) {
        case MARVEL_NEXT_SCENE_RESET: marvel_eat_init(&s->eat); break;
        case MARVEL_NEXT_CAM_WAIT_ENTER: ok=marvel_eat_camera_wait_enter(&s->eat, &e); break;
        case MARVEL_NEXT_CAM_WAIT_EXIT: ok=marvel_eat_camera_wait_exit(&s->eat, &e); break;
        case MARVEL_NEXT_SPAWNING_ENTER: ok=marvel_eat_outer_enter(&s->eat, &e); break;
        case MARVEL_NEXT_SPAWNING_EXIT: ok=marvel_eat_outer_exit(&s->eat, &e); break;
        case MARVEL_NEXT_OUTER_TICK: ok=marvel_eat_outer_tick(&s->eat, &e, dt); break;
        case MARVEL_NEXT_NESTED_TICK: ok=marvel_eat_nested_tick(&s->eat, &e); break;
        case MARVEL_NEXT_OUTER_POST: ok=marvel_eat_outer_post_tick(&s->eat, &e); break;
        case MARVEL_NEXT_NESTED_POST: ok=marvel_eat_nested_post_tick(&s->eat, &e); break;
        default: ok=false; break;
        }
    } else if (id == s->id[MARVEL_NEXT_ENV]) {
        if (phase == MARVEL_NEXT_SCENE_RESET)
            ok=enviro_reset(s);
        else if (phase == MARVEL_NEXT_OUTER_TICK) {
            MarvelEnviroOps e;
            ok=enviro_ops(s, &e) && marvel_enviro_city_tick(&s->enviro, &e, dt);
        }
    } else if (id == s->garbage_id) {
        const MarvelGarbageEnvironment e = {&binding, observe_prop, apply_prop};
        if (phase == MARVEL_NEXT_SCENE_RESET)
            marvel_garbage_init(&s->garbage);
        else if (phase == MARVEL_NEXT_OUTER_TICK)
            ok=marvel_garbage_tick(&s->garbage, &e, dt);
    } else {
        int i = find_run_by_id(s, id);
        if (i < 0)
            return fail(s);
        const MarvelRunEnvironment e = {&binding, observe_run, apply_run};
        MarvelRunSpawn *run = &s->run[i];
        switch (phase) {
        case MARVEL_NEXT_SCENE_RESET: ok=reset_run(s, i); break;
        case MARVEL_NEXT_HIDDEN_ENTER: ok=marvel_run_spawn_prepare(run, &e); break;
        case MARVEL_NEXT_HIDDEN_EXIT: break; /* retained native body/visible/hurt path */
        case MARVEL_NEXT_SPAWNING_ENTER: ok=marvel_run_spawn_start_post(run, &e); break;
        case MARVEL_NEXT_SPAWNING_EXIT: ok=marvel_run_spawn_outer_exit(run, &e); break;
        case MARVEL_NEXT_OUTER_TICK: ok=marvel_run_spawn_outer_tick(run, &e); break;
        case MARVEL_NEXT_NESTED_TICK: ok=marvel_run_spawn_nested_tick(run, &e); break;
        case MARVEL_NEXT_OUTER_POST: ok=marvel_run_spawn_post_tick(run, &e); break;
        case MARVEL_NEXT_NESTED_POST: break;
        default: ok=false; break;
        }
    }
    return ok && usable(s) ? true : fail(s);
}

bool marvel_next_scene_enviro_message(MarvelNextSceneBlock *s,
    MarvelNextSceneId receiver, MarvelNextSceneId sender, uint8_t type, uint8_t value)
{
    if (!usable(s) || receiver != s->id[MARVEL_NEXT_ENV] || !sender)
        return fail(s);
    return message(s, receiver, sender, type, value);
}

bool marvel_next_scene_garbage_result(MarvelNextSceneBlock *s, MarvelNextSceneId id,
                                      int kind, bool dead)
{
    if (!usable(s) || !s->post_reset || id != s->garbage_id)
        return fail(s);
    ActorAdapter binding = {s, id};
    const MarvelGarbageEnvironment e = {&binding, observe_prop, apply_prop};
    return marvel_garbage_local_attack_result(&s->garbage, &e, kind, dead) && usable(s)
           ? true : fail(s);
}

bool marvel_next_scene_block_done(const MarvelNextSceneBlock *s, MarvelNextSceneId id)
{
    return usable(s) && s->post_reset && id == s->block_id && s->native_done;
}
