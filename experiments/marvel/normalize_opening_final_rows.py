"""Decode private scalars for the last solo rows of authored Camblock_Intro."""
import argparse
import json
import math
import os
from pathlib import Path
import struct

from normalize_opening import (
    P, SCENE, SEQUENCES, SETTINGS, Reader, ParseError, actor, actor_spawn_id,
    actor_animation_fields, camera_blocks, get_many, global_fields, group_members,
    sequence_candidates, single,
)
from pack_opening_terrain import ENTRY

SELECTED = {
    8: ('#Camblock_Intro_Wave_2', 'BugTrooperMelee_013', '0b7db37f-415f-49be-9cc9-63cb27232828',
        (680,744,0), 0.0, '8cfab8bd-fb08-4986-9875-1d87097c44ce',
        'Dropin_SmallBounce', 45.0, 60.0, 150.0),
    12: ('#Camblock_Intro_Wave_7', 'BugTrooperMelee_044', 'adc8c1bd-7d96-48be-99ec-b9c1a47aabcd',
         (800,744,0), 0.5, '3a4d08d7-bbbd-4fcf-9473-18624f8a81e9',
         'Hopin_Med', 0.0, 40.0, 370.0),
    13: ('#Camblock_Intro_Wave_8', 'BugTrooperMelee_045', '6fdf2864-26f2-4dba-ba87-884d559b1182',
         (816,792,0), 0.0, '3a4d08d7-bbbd-4fcf-9473-18624f8a81e9',
         'Hopin_Med', 0.0, 40.0, 370.0),
}


def spawn_actions(raw, sequences, sid, name, vertical, horizontal, speed):
    if actor_spawn_id(raw) != sid:
        raise ParseError('unexpected actor spawn reference')
    drop_first = name == 'Dropin_SmallBounce'
    r = single(sequence_candidates(sequences, sid, 3 if drop_first else 2),
               'selected typed final-block spawn sequence')
    r.expect(P + 'SpawnTriggerActionReadWriter')
    out = [{'kind':'SpawnTrigger'}]
    if drop_first:
        r.expect(P + 'FallFromDropPositionSpawnActionReadWriter')
        out.append({'kind':'FallFromDropPosition'})
    r.expect(P + 'JumpToPositionSpawnActionReadWriter')
    v,h,peak,rate = r.unpack('<f'),r.unpack('<f'),r.flag(),r.unpack('<f')
    if (v,h,peak,rate) != (vertical,horizontal,False,speed):
        raise ParseError('unexpected final-block jump parameters')
    out.append(dict(kind='JumpToPosition', vertical_degrees=v, horizontal_degrees=h,
                    end_at_peak=peak, speed=rate))
    r.expect(sid)
    r.expect(name)
    return dict(id=sid, name=name, actions=out)


