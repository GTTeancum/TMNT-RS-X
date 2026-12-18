#ifndef MARVEL_STOCK_CAMERA_FLIGHT_H
#define MARVEL_STOCK_CAMERA_FLIGHT_H
#include "cooked_scene_read.h"
#include "stage01_boot.h"

typedef struct MarvelStockFlight {
    int32_t *hashes;
    size_t count,capacity;
    int32_t max_in_flight;
    float min_delay,max_delay,allowed_timer;
} MarvelStockFlight;
typedef struct MarvelStockFlightOps {
    void *ctx;
    bool (*get_id)(void *,MarvelStage01Id,MarvelCookedGuid *);
    int32_t (*stock_guid_hash)(void *,MarvelCookedGuid);
    /* Retail calls new System.Random(), then NextDouble() once. This is
     * not the shared scene RNG and not a fixed seed. */
    bool (*new_random_first_double)(void *,double *);
} MarvelStockFlightOps;
typedef struct MarvelStockFlightBlocks {
    void *ctx;
    bool (*has_actual_scene)(void *,MarvelStage01Id,bool *);
    size_t (*block_count)(void *,MarvelStage01Id);
    bool (*at_block)(void *,MarvelStage01Id,size_t,MarvelStage01Id *);
    size_t (*wave_count)(void *,MarvelStage01Id);
    bool (*wave_group)(void *,MarvelStage01Id,size_t,MarvelStage01Id *);
    size_t (*member_count)(void *,MarvelStage01Id);
    bool (*member_key)(void *,MarvelStage01Id,size_t,MarvelCookedGuid *);
} MarvelStockFlightBlocks;

typedef bool (*MarvelStockFlightTick)(void *,MarvelStage01Id,float);
bool marvel_stock_camera_block_tick(MarvelStockFlight *,void *,MarvelStage01Id,float,
                                    MarvelStockFlightTick,MarvelStockFlightTick);

bool marvel_stock_flight_may_enter(const MarvelStockFlight *);
void marvel_stock_flight_timer_tick(MarvelStockFlight *,float);
bool marvel_stock_flight_start(MarvelStockFlight *,const MarvelStockFlightOps *,MarvelStage01Id);
bool marvel_stock_flight_finish(MarvelStockFlight *,const MarvelStockFlightOps *,MarvelStage01Id);
bool marvel_stock_find_flight_block(const MarvelStockFlightBlocks *,const MarvelStockFlightOps *,
                                   MarvelStage01Id,MarvelStage01Id *);
typedef bool (*MarvelStockFlightResolve)(void *,MarvelStage01Id,MarvelStockFlight **);
bool marvel_stock_enemy_release_flight(const MarvelStockFlightBlocks *,const MarvelStockFlightOps *,
                                       void *,MarvelStockFlightResolve,MarvelStage01Id);
#endif
