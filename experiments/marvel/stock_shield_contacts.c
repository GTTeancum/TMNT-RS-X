#include "stock_shield_contacts.h"

bool marvel_stock_valid_shield(MarvelStockShieldContact a)
{
    if (a.has_body_shield) return true;
    if (!a.has_box_record) return false;
    if (a.actual_box_type!=2u) return a.actual_box_type==4u;
    if (a.owner_is_projectile || (a.owner_is_character&&!a.owner_grounded))
        if (a.owner_actual_x_speed!=0.0f)
            return (a.owner_actual_x_speed<0.0f)==a.defender_facing_right;
    if (!a.owner_animator_present) return true;
    /* IsFacing uses exact world X and treats equality as right-facing.
     * Invoke the two checks separately, not an opposite-facing shortcut. */
    const bool defender_faces=(a.defender_world_x-a.owner_world_x>0.0f)?
                              !a.defender_facing_right:a.defender_facing_right;
    const bool owner_faces=(a.owner_world_x-a.defender_world_x>0.0f)?
                           !a.owner_facing_right:a.owner_facing_right;
    return defender_faces&&owner_faces;
}

bool marvel_stock_filter_defender_contacts(bool extended,MarvelStockShieldSetup setup,
    int *indices,size_t n,MarvelShieldContactRead read,void *ctx,bool *dodged)
{
    if (!dodged || (n&&!indices)) return false;
    *dodged=false;
    if (!extended) return true;
    if (setup!=MARVEL_STOCK_SHIELD_BLOCKER && setup!=MARVEL_STOCK_WEAK_SPOTS &&
        setup!=MARVEL_STOCK_PERFECT_DODGER)
        return true; /* No source mode installed. */
    if (!read && n) return false;
    int shield=-1;
    bool nonshield=false;
    for (size_t i=0;i<n;++i) {
        MarvelStockShieldContact x;
        if (!read(ctx,indices[i],&x)) return false;
        if (setup==MARVEL_STOCK_PERFECT_DODGER) {
            if (x.has_box_record && x.actual_box_type==32u) {
                *dodged=true;
                break;
            }
        } else if (marvel_stock_valid_shield(x)) {
            shield=indices[i];
            if (setup==MARVEL_STOCK_SHIELD_BLOCKER) break; /* first valid */
        } else {
            nonshield=true;
        }
    }
    if (setup==MARVEL_STOCK_SHIELD_BLOCKER && shield!=-1) {
        for (size_t i=0;i<n;++i)
            if (indices[i]!=shield) indices[i]=-1;
    }
    if (setup==MARVEL_STOCK_WEAK_SPOTS && nonshield && shield!=-1) {
        for (size_t i=0;i<n;++i)
            if (indices[i]==shield) indices[i]=-1; /* last valid */
    }
    return true;
}

MarvelStockShieldAction marvel_stock_shield_result(bool grab,bool can_block,
    bool auto_blocks,bool breaker,bool shield_type)
{
    if (grab&&can_block) return MARVEL_SHIELD_NOT_HANDLED;
    if (!auto_blocks&&(breaker||(!shield_type&&!can_block)))
        return MARVEL_SHIELD_PASS_THROUGH;
    if (auto_blocks||can_block||shield_type)
        return MARVEL_SHIELD_CONSUME_AND_BLOCK;
    return MARVEL_SHIELD_NOT_HANDLED;
}
