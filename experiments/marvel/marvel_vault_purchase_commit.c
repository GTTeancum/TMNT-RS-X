#include "marvel_vault_purchase_commit.h"

MarvelVaultPurchaseCommitResult marvel_vault_commit_held_purchase(
    const MarvelVaultCatalog *catalog, const MarvelVaultPurchaseCommitOps *ops,
    float held_seconds)
{
    if (!(held_seconds > 1.0f))
        return MARVEL_VAULT_PURCHASE_NOT_REACHED;
    if (!ops || !ops->selected)
        return MARVEL_VAULT_PURCHASE_UNAVAILABLE;

    void *const menu = ops->menu;
    MarvelVaultPurchaseSelection selection;
    uint64_t cube;
    const SaveGuid *id;
    if (!ops->selected(menu, &selection, &cube, &id))
        return MARVEL_VAULT_PURCHASE_UNAVAILABLE;
    if (selection == MARVEL_VAULT_SELECTION_NO_TYPED_CUBE)
        return MARVEL_VAULT_PURCHASE_NO_TYPED_SELECTION;
    if (selection != MARVEL_VAULT_SELECTION_TYPED_ITEM || !cube || !id ||
        !catalog || (catalog->vault_item_count && !catalog->vault_item_ids) ||
        !ops->local_host_save ||
        !ops->set_visual_unlocked || !ops->set_unlock_timer || !ops->request_save ||
        !ops->update_selection_description || !ops->update_progress ||
        !ops->reset_held_timer || !ops->set_active_buttons_cancel_only ||
        !ops->stop_unlocking_sound_immediate || !ops->play_unlock_sound)
        return MARVEL_VAULT_PURCHASE_UNAVAILABLE;
    const MarvelVaultView *save;
    if (!ops->local_host_save(menu, &save) || !save || !save->has_item ||
        !save->save_item || !save->increment_stat)
        return MARVEL_VAULT_PURCHASE_UNAVAILABLE;

    if (!ops->set_visual_unlocked(menu, cube) ||
        !ops->set_unlock_timer(menu, cube, 0.10f) ||
        !marvel_vault_unlock_item(catalog, save, id, true) ||
        !ops->request_save(menu, save) ||
        !ops->update_selection_description(menu) ||
        !ops->update_progress(menu) ||
        !ops->reset_held_timer(menu) ||
        !ops->set_active_buttons_cancel_only(menu) ||
        !ops->stop_unlocking_sound_immediate(menu) ||
        !ops->play_unlock_sound(menu))
        return MARVEL_VAULT_PURCHASE_INCOMPLETE;
    return MARVEL_VAULT_PURCHASE_SEQUENCE_FINISHED;
}
