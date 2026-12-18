#ifndef MARVEL_DELTA_VAULT_H
#define MARVEL_DELTA_VAULT_H

#include "save.h" /* TMNT native SaveGuid; no second save backend. */
#include <stddef.h>

/* Independent Marvel title records. Never write these into TMNT's TSAV
 * struct or reinterpret a TMNT challenge/cameo GUID as a Vault entry. */
typedef enum MarvelVaultStat {
    MARVEL_VAULT_STAT_ITEM_UNLOCKED,
    MARVEL_VAULT_STAT_CUBE_COLLECTED
} MarvelVaultStat;

typedef struct MarvelVaultCatalog {
    const char *const *pickup_ids;
    size_t pickup_count;
    const SaveGuid *vault_item_ids;
    size_t vault_item_count;
    /* Authored TeamRank.Reward enum in existing rank-list order. */
    const int32_t *rank_rewards,*rank_xp;
    size_t rank_reward_count;
} MarvelVaultCatalog;

typedef struct MarvelVaultView {
    void *owner;
    bool (*has_collected)(void *,const char *,bool *);
    bool (*save_collected)(void *,const char *);
    bool (*has_item)(void *,const SaveGuid *,bool *);
    bool (*save_item)(void *,const SaveGuid *);
    bool (*count_collected)(void *,size_t *);
    bool (*count_items)(void *,size_t *);
    bool (*increment_stat)(void *,MarvelVaultStat,float);
} MarvelVaultView;

typedef struct MarvelVaultBalance {
    size_t earned,spent,available;
} MarvelVaultBalance;

/* Call only after the ordinary actor's base Pickup effect. A null view is
 * the original no-save no-op. The owner is the collecting hero's actual
 * current save, not the host save or a global progression singleton. */
bool marvel_vault_after_pickup(const MarvelVaultCatalog *,const MarvelVaultView *,const char *cube_id);
bool marvel_vault_item_is_unlocked(const MarvelVaultView *,const SaveGuid *,bool cheat_unlock_all,
                                   bool *unlocked);
bool marvel_vault_unlock_item(const MarvelVaultCatalog *,const MarvelVaultView *,const SaveGuid *,
                              bool count_stat);
bool marvel_vault_read_balance(const MarvelVaultCatalog *,const MarvelVaultView *,int32_t team_rank,
                               bool cheat_all_cubes,MarvelVaultBalance *);
/* GameSettings.ConvertXPToTeamRank: first unmet XP requirement in
 * authored order. Caller supplies the real persistent total team XP. */
bool marvel_vault_team_rank(const MarvelVaultCatalog *,int32_t,int32_t *);
/* In-game collectible currency, handled by the current menu
 * owner. Read the native Accept state and hold seconds; no second timer. */
bool marvel_vault_hold_reached(bool accept_triggered,bool accept_active,
                               const MarvelVaultBalance *,float held_seconds);
#endif