def validate_terrain(raw, min_x, max_x, *, pad_x=16):
    p=Reader(raw)
    p.expect('Paris.Engine.Graphics.Playfield.PlayfieldReadWriter')
    if (p.u32(), p.flag(), p.flag(), p.unpack('<h')) != (3,False,True,3):
        raise ParseError('unsupported Level01 playfield header')
    p.expect('Paris.Engine.Graphics.Playfield.TileLayer+TileLayerReadWriter')
    if (p.str(), p.flag(), *(p.unpack('<h') for _ in range(4))) != ('Collision',True,3,0,8,8):
        raise ParseError('unsupported Level01 collision geometry')
    if (p.str(),p.str(),p.flag(),p.unpack('<Q'),p.str()) != ('','Editor\\collisionkit',False,0,'Background'):
        raise ParseError('unexpected Level01 collision identifier')
    width,height,encoding=p.unpack('<h'),p.unpack('<h'),p.unpack('<B')
    if (width,height,encoding) != (702,102,0):
        raise ParseError('unsupported Level01 collision layout')
    grid=p.take(width*height*2)
    y0,y1=720,816
    # Minimum excludes unsupported/unneeded rows; separately check a padded
    # recommendation. No actual per-cell collision payload is emitted here.
    padded_x=max_x+pad_x
    if min_x<0 or min_x>=max_x or pad_x<0 or padded_x>width*8 or any(
            x%8 for x in (min_x,max_x,padded_x)):
        raise ParseError('invalid bounded Intro crop')
    for y in range(y0,y1,8):
        for x in range(min_x,padded_x,8):
            at=2*((y//8)*width+x//8)
            if tuple(grid[at:at+2]) != (5 if y==y0 else 4,0):
                raise ParseError(f'nonflat or effect-bearing collision at {x},{y}')
    return dict(minimum_candidate_crop=[min_x,y0,max_x,y1],
                checked_padded_crop=[min_x,y0,padded_x,y1], tile_size=8,
                minimum_grid=[(max_x-min_x)//8,(y1-y0)//8],
                padded_grid=[(padded_x-min_x)//8,(y1-y0)//8],
                wall_band_y=[720,728], flat_floor_y=[728,816])


def recover_entries(entries):
    scene=entries[SCENE]
    rows=dict(camera_blocks(scene))['Camblock_Intro']
    if len(rows)!=14 or [i for i,r in enumerate(rows) if r.mask&1] != [0,1,2,3,4,6,8,12,13]:
        raise ParseError('unexpected solo eligibility or final row')
    result={}
    for ix,(group,name,gid,origin,delay,seq_id,seq_name,elev,az,speed) in SELECTED.items():
        row=rows[ix]
        if (row.group,row.mask,row.delay,row.threshold,row.start_active)!=(group,7,delay,0,False):
            raise ParseError(f'bad final solo wave {ix}')
        if single(group_members(scene,group),'final solo wave member')!=gid:
            raise ParseError(f'bad final solo member {ix}')
        got,xyz,starts,r,raw=actor(scene,'EnemyReadWriter',name)
        asset,face,hp,anim=actor_animation_fields(r,raw)
        # After FaceRightOnStart comes the final AnimatedGameObject flag,
        # then Actor2d's four int32 CollisionBox and two camera bounds offsets.
        r.flag()
        body=tuple(r.unpack('<i') for _ in range(4))
        camera_offsets=tuple(r.unpack('<i') for _ in range(2))
        if (got,xyz,starts,asset,face,hp,body,camera_offsets)!=(
            gid,origin,True,r'Animations\Enemies\Bug\BugRank01',False,100,(-16,-8,32,16),(0,0)):
            raise ParseError(f'bad typed final solo actor {ix}')
        sequence=spawn_actions(raw,entries[SEQUENCES],seq_id,seq_name,elev,az,speed)
        cos_e=math.cos(math.radians(elev))
        launch=[-speed*cos_e*math.cos(math.radians(az)),
                speed*cos_e*math.sin(math.radians(az)),
                speed*math.sin(math.radians(elev))]
        result[str(ix)]=dict(actor=name,actor_id=gid,group=group,tier_mask=row.mask,
                             delay_s=row.delay,threshold=row.threshold,wave_start_active=row.start_active,
                             origin=xyz,raw_start_active=starts,facing_right=face,animation_set=asset,
                             hp_unscaled=hp,animations=anim,body=body,camera_bounds_offsets=camera_offsets,
                             spawn_sequence=sequence,derived_launch_velocity=launch)
    max_right=max(a['origin'][0]+a['body'][0]+a['body'][2] for a in result.values())
    max_right=math.ceil(max_right/8)*8
    terrain=validate_terrain(entries[ENTRY],320,max_right)
    return dict(schema='marvel-opening-final-solo-private/v1',rows=result,
                solo_progression=[0,1,2,3,4,6,8,12,13], terrain_coverage=terrain,
                gravity_settings=global_fields(entries[SETTINGS]),
                not_observed=['retail launch or landing frame, collision-adjusted pose, and camera tick offset',
                              'knockback, chase and projection outside the bounded loaded terrain',
                              'unlock tick and subsequent stage traversal'])


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('archive',type=Path)
    p.add_argument('output',type=Path)
    a=p.parse_args()
    try:
        parent=a.output.parent.resolve(strict=True)
        if any((q/'.git').is_file() or (q/'.git'/'HEAD').is_file() for q in (parent,*parent.parents)):
            raise ValueError('output must stay outside Git worktrees')
        data=recover_entries(get_many(a.archive,[SCENE,SEQUENCES,SETTINGS,ENTRY]))
        blob=json.dumps(data,indent=2,sort_keys=True,allow_nan=False).encode()+b'\n'
        fd=os.open(parent/a.output.name,os.O_WRONLY|os.O_CREAT|os.O_EXCL,0o600)
        with os.fdopen(fd,'wb') as f:
            f.write(blob)
    except (OSError,ValueError,EOFError,KeyError,IndexError,struct.error) as e:
        p.exit(1,f'FAIL: {e}\n')
    print('Verified final solo rows and source collision footprint.')


if __name__=='__main__':
    main()
