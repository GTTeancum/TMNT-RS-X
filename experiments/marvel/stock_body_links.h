#ifndef MARVEL_STOCK_BODY_LINKS_H
#define MARVEL_STOCK_BODY_LINKS_H
#include "stock_displacement.h"
#include "stage01_boot.h"

typedef struct MarvelStockBodyLink {
    MarvelStage01Id identity;
    const MarvelSoloBody *body;
    MarvelStockDisplacement *motion;
    bool owner_is_network_object,has_link_parent,permanent,fallthrough_link;
} MarvelStockBodyLink;
typedef struct MarvelStockBodyLinkOps {
    void *ctx;
    size_t (*count)(void *,const MarvelSoloBody *);
    bool (*at)(void *,const MarvelSoloBody *,size_t,MarvelStockBodyLink *);
    bool (*parent_playfield_type)(void *,const MarvelSoloBody *,unsigned *);
    bool (*mark_child_fallthrough)(void *,MarvelStage01Id);
    bool (*move_child_then_store_delta)(void *,MarvelStage01Id,MarvelRingPoint new_pos,MarvelRingPoint delta);
    bool (*remove_child_and_reset_link)(void *,const MarvelSoloBody *,MarvelStage01Id);
    bool (*publish_linked_position_if_same_body)(void *,const MarvelSoloBody *);
} MarvelStockBodyLinkOps;

bool marvel_stock_body_link_tick(const MarvelStockBodyLinkOps *,const MarvelSoloBody *);
bool marvel_stock_body_link_sync(const MarvelStockBodyLinkOps *,const MarvelSoloBody *,bool has_link_parent);

typedef struct MarvelStockVisualLinkOps {
    void *ctx;
    bool (*active_dirty_parent)(void *);
    bool (*parent_child_position)(void *,MarvelRingPoint *);
    bool (*read_position)(void *,MarvelRingPoint *);
    bool (*write_position)(void *,MarvelRingPoint);
    bool (*child_dirty)(void *);
} MarvelStockVisualLinkOps;
bool marvel_stock_visual_link_update(const MarvelStockVisualLinkOps *,MarvelRingPoint *prior_attachment,bool *dirty);
#endif
