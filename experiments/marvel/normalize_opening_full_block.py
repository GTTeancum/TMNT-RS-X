"""Opt-in scalar-only Camblock_Intro extension; use normalize_opening --full-block."""
from normalize_opening import (
    ParseError, PLAYFIELD, SCENE, actor, actor_animation_fields, actor_spawn_id, group_members,
)
from normalize_opening_final_rows import (
    recover_entries as recover_final_entries, validate_terrain,
)

SOLO = (0, 1, 2, 3, 4, 6, 8, 12, 13)
COMBAT = (2, 4, 6, 8, 12, 13)
BLOCK = 'Camblock_Intro'
BLOCK_ID = 'aa2dbe56-2c84-4bfa-9b9e-7cad3aa6f192'
CAMERA = 'BeatEmUpCamera'
CAMERA_ID = '3b42b530-3fc1-486d-8e64-628cf5699011'

# Every authored group, including the difficulty-exclusive groups. Names
# identify validated inline object records; explicit group member order matters.
# Row 11 has threshold one and two members, but never runs for a solo cohort.
# The passive noncombat entries are rows 1/3, not the skipped alternates.
CROWD = ('CS_Level01_CrowdIntro','2c6d5115-9a95-490d-a6a1-185901b55b70')
FIRST = ('BugTrooperMelee_001','945fd869-2a78-4904-84e7-2718f29c6412')
SECOND = ('BugTrooperMelee_004','5076bb10-4905-4e12-b0cc-6fd377adb86b')
EXPECTED = (
    ('#Intro_Cutscene01_Wave_0', 7, 0.30000001192092896, 0, True,
     ('IntroCutscene','9588a93d-2285-4bf5-a67d-87b929ec9954')),
    ('#Camblock_Intro_Wave_10', 7, 0., 0, False, CROWD),
    ('#Camblock_Intro_Wave_3', 7, 0., 0, True,
     ('BugTrooperMelee_020','b5998f15-8924-426a-a2af-b9be0f5af36a')),
    ('#Camblock_Intro_Wave_9', 7, 0., 0, False,
     ('CS_Passive01_SpidermanTrouble','acd27a72-25a2-4035-ace3-20f0abfc81e4')),
    ('#Camblock_Intro_Wave_1', 1, 2.5, 0, False, FIRST),
    ('#Camblock_Intro_Wave_1', 6, 1.5, 0, False, FIRST),
    ('#Camblock_Intro_Wave_0', 1, 2.5, 0, False, SECOND),
    ('#Camblock_Intro_Wave_0', 6, 1.5, 0, False, SECOND),
    ('#Camblock_Intro_Wave_2', 7, 0., 0, False,
     ('BugTrooperMelee_013','0b7db37f-415f-49be-9cc9-63cb27232828')),
    ('#Camblock_Intro_Wave_4', 6, 0.5, 0, False,
     ('BugTrooperMelee_022','475ddcd1-13d6-4fbc-93b3-6c2e92378d95')),
    ('#Camblock_Intro_Wave_5', 6, 0., 0, False,
     ('BugTrooperMelee_024','d0d6cdf5-9e42-4329-8ac0-6beeb86df4e4')),
    ('#Camblock_Intro_Wave_6', 4, 0., 1, False,
     ('BugTrooperMelee_025','d1214ed1-1d24-4945-9cc3-37f6a057c827'),
     ('BugTrooperMelee_026','544875cd-711d-4541-bf76-2a87fc688b31')),
    ('#Camblock_Intro_Wave_7', 7, 0.5, 0, False,
     ('BugTrooperMelee_044','adc8c1bd-7d96-48be-99ec-b9c1a47aabcd')),
    ('#Camblock_Intro_Wave_8', 7, 0., 0, False,
     ('BugTrooperMelee_045','6fdf2864-26f2-4dba-ba87-884d559b1182')),
)


def row_data(scene, rows):
    if len(rows) != len(EXPECTED):
        raise ParseError('full profile no longer has 14 authored rows')
    order = []
    for ix, (r, expectation) in enumerate(zip(rows, EXPECTED)):
        group,mask,delay,threshold,active,*members = expectation
        if (r['index'],r['group'],r['tier_mask'],r['delay_s'],r['threshold'],r['start_active']) != (
                ix,group,mask,delay,threshold,active):
            raise ParseError(f'full profile row {ix}: unexpected authored gate')
        actual = group_members(scene, group)
        if actual != [ident for _,ident in members]:
            raise ParseError(f'full profile row {ix}: group identity/order changed')
        item_list = []
        for name,ident in members:
            tag = 'CutscenePlayerReadWriter' if ix in (0,1,3) else 'EnemyReadWriter'
            got, _, starts, _, _ = actor(scene,tag,name)
            if got != ident:
                raise ParseError(f'full profile member mismatch in row {ix}')
            item_list.append(dict(actor=name, actor_id=ident,
                                  kind='cutscene' if ix in (0,1,3) else 'enemy',
                                  raw_start_active=starts))
        one = item_list[0] if len(item_list)==1 else None
        order.append({**r, 'known_actor': one['actor'] if one else None,
                      'actor_id': one['actor_id'] if one else None,
                      'kind': 'blocking_intro' if ix==0 else 'passive_cutscene' if ix in (1,3) else 'combat',
                      'solo_eligible': bool(mask&1), 'members': item_list})
    if tuple(a['index'] for a in order if a['solo_eligible']) != SOLO:
        raise ParseError('full profile solo order changed')
    return order


