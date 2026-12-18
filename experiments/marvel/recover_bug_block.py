#!/usr/bin/env python3
"""Recover the ordinary Bug Block seam from an owned archive. Output stays private."""
import json
from pathlib import Path
import re
import struct
import sys

from recover_combat import Reader, ParseError, markers, get_many, read_anim

from normalize_opening import actor, SCENE, BUG_ANIM  # noqa


def single(items, label):
    if len(items) != 1:
        raise ParseError(f'expected one {label}, got {len(items)}')
    return items[0]


def block_fields(raw):
    fields = []
    for tag in markers(raw, 'AnimationIDReadWriter'):
        r = Reader(raw[tag.end():])
        if r.str() != 'Block':
            continue
        r.expect('ParisSerializer.AnimationIDReadWriter')
        fields.append(dict(clip='Block', flying_clip=r.str(), duration=r.unpack('<f'),
                           incoming_chance=r.unpack('<f'), incoming_even_unblockable=r.flag(),
                           projectile_chance=r.unpack('<f'), preventive_chance=r.unpack('<f'),
                           incoming_max_distance=r.unpack('<i'), preventive_period=r.unpack('<f')))
    out = single(fields, 'Block animation plus inline block settings')
    kd = single(list(markers(raw, 'KnockdownTypeIDReadWriter')), 'default knockdown anchor')
    r = Reader(raw[kd.end():])
    if r.str() != r.str():
        raise ParseError('knockdown inline references disagree')
    out.update(max_counter_delay=r.unpack('<f'), melee_count=r.u32())
    attack = single(list(markers(raw, 'EnemyAttackIDReadWriter')), 'spawn attack anchor')
    p = attack.start() - 37
    if p < 12 or not re.fullmatch(rb'\$[0-9a-f-]{36}', raw[p:attack.start()]):
        raise ParseError('missing typed predecessor spawner GUID')
    out['shield_block'] = struct.unpack_from('<i', raw, p - 4)[0]
    return out


def main(archive):
    d = get_many(archive, [SCENE, BUG_ANIM])
    vals = {}
    for name in ('BugTrooperMelee_020', 'BugTrooperMelee_001'):
        vals[name] = block_fields(actor(d[SCENE], 'EnemyReadWriter', name)[-1])
    if vals['BugTrooperMelee_020'] != vals['BugTrooperMelee_001']:
        raise ParseError('opening actors have different block fields; build fixtures per actor')
    clip = read_anim(d[BUG_ANIM])[0]['Block']
    f = single(clip['frames'], 'Block hold frame')
    if clip['cycle_on_last_frame'] or f['attack_boxes'] or f['messages']:
        raise ParseError('Block animation no longer matches ordinary holder')
    print(json.dumps(dict(actors=vals, block_frame=dict(duration=f['duration_s'],
                                                         hurt_boxes=f['hurt_boxes'])),
                     indent=2))
    return 0


if __name__ == '__main__':
    if len(sys.argv) != 2:
        sys.exit('Usage: recover_bug_block.py <owned archive>')
    try:
        sys.exit(main(sys.argv[1]))
    except (OSError, KeyError, ValueError, EOFError, struct.error) as e:
        sys.exit(f'FAIL: {e}')
