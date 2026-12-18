#include "stock_actor_fsm.h"
#include <math.h>

void marvel_stock_fsm_init(MarvelStockFsm *s)
{
    s->current=MARVEL_FSM_NO_STATE;
    s->has_changed=false;
}
void marvel_stock_fsm_pre_tick(MarvelStockFsm *s)
{
    if (!s->can_change_between_ticks) s->has_changed=false;
}
static bool invoke_current(MarvelStockFsm *s,MarvelStockFsmInvoke f,void *x,
                           MarvelStockFsmEvent e,float dt)
{
    if (!s||!f||!isfinite(dt)||dt<0.0f) return false;
    if (s->current==MARVEL_FSM_NO_STATE) return true;
    if (s->current<0||s->current>=s->count) return false;
    return f(x,s->current,e,dt);
}
bool marvel_stock_fsm_tick(MarvelStockFsm *s,MarvelStockFsmInvoke f,void *x,float dt)
{
    return invoke_current(s,f,x,MARVEL_FSM_TICK,dt);
}
bool marvel_stock_fsm_post_tick(MarvelStockFsm *s,MarvelStockFsmInvoke f,void *x,float dt)
{
    if (!invoke_current(s,f,x,MARVEL_FSM_POST_TICK,dt)) return false;
    if (s->can_change_between_ticks) s->can_change_between_ticks=false;
    return true;
}
bool marvel_stock_fsm_change(MarvelStockFsm *s,MarvelStockFsmInvoke f,void *x,int requested)
{
    if (!s||!f) return false;
    if (requested<0||requested>=s->count) return true;
    s->next=requested;
    if (s->current>=0&&s->current<s->count&&
        !f(x,s->current,MARVEL_FSM_EXIT,0.0f))
        return false;
    s->previous=s->current; /* read again after synchronous Exit, not before */
    s->current=requested;
    if (!f(x,s->current,MARVEL_FSM_ENTER,0.0f)) return false;
    s->has_changed=true;
    s->next=MARVEL_FSM_NO_STATE;
    return true;
}