def camera_data(scene, block):
    block_id,pos,starts,_,_=actor(scene,'CameraBlockTriggerReadWriter',BLOCK)
    camera_id,camera_pos, camera_starts,_,_=actor(scene,'BeatEmUpCameraReadWriter',CAMERA)
    if (block_id,pos,starts,block['position'],block['instance_zone'],block['delay_start_s'],
            block['trigger_mode'],block['manual'],block['never_unlock']) != (
            BLOCK_ID,(320,535,0),True,(320,535,0),[0,0,480,270],0.,2,False,False):
        raise ParseError('full profile Camblock_Intro ownership settings changed')
    if camera_id != CAMERA_ID or camera_pos != (0,0,0) or not camera_starts:
        raise ParseError('full profile initial camera object changed')
    return dict(scene_block=dict(name=BLOCK, id=block_id), scene_camera=dict(name=CAMERA, id=camera_id,
                kind=CAMERA, raw_start_active=camera_starts),
                block_starts_active=starts, trigger_mode_code=block['trigger_mode'],
                trigger_mode='IgnoreWaypoints', manual=block['manual'],
                never_unlock=block['never_unlock'], end_of_block_groups=[],
                requires_authority_for_progress=True, requires_active_scene_camera_type=CAMERA,
                requires_current_camera_owner_matches_block=True,
                final_row=13, final_blocker_threshold=0, final_timeout_enabled=False,
                done_requires_exhausted_eligible_rows=True,
                release_requires_authoritative_camera_observe_done=True,
                releasing_camera_clears_own_block_reference=True)


def member_fields(scene, row):
    m,=row['members']
    ident,xyz,starts,r,raw=actor(scene,'EnemyReadWriter',m['actor'])
    if ident!=m['actor_id'] or starts!=m['raw_start_active']:
        raise ParseError('full profile combat member changed')
    asset, face, hp, motions=actor_animation_fields(r,raw)
    r.flag()
    body=tuple(r.unpack('<i') for _ in range(4))
    offsets=tuple(r.unpack('<i') for _ in range(2))
    if body!=(-16,-8,32,16) or offsets!=(0,0):
        raise ParseError('full profile changed combat collision shape')
    return dict(row=row['index'],actor=m['actor'],actor_id=ident,origin=xyz,facing_right=face,
                raw_start_active=starts,animation_set=asset,max_hp_unscaled=hp,animations=motions,
                body=body,camera_bounds_offsets=offsets),raw


def actors_for_scene(scene, order, authored, decoded):
    wall = authored['wall_bug']
    continuation = authored['continuation']
    clips = continuation['clip_metadata']
    actors = {}
    for ix in COMBAT:
        k = str(ix)
        obj,raw = member_fields(scene, order[ix])
        if any(c not in clips for c in obj['animations'].values()):
            raise ParseError('missing shared Bug clip needed by full block')
        if ix == 2:
            if obj['origin']!=wall['origin'] or obj['facing_right']!=wall['facing_right']:
                raise ParseError('full profile wall spawn mismatch')
            sequence = dict(id=actor_spawn_id(raw),name='BugOnWall',actions=[
                dict(kind='PlayAnimation',clip=wall['pre_spawn_clip']),
                dict(kind='SpawnTrigger'),
                dict(kind='PlayAnimation',clip=wall['post_spawn_clip']),
                dict(kind='JumpToPosition',vertical_degrees=wall['elevation_degrees'],
                     horizontal_degrees=wall['horizontal_degrees'], speed=wall['jump_speed'],
                     end_at_peak=wall['end_at_peak']),
            ])
        elif ix in (4,6):
            saved = continuation['drop_bugs'][k]
            previous = saved['spawn_sequence']
            if (obj['origin'],obj['actor_id'],obj['animations']) != (
                    saved['origin'],saved['actor_id'],saved['animations']):
                raise ParseError('full profile drop spawn mismatch')
            sequence = {**previous, 'actions':[dict(kind=a) for a in previous['actions']]}
        else:
            late = decoded['rows'][k]
            if (obj['origin'],obj['actor_id'],obj['animations'],obj['max_hp_unscaled']) != (
                    late['origin'],late['actor_id'],late['animations'],late['hp_unscaled']):
                raise ParseError('full profile final spawn mismatch')
            sequence=late['spawn_sequence']
        obj['spawn_sequence']=sequence
        actors[k]=obj
    return actors


def attach_full_block(result, files, *, ko_corridor=False):
    authored = result['authored']
    block = authored['camera_block']
    scene = files[SCENE]
    final = recover_final_entries(files)
    rows = row_data(scene,block['rows'])
    camera = camera_data(scene,block)
    actors = actors_for_scene(scene,rows,authored,final)
    terrain=final['terrain_coverage']
    if ko_corridor:
        x0,_,minimum_rx,_=terrain['minimum_candidate_crop']
        terrain=validate_terrain(files[PLAYFIELD],x0,minimum_rx,pad_x=960-minimum_rx)
    x,y,rx,by=terrain['checked_padded_crop']
    size=terrain['tile_size']
    cols,grid_rows=terrain['padded_grid']
    if (x,y,rx,by,size,cols,grid_rows)!=(320,720,960 if ko_corridor else 848,
                                       816,8,80 if ko_corridor else 66,12):
        raise ParseError('full profile collision crop changed')
    packed={**terrain,'magic':'MVQ3' if ko_corridor else 'MVQ2','cols':cols,'rows':grid_rows,
            'encoded_size_bytes':16+cols*grid_rows,'packer_requires_full_block':not ko_corridor}
    if ko_corridor:
        packed['packer_requires_ko_corridor']=True
    block['rows']=rows
    authored['full_block']=dict(
        profile='new_york_story_solo_camblock_intro', solo_progression=list(SOLO), solo_mask=1,
        combat_rows=list(COMBAT), passive_rows=[1,3],
        excluded_solo_rows=[r['index'] for r in rows if not r['solo_eligible']],
        actors_by_row=actors, camera_gate=camera,
        terrain=packed,
    )
