#ifndef MARVEL_STOCK_ACTOR_FSM_H
#define MARVEL_STOCK_ACTOR_FSM_H
#include <stdbool.h>

enum { MARVEL_FSM_NO_STATE=255 };
typedef enum MarvelStockFsmEvent {
    MARVEL_FSM_ENTER=0,MARVEL_FSM_TICK=1,MARVEL_FSM_POST_TICK=2,MARVEL_FSM_EXIT=4
} MarvelStockFsmEvent;
typedef struct MarvelStockFsm {
    int current,previous,next,count;
    bool has_changed,can_change_between_ticks;
} MarvelStockFsm;
typedef bool (*MarvelStockFsmInvoke)(void *,int state,MarvelStockFsmEvent,float dt);

/* Init matches engine initialization, which leaves previous/next and the
 * inter-tick flag untouched. Start with the actual zeroed fresh object or
 * reuse an initialized actor exactly as the caller's lifecycle dictates. */
void marvel_stock_fsm_init(MarvelStockFsm *);
void marvel_stock_fsm_pre_tick(MarvelStockFsm *);
bool marvel_stock_fsm_tick(MarvelStockFsm *,MarvelStockFsmInvoke,void *,float dt);
bool marvel_stock_fsm_post_tick(MarvelStockFsm *,MarvelStockFsmInvoke,void *,float dt);
/* Same-state change really invokes Exit+Enter; synchronously nested calls
 * see live NextState/CurrentState. Do not collapse to a frame-end queue. */
bool marvel_stock_fsm_change(MarvelStockFsm *,MarvelStockFsmInvoke,void *,int new_state);
#endif
