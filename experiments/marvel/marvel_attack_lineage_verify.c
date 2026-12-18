#include "marvel_attack_lineage_verify.h"

#include <string.h>

/* Existing stock attacks.bin / LvlAttack representation at the pinned
 * native source; this is a verifier, not a new writer or codec. */
enum { TATK_MAGIC=0x4b544154, TATK_VERSION=1, TATK_HEADER=12, TATK_LVL_ATTACK=536 };

static uint32_t read_le32(const uint8_t *p)
{
    return (uint32_t)p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24);
}

static bool tatk_extent(MarvelCookedBytes a,size_t *count)
{
    if(!a.data||a.size<TATK_HEADER||read_le32(a.data)!=TATK_MAGIC||
        read_le32(a.data+4)!=TATK_VERSION)
        return false;
    const uint32_t n=read_le32(a.data+8);
    const size_t body=a.size-TATK_HEADER;
    if(n>INT32_MAX||body%TATK_LVL_ATTACK||body/TATK_LVL_ATTACK!=n) return false;
    *count=n;
    return true;
}

static bool known_source_class(MarvelCookedAttackClass a)
{
    switch(a) {
    case MARVEL_ATTACK_PLAIN:
    case MARVEL_ATTACK_MELEE:
    case MARVEL_ATTACK_ENEMY:
    case MARVEL_ATTACK_PLAYER:
    case MARVEL_ATTACK_PROJECTILE:return true;
    default:return false;
    }
}

MarvelAttackLineageResult marvel_attack_lineage_mount(MarvelAttackLineageRoute route,
    const void *emitter,const void *mounted_list,const MarvelAttackLineageOps *o,MarvelAttackLineageMount *out)
{
    if(route==MARVEL_ATTACK_LINEAGE_NOT_SELECTED) return MARVEL_ATTACK_LINEAGE_IGNORED;
    if(route!=MARVEL_ATTACK_LINEAGE_SELECTED_TYPED) return MARVEL_ATTACK_LINEAGE_UNSUPPORTED;
    if(!emitter||!mounted_list||!o||!out||!o->read_emitted_pack||!o->read_mounted_pack||
        !o->read_validated_catalog_count||!o->read_source_row||!o->resolve_final_source||
        !o->read_emitted_row||!o->resolve_emitted_source||!o->class_matches)
        return MARVEL_ATTACK_LINEAGE_UNAVAILABLE;

    const void *catalog=NULL;
    MarvelCookedBytes emitted={0},mounted={0};
    size_t registered_rows,source_rows,emitted_rows,mounted_rows;
    if(!o->read_emitted_pack(o->ctx,emitter,&emitted,&catalog)||!catalog||
        !o->read_mounted_pack(o->ctx,mounted_list,&mounted,&registered_rows)||
        !o->read_validated_catalog_count(o->ctx,catalog,&source_rows))
        return MARVEL_ATTACK_LINEAGE_UNAVAILABLE;
    if(!tatk_extent(emitted,&emitted_rows)||!tatk_extent(mounted,&mounted_rows)||
        emitted_rows!=registered_rows||mounted_rows!=registered_rows||
        emitted.size!=mounted.size||memcmp(emitted.data,mounted.data,mounted.size))
        return MARVEL_ATTACK_LINEAGE_REJECTED;

    *out=(MarvelAttackLineageMount){.ops=o,.emitter=emitter,.mounted_list=mounted_list,.catalog=catalog,
        .mounted_pack=mounted,.native_rows=mounted_rows,.source_rows=source_rows};
    return MARVEL_ATTACK_LINEAGE_OK;
}

MarvelAttackLineageResult marvel_attack_lineage_verify_row(const MarvelAttackLineageMount *m,
    size_t emitted_ordinal,const void *actual_native_row,MarvelAttackLineageKey *out)
{
    if(!m||!m->ops||!m->emitter||!m->catalog||!m->mounted_list||!m->mounted_pack.data||
        !actual_native_row||!out)
        return MARVEL_ATTACK_LINEAGE_UNAVAILABLE;
    if(m->mounted_pack.size<TATK_HEADER||emitted_ordinal>=m->native_rows||
        emitted_ordinal>=(m->mounted_pack.size-TATK_HEADER)/TATK_LVL_ATTACK||
        actual_native_row!=m->mounted_pack.data+TATK_HEADER+emitted_ordinal*TATK_LVL_ATTACK)
        return MARVEL_ATTACK_LINEAGE_REJECTED;

    const MarvelAttackLineageOps *o=m->ops;
    MarvelAttackEmissionObservation edge={0};
    if(!o->read_emitted_row(o->ctx,m->emitter,emitted_ordinal,&edge))
        return MARVEL_ATTACK_LINEAGE_UNAVAILABLE;
    if(edge.emitted_ordinal!=emitted_ordinal||edge.source_ordinal>=m->source_rows)
        return MARVEL_ATTACK_LINEAGE_REJECTED;
    MarvelAttackLineageKey source={0};
    if(!o->read_source_row(o->ctx,m->catalog,edge.source_ordinal,&source))
        return MARVEL_ATTACK_LINEAGE_UNAVAILABLE;
    const MarvelCookedGuid empty={{0}};
    if(!known_source_class(source.authored_class)||source.authored_class!=edge.source.authored_class||
        !memcmp(source.final_id.identity,empty.identity,sizeof empty.identity)||
        memcmp(source.final_id.identity,edge.source.final_id.identity,sizeof source.final_id.identity))
        return MARVEL_ATTACK_LINEAGE_REJECTED;
    size_t first,reverse_ordinal;
    bool unique,class_ok;
    if(!o->resolve_final_source(o->ctx,m->catalog,source.final_id,&first,&unique))
        return MARVEL_ATTACK_LINEAGE_UNAVAILABLE;
    if(!unique||first!=edge.source_ordinal) return MARVEL_ATTACK_LINEAGE_REJECTED;
    if(!o->resolve_emitted_source(o->ctx,m->emitter,edge.source_ordinal,&reverse_ordinal,&unique))
        return MARVEL_ATTACK_LINEAGE_UNAVAILABLE;
    if(!unique||reverse_ordinal!=emitted_ordinal) return MARVEL_ATTACK_LINEAGE_REJECTED;
    if(!o->class_matches(o->ctx,actual_native_row,source.authored_class,&class_ok))
        return MARVEL_ATTACK_LINEAGE_UNAVAILABLE;
    if(!class_ok) return MARVEL_ATTACK_LINEAGE_REJECTED;

    *out=source;
    return MARVEL_ATTACK_LINEAGE_OK;
}
