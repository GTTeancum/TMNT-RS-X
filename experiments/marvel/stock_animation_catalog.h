#ifndef MARVEL_STOCK_ANIMATION_CATALOG_H
#define MARVEL_STOCK_ANIMATION_CATALOG_H
#include "stock_animator_clock.h"

typedef struct MarvelStockAnimAnchor { MarvelCookedBytes name; float x,y; } MarvelStockAnimAnchor;
typedef struct MarvelStockAnimBox { MarvelCookedRect rect; MarvelCookedBytes name; } MarvelStockAnimBox;
typedef struct MarvelStockAnimRange { size_t offset,count; } MarvelStockAnimRange;
typedef struct MarvelStockAnimClipRecord { MarvelCookedClip value; size_t first_frame; } MarvelStockAnimClipRecord;
typedef struct MarvelStockAnimFrameRecord {
    MarvelCookedFrame value;
    MarvelStockAnimRange anchors,attack,defender,messages;
} MarvelStockAnimFrameRecord;

typedef struct MarvelStockAnimCatalog {
    MarvelCookedAnimatorMeta meta;
    MarvelCookedBytes backing; /* caller retains until after discard */
    MarvelStockAnimClipRecord *clips;
    MarvelStockAnimFrameRecord *frames;
    MarvelStockAnimAnchor *anchors;
    MarvelStockAnimBox *attack,*defender;
    MarvelCookedFrameMessage *messages;
    MarvelCookedBytes *palettes,*textures;
    size_t nclips,nframes,nanchors,nattack,ndefender,nmessages,npalettes,ntextures;
    size_t clip_capacity,frame_capacity,anchor_capacity,attack_capacity,defender_capacity;
    size_t message_capacity,palette_capacity,texture_capacity;
} MarvelStockAnimCatalog;

/* Original native metadata only: no texture bytes. On failure existing
 * catalog is kept; pass a zero-initialized catalog on first load. */
bool marvel_stock_animation_load(MarvelStockAnimCatalog *,MarvelCookedBytes);
void marvel_stock_animation_discard(MarvelStockAnimCatalog *);
bool marvel_stock_animation_clip(const MarvelStockAnimCatalog *,int32_t,MarvelCookedClip *);
bool marvel_stock_animation_clock_frame(const MarvelStockAnimCatalog *,int32_t clip,int32_t frame,
                                        MarvelStockAnimFrame *);
const MarvelStockAnimFrameRecord *marvel_stock_animation_frame(const MarvelStockAnimCatalog *,int32_t clip,int32_t frame);
/* Ordinal-insensitive, last duplicate wins as stock Init's indexer writes.
 * Scope handles ASCII authored identifiers only; other strings need the
 * actual Unicode comparer, not locale-dependent fallback. */
bool marvel_stock_animation_lookup(const MarvelStockAnimCatalog *,MarvelCookedBytes name,int32_t *);
#endif
