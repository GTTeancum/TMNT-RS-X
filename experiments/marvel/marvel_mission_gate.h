#ifndef MARVEL_MISSION_GATE_H
#define MARVEL_MISSION_GATE_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct MarvelMissionView {
    const char *name,*id;
    bool debug_only;
    size_t prerequisite_count;
} MarvelMissionView;

typedef struct MarvelMissionGateOps {
    void *ctx;
    size_t (*stage_count)(void *);
    bool (*stage_at)(void *,size_t,uint64_t *);
    bool (*stage)(void *,uint64_t,MarvelMissionView *);
    /* Exact StageID::GetStage result. Zero means unresolved managed ID. */
    bool (*resolve_prerequisite)(void *,uint64_t,size_t,uint64_t *);
    /* Missing save entry reports count zero; storage uses the actual save. */
    bool (*completion_count)(void *,const char *,int32_t *);
} MarvelMissionGateOps;

/* Menu-only Marvel eligibility. Existing engine still owns selection,
 * run/retry/saves; caller provides scratch equal to a valid catalog depth. */
bool marvel_mission_gate(const MarvelMissionGateOps *,uint64_t stage,bool unlock_cheat,
                          uint64_t *scratch,size_t capacity,bool *unlocked);
bool marvel_mission_completion(const MarvelMissionGateOps *,const char *id_or_all,bool *);
#endif
