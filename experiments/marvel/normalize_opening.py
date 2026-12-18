"""Extract private scalar config for the opening fight; no renderable assets."""
import argparse
import json
import math
import os
from pathlib import Path
import re
import struct
import sys

from inspect_new_york_intro import (read_cutscene, scene_position, position, INTRO,
    CROWD, TROUBLE, EMPTY, P)
from recover_combat import Reader, ParseError, markers, get_many, read_anim, read_attack, first_attack
from replay_ground_walk import SPIDER, CAP, SCENE, walk_fields
from replay_new_york import camera_blocks

SEQUENCES = b'/SpawnSequences/SpawnSequences.zpbn'
ATTACKS = b'/Attacks/Attacks.zpbn'
SETTINGS = b'/Global/GameSettings.zpbn'
PLAYFIELD = b'/Level/Playfield/Level01/Level01.zpbn'
BUG_TEMPLATE = b'/Actor2d/Enemy/BugTrooperMelee.zpbn'
BUG_ANIM = b'/Animations/Enemies/Bug/BugRank01.zpbn'
PBN_GUID = rb'[0-9a-f]{8}(?:-[0-9a-f]{4}){3}-[0-9a-f]{12}'
RECORD_LAYOUT = (
    (3, '#Camblock_Intro_Wave_9', 7, 0.0, 'CS_Passive01_SpidermanTrouble', 'acd27a72-25a2-4035-ace3-20f0abfc81e4'),
    (4, '#Camblock_Intro_Wave_1', 1, 2.5, 'BugTrooperMelee_001', '945fd869-2a78-4904-84e7-2718f29c6412'),
    (5, '#Camblock_Intro_Wave_1', 6, 1.5, 'BugTrooperMelee_001', '945fd869-2a78-4904-84e7-2718f29c6412'),
    (6, '#Camblock_Intro_Wave_0', 1, 2.5, 'BugTrooperMelee_004', '5076bb10-4905-4e12-b0cc-6fd377adb86b'),
)


def single(records, description):
    if len(records) != 1:
        raise ParseError(f'expected one {description}, got {len(records)}')
    return records[0]


def actor(scene, reader_kind, target):
    records = []
    for tag in markers(scene, reader_kind):
        p = tag.end()
        end = p + struct.unpack_from('<I', scene, p)[0]
        if not p + 4 <= end <= len(scene):
            raise ParseError('invalid bounded scene record')
        raw = scene[p + 4:end]
        r = Reader(raw)
        r.str()
        if r.u32():
            continue
        key, name = r.str(), r.str()
        if name != target:
            continue
        xyz = position(r)
        r.expect(P + 'RenderPriorityIDReadWriter')
        r.str()
        records.append((key, xyz, r.flag(), r, raw))
    return single(records, target)


def group_members(scene, name):
    # Locate exact length-prefixed names in Scene2d's serialized group array.
    # Scene2dReadWriter: difficulty, count, length-prefixed member GUIDs,
    # length-prefixed group name, type. Use the validated count to rule out
    # other references (wave group IDs, etc.).
    encoded = name.encode()
    prefix = bytes([len(encoded)]) + encoded
    groups = []
    hud = scene.rindex(b'\x16Paris.Game.HUD.MainHUD')
    for m in re.finditer(re.escape(prefix), scene[:hud]):
        i = m.start()
        j = i
        while j >= 37 and re.fullmatch(rb'\$' + PBN_GUID, scene[j-37:j]):
            j -= 37
        if j < 8:
            continue
        mask, count = struct.unpack_from('<II', scene, j - 8)
        typ = struct.unpack_from('<I', scene, m.end())[0]
        if mask > 7 or typ != 1 or not count or count != (i-j)//37:
            continue
        ids = [scene[k+1:k+37].decode() for k in range(j, i, 37)]
        groups.append(ids)
    return single(groups, f'serialized group {name}')


def find_hp_field(raw):
    # CharacterReadWriter: typed KO animation, typed Land, signed MaxHP,
    # typed ParrySound; actor state/scaling is not inferred from an isolated HP number.
    hits = []
    for m in markers(raw, 'AnimationIDReadWriter'):
        r = Reader(raw[m.end():])
        try:
            ko = r.str()
            r.expect(P + 'AnimationIDReadWriter')
            land = r.str()
            hp = r.unpack('<i')
            r.expect(P + 'SoundIDReadWriter')
            r.str()
            if land.lower() == 'land' and 0 < hp < 100000:
                hits.append((hp, ko, land))
        except (ValueError, struct.error):
            continue
    return single(hits, 'KO/Land/MaxHP record')


def before_first(buf, tag, offset, fmt):
    m = next(markers(buf, tag), None)
    if m is None or m.start() < offset:
        raise ParseError(f'missing setting anchor {tag}')
    return struct.unpack_from(fmt, buf, m.start() - offset)


def global_fields(buf):
    gravity, cap, rank_count = before_first(buf, 'HeroRankReadWriter', 12, '<ffi')
    peak, kd_count = before_first(buf, 'KnockdownTypeReadWriter', 8, '<fi')
    hp, push_x, push_z, sprint_jump, team_count = before_first(buf, 'TeamRankReadWriter', 20, '<ifffi')
    if not (gravity > 0 and cap < 0 and peak >= 0 and 0 < hp < 10000 and
            all(math.isfinite(v) for v in (gravity, cap, peak, push_x, push_z, sprint_jump)) and
            all(0 < n < 1024 for n in (rank_count, kd_count, team_count))):
        raise ParseError('invalid leading GameSettings record values')
    return {'gravity_acceleration_setting': gravity, 'gravity_max_speed_setting': cap, 'jump_peak_speed': peak,
            'starting_hero_hp': hp}


def actor_spawn_id(raw):
    ids = []
    for m in markers(raw, 'SpawnSequenceIDForListReadWriter'):
        r = Reader(raw[m.end():])
        r.expect(P + 'SpawnSequenceIDReadWriter')
        gid = r.str()
        if not re.fullmatch(PBN_GUID, gid.encode()):
            raise ParseError('bad spawn ID')
        ids.append(gid)
    return single(ids, 'inline Bug spawn sequence reference')


def sequence_candidates(sequences, uid, expected_count):
    hits = []
    for m in re.finditer(rb'\$' + re.escape(uid.encode()), sequences):
        start = sequences.rfind(b'ParisSerializer.SpawnSequenceReadWriter', 0, m.start())
        if start < 0:
            continue
        r = Reader(sequences[start - 1:])
        r.expect(P + 'SpawnSequenceReadWriter')
        if r.u32() != expected_count:
            continue
        hits.append(r)
    return hits


def wall_sequence(raw, sequences):
    uid = actor_spawn_id(raw)
    hits = []
    for r in sequence_candidates(sequences, uid, 4):
        r.expect(P + 'PlayAnimationSpawnActionReadWriter')
        pre = r.str()
        r.expect(P + 'SpawnTriggerActionReadWriter')
        r.expect(P + 'PlayAnimationSpawnActionReadWriter')
        post = r.str()
        r.expect(P + 'JumpToPositionSpawnActionReadWriter')
        elevation, horizontal = (r.unpack('<f') for _ in range(2))
        end_at_peak, speed = r.flag(), r.unpack('<f')
        if r.str() != uid or r.str() != 'BugOnWall':
            raise ParseError('wall sequence identity mismatch')
        hits.append(dict(pre_spawn_clip=pre, post_spawn_clip=post, horizontal_degrees=horizontal,
                         elevation_degrees=elevation, jump_speed=speed, end_at_peak=end_at_peak))
    return single(hits, 'typed BugOnWall action sequence')


def drop_sequence(raw, sequences):
    uid = actor_spawn_id(raw)
    if uid != '1369f4ec-d202-43fc-a479-30e48d7fcf12':
        raise ParseError('unexpected drop actor sequence identity')
    r = single(sequence_candidates(sequences, uid, 2), 'typed Dropin_NoWait action sequence')
    r.expect(P + 'SpawnTriggerActionReadWriter')
    r.expect(P + 'FallFromDropPositionSpawnActionReadWriter')
    r.expect(uid)
    r.expect('Dropin_NoWait')
    return dict(id=uid, name='Dropin_NoWait', actions=['SpawnTrigger', 'FallFromDropPosition'],
                custom_launch_parameters=[], has_physics_override_action=False)


def actor_animation_fields(r, raw):
    # Actor2d fields from the post-priority/base header reader, then the
    # CharacterReadWriter typed Idle/JumpAntic/Apex/Down/bools/Up/KO-arc run.
    r.take(4)
    anim_set = r.str()
    r.take(20)
    r.flag()
    face = r.flag()
    hp, ko, land = find_hp_field(raw)
    hits = []
    for m in markers(raw, 'AnimationIDReadWriter'):
        a = Reader(raw[m.end():])
        try:
            if a.str() != 'Idle':
                continue
            names = []
            for i in range(7):
                if i == 3:
                    for _ in range(3):
                        a.flag()
                a.expect(P + 'AnimationIDReadWriter')
                names.append(a.str())
            hits.append(names)
        except (ValueError, struct.error):
            continue
    antic, apex, fall, up, kd, bounce, kd_fall = single(hits, 'inline Bug animation IDs')
    if (antic, apex, fall, up, kd, bounce, kd_fall, land, ko) != (
            '', 'Jumpapex', 'Fall', 'Jump', 'Kd', 'Downbounce', 'Kdfall', 'Land', 'Down'):
        raise ParseError('unexpected inline Bug animation ID')
    return anim_set, face, hp, dict(idle='Idle', fall=fall, land=land, jump_up=up, jump_apex=apex,
                                    ko=ko, kd=kd, kd_bounce=bounce, kd_fall=kd_fall)


def read_cutscene_player(r, position, starts):
    block_wave, send_lock = r.flag(), r.flag()
    data_path = r.str()
    fade_music, hide_bodies, host_send_end, boss_intro, pause_ko, overlay, takeover = [r.flag() for _ in range(7)]
    return dict(block_wave_completion=block_wave, send_cutscene_lock=send_lock,
                takeover_camera=takeover, host_send_end=host_send_end, overlay=overlay,
                hide_bodies=hide_bodies, fade_music_on_start=fade_music, boss_intro=boss_intro,
                pause_player_ko=pause_ko, position=position, raw_start_active=starts, data_path=data_path)


def trouble_dialogue(buf, row, flags):
    casts, chapters, ready = read_cutscene(buf)
    if casts or not ready:
        raise ParseError('unexpected casts/readiness in passive dialogue')
    chapter, commands = single(chapters, 'passive dialogue chapter')
    sound_cues = ['VO/Players/Spiderman/Nar/01_DontNeedSpiderSense', 'VO/Players/Nova/Nar/01_WatchOut']
    expected = [('PlaySFXCutsceneAction', EMPTY, False, {'sound': sound_cues[0]}),
                ('WaitCutsceneAction', EMPTY, True, {'seconds': 3.0}),
                ('PlaySFXCutsceneAction', EMPTY, False, {'sound': sound_cues[1]})]
    if chapter != 'Dialogue' or commands != expected:
        raise ParseError('unexpected passive dialogue command sequence')
    if (flags['data_path'] != r'Cutscenes\Level01\Level01_SpidermanTrouble' or
            flags['position'] != (480,568,0) or not flags['raw_start_active'] or
            not flags['host_send_end'] or any(flags[k] for k in (
                'block_wave_completion', 'send_cutscene_lock', 'takeover_camera', 'overlay',
                'hide_bodies', 'fade_music_on_start', 'boss_intro', 'pause_player_ko'))):
        raise ParseError('unexpected passive dialogue controller flags')
    return dict(actor=row['known_actor'], actor_id=row['actor_id'], row=row['index'],
                position=flags['position'], wait_until_players_ready=ready,
                wait_s=commands[1][3]['seconds'], sound_cues=sound_cues, flags=flags,
                actions=[{'kind': kind, 'blocking_to_cutscene': blocking, **params}
                         for kind, _, blocking, params in commands])


def clip_metadata(buf, names):
    data, _ = read_anim(buf)
    output = {}
    for name in sorted(set(names)):
        clip = data[name]
        times = [frame['duration_s'] for frame in clip['frames']]
        if not 1 <= len(times) <= 64 or any(not 0 < dt <= 4 or not math.isfinite(dt) for dt in times):
            raise ParseError(f'invalid continuation clip duration: {name}')
        output[name] = dict(frame_duration_s=times, cycle_on_last_frame=clip['cycle_on_last_frame'])
    land = output['Land']
    if not land['cycle_on_last_frame'] or len(land['frame_duration_s']) != 3 or any(
            abs(x-y) > 1e-7 for x,y in zip(land['frame_duration_s'], (.05, .08, .05))):
        raise ParseError('unexpected authored Land clip')
    return output


def bug_timers(raw):
    hits = []
    for m in markers(raw, 'AnimationIDReadWriter'):
        if m.start() < 64:
            continue
        r = Reader(raw[m.end():])
        try:
            if r.str() != 'Block':
                continue
            r.expect(P + 'AnimationIDReadWriter')
            if r.str() != '':
                continue
            fields = struct.unpack_from('<16f', raw, m.start() - 64)
            if all(math.isfinite(x) for x in fields) and 0 <= fields[14] <= fields[15]:
                hits.append(fields)
        except (ValueError, struct.error):
            continue
    a = single(hits, 'Attack clocks before typed Block animations')
    return dict(initial_cooldown_easy_normal_hard_s=a[7:10], cooldown_easy_normal_hard_s=a[4:7],
                quick_ranged_easy_normal_hard_s=a[10:13], selection_delay_range_s=a[14:16])


def bounded_attack(table, source):
    a = read_attack(table, first_attack(source))
    return dict(name=a['name'], damage=a['base_damage'], player_damage_override=a['player_damage_override'],
                damage_type=a['damage_type'], depth=a['depth'], motion=a['normal']['start'],
                reaction=a['reaction'], projectile_steps=a['projectile_steps'],
                multihit_count=a['multihit_count'])


def recover(archive, *, full_block=False, ko_corridor=False):
    if ko_corridor and not full_block:
        raise ParseError('KO corridor requires the full-block scene profile')
    paths = (SCENE, INTRO, CROWD, TROUBLE, SPIDER, CAP, BUG_TEMPLATE, SEQUENCES, ATTACKS, SETTINGS, BUG_ANIM)
    if full_block:
        paths += (PLAYFIELD,)
    return recover_entries(get_many(archive, paths), full_block=full_block, ko_corridor=ko_corridor)


def recover_entries(files, *, full_block=False, ko_corridor=False):
    if ko_corridor and not full_block:
        raise ParseError('KO corridor requires the full-block scene profile')
    scene = files[SCENE]
    cs, chapters, ready = read_cutscene(files[INTRO])
    player = single([key for key, (name, _, slot) in cs.items() if name == 'Player0' and slot == 0], 'solo player cast')
    commands = [(c, i, kind, who, blocking, v) for c, (_, actions) in enumerate(chapters)
                for i, (kind, who, blocking, v) in enumerate(actions)]
    spawn = single([e for e in commands if e[2] == 'SpawnPlayerCutsceneAction' and e[3] == player], 'solo spawn')
    player_ease = single([e for e in commands if e[2] == 'EasingTranslationAction' and e[3] == player], 'solo intro ease')
    camera_snap = single([e for e in commands if e[2] == 'TeleportCutsceneAction'
                          and cs.get(e[3], (None,))[0] == 'BeatEmUpCamera'], 'camera intro snap')
    camera_ease = single([e for e in commands if e[2] == 'EasingTranslationAction'
                          and cs.get(e[3], (None,))[0] == 'BeatEmUpCamera'], 'camera intro ease')
    actions = []
    for c, i, kind, who, blocking, val in commands:
        if kind not in ('WaitCutsceneAction', 'EasingTranslationAction', 'FollowPathAction',
                        'SpawnPlayerCutsceneAction', 'TeleportCutsceneAction'):
            continue
        record = dict(chapter=c, action=i, action_type=kind, actor=cs[who][0] if who in cs else None, blocking=blocking)
        record.update({k:v for k,v in val.items() if k in ('seconds','ease_direction','ease_kind','fallback')})
        if 'target' in val and val['target'] in cs:
            record['target_cast'] = cs[val['target']][0]
            if (record['actor'] == 'Player0' and kind in ('SpawnPlayerCutsceneAction', 'EasingTranslationAction')
                    or record['actor'] == 'BeatEmUpCamera' and kind in ('TeleportCutsceneAction', 'EasingTranslationAction')):
                record['target_scene_xyz'] = scene_position(scene, cs[val['target']][2])
        actions.append(record)
    spawn_xyz = scene_position(scene, cs[spawn[-1]['target']][2])
    destination = scene_position(scene, cs[player_ease[-1]['target']][2])
    camera_intro_start = scene_position(scene, cs[camera_snap[-1]['target']][2])
    camera_intro_end = scene_position(scene, cs[camera_ease[-1]['target']][2])

    _, bug_pos, bug_raw_start, bug_r, bug_data = actor(scene, 'EnemyReadWriter', 'BugTrooperMelee_020')
    _, cam_xyz, block_starts, camera_r, _ = actor(scene, 'CameraBlockTriggerReadWriter', 'Camblock_Intro')
    camera_r.str()
    delay_start = camera_r.unpack('<f')
    if camera_r.u32() != 0:
        raise ParseError('opening camera now has end-of-block groups')
    camera_r.flag()
    local_zone = [camera_r.unpack('<i') for _ in range(4)]
    manual = camera_r.flag()
    camera_r.take(12)
    never_unlock = camera_r.flag()
    trigger_mode = camera_r.u32()
    camera_r.take(12)
    rows = dict(camera_blocks(scene))['Camblock_Intro']
    if camera_r.u32() != len(rows) or len(rows) < 7:
        raise ParseError('opening wave count mismatch')
    group_actor = {}
    known = (('CutscenePlayerReadWriter','IntroCutscene'), ('CutscenePlayerReadWriter','CS_Level01_CrowdIntro'),
             ('EnemyReadWriter','BugTrooperMelee_020'), ('CutscenePlayerReadWriter','CS_Passive01_SpidermanTrouble'),
             ('EnemyReadWriter','BugTrooperMelee_001'), ('EnemyReadWriter','BugTrooperMelee_004'))
    group_ids = []
    for kind, name in known:
        guid, _, _, _, _ = actor(scene, kind, name)
        group_actor[guid] = name
    if len(group_actor) != len(known):
        raise ParseError('duplicate authored opening member identity')
    for i in range(7):
        group_ids.append(single(group_members(scene, rows[i].group), f'row {i} member'))
    row_actor = [group_actor[g] for g in group_ids]
    if row_actor != [n for _,n in known[:5]] + [known[4][1], known[5][1]]:
        raise ParseError('authored wave actor mapping changed')
    row_records = [dict(index=i, tier_mask=r.mask, delay_s=r.delay, threshold=r.threshold,
                        start_active=r.start_active, group=r.group,
                        known_actor=row_actor[i] if i < len(row_actor) else None,
                        actor_id=group_ids[i] if i < len(group_ids) else None)
                   for i,r in enumerate(rows)]
    for i, group, mask, seconds, name, ident in RECORD_LAYOUT:
        if row_records[i] != dict(index=i, tier_mask=mask, delay_s=seconds, threshold=0,
                                  start_active=False, group=group, known_actor=name, actor_id=ident):
            raise ParseError(f'unexpected tier, identity or delay for opening row {i}')
    # Validate the nonblocking/Takeover bits of the three bound cutscene players.
    cutscenes = {}
    for kind, name in known:
        if kind != 'CutscenePlayerReadWriter':
            continue
        _, xyz, starts, r, _ = actor(scene, kind, name)
        cutscenes[name] = read_cutscene_player(r, xyz, starts)
    anim_set, face, hp, wall_anim = actor_animation_fields(bug_r, bug_data)
    globals_ = global_fields(files[SETTINGS])
    wall = wall_sequence(bug_data, files[SEQUENCES])
    wall.update(origin=bug_pos, raw_start_active=bug_raw_start, facing_right=face,
                actor='BugTrooperMelee_020', animation_set=anim_set, land_clip=wall_anim['land'],
                ko_clip=wall_anim['ko'], animations=wall_anim)
    wall.update({k:globals_[k] for k in ('gravity_acceleration_setting', 'gravity_max_speed_setting','jump_peak_speed')})
    waits = [e[-1]['seconds'] for e in commands if e[2] == 'WaitCutsceneAction' and e[4]]
    if len(waits) != 6 or spawn_xyz != (272,744,0) or destination != (480,744,0):
        raise ParseError('unexpected solo intro geometry or waits')
    if not (rows[0].start_active and abs(rows[0].delay - 0.3) < 1e-6 and
            rows[2].start_active and rows[2].delay == 0 and rows[2].threshold == 0 and
            rows[2].mask == 7 and wall['pre_spawn_clip'] == 'Spawnwall' and not wall['end_at_peak']):
        raise ParseError('unexpected opening or wall gate fields')
    combat = {
        'hero_starting_hp': globals_['starting_hero_hp'],
        'bug_max_hp_unscaled': hp,
        'bug_attack_clocks': bug_timers(bug_data),
        'bug_template_representative_light': bounded_attack(files[ATTACKS], files[BUG_TEMPLATE]),
        'heroes': {n: {'walk': walk_fields(files[k]), 'light': bounded_attack(files[ATTACKS],files[k])}
                   for n,k in (('Spider-Man',SPIDER),('Captain America',CAP))}
    }
    dialogue = trouble_dialogue(files[TROUBLE], row_records[3], cutscenes[row_actor[3]])
    drops = {}
    required_clips = {wall['pre_spawn_clip'], wall['post_spawn_clip'],
                      combat['bug_template_representative_light']['motion']}
    for i, expected_pos, expected_facing in ((4, (624,744,0), False), (6, (416,744,0), True)):
        name = row_actor[i]
        ident, xyz, raw_active, r, raw = actor(scene, 'EnemyReadWriter', name)
        asset, facing, max_hp, anim = actor_animation_fields(r, raw)
        if (xyz != expected_pos or facing != expected_facing or not raw_active or
                max_hp != hp or asset != anim_set or anim != wall_anim or ident != group_ids[i]):
            raise ParseError(f'unexpected inline Bug pose/settings in continuation row {i}')
        drops[str(i)] = dict(actor=name, actor_id=ident, row=i, origin=xyz, facing_right=facing,
                             raw_start_active=raw_active, animation_set=asset,
                             max_hp_unscaled=max_hp, animations=anim,
                             spawn_sequence=drop_sequence(raw, files[SEQUENCES]))
        required_clips.update(anim.values())
    continuation = dict(passive_dialogue=dialogue, drop_bugs=drops,
                        clip_metadata=clip_metadata(files[BUG_ANIM], required_clips),
                        engine_contract=dict(drop_height_mode='absolute_logical_height_plus_offset',
                                             drop_height_offset=20, preserve_authored_xy=True,
                                             save_world_fall_target_before_launch=True))
    result = dict(schema='marvel-opening-private-scalars/v1',
                authored=dict(intro=dict(wait_until_players_ready=ready,
                                         player_spawn=spawn_xyz, player_intro_destination=destination,
                                         blocking_wait_seconds=waits,
                                         camera_start=camera_intro_start, camera_end=camera_intro_end,
                                         camera_intro_seconds=camera_ease[-1]['seconds'],
                                         player_intro_seconds=player_ease[-1]['seconds'],
                                         actions=actions),
                              camera_block=dict(position=cam_xyz, instance_zone=local_zone,
                                                starts_active=block_starts, delay_start_s=delay_start,
                                                manual=manual, never_unlock=never_unlock,
                                                trigger_mode=trigger_mode, cutscene_players=cutscenes,
                                                rows=row_records),
                              wall_bug=wall, combat=combat, continuation=continuation),
                observations_required=['runtime timeline must not be inferred from summed waits',
                  'first tick of cutscene relinquish and player control, relative to camera ownership and wave',
                  'world collision-sampled landing XYZ, contact frame, Land completion',
                  'gravity fields are the raw retail displacement parameters, not a native signed Euler acceleration',
                  'runtime RNG stream/target/slot/candidate attack and actual launch',
                  'actual late audio readiness and row-3/row-4 overlap timing',
                  'logical game resolution, body samples and enemy contact are not stored as authored drop parameters',
                  'starting hero HP assumes fresh progression; saved or custom settings are not a fixture fact'])
    if full_block:
        from normalize_opening_full_block import attach_full_block
        attach_full_block(result, files, ko_corridor=ko_corridor)
    return result


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('archive', type=Path)
    p.add_argument('output', type=Path)
    p.add_argument('--full-block', action='store_true',
                   help='validate MVQ2 coverage and include all Camblock_Intro solo records')
    p.add_argument('--ko-corridor', action='store_true',
                   help='with --full-block, explicitly validate MVQ3 KO coverage')
    a = p.parse_args()
    try:
        output = a.output.absolute()
        target = output.parent.resolve(strict=True)
        if any((q / '.git').is_file() or (q / '.git' / 'HEAD').is_file()
               for q in (target, *target.parents)):
            raise ValueError('output must stay outside Git worktrees')
        result = recover(a.archive, full_block=a.full_block, ko_corridor=a.ko_corridor)
        blob = json.dumps(result, indent=2, sort_keys=True, allow_nan=False).encode() + b'\n'
        fd = os.open(target / output.name, os.O_WRONLY | os.O_CREAT | os.O_EXCL, 0o600)
        with os.fdopen(fd, 'wb') as f:
            f.write(blob)
        print('Verified private opening scalar configuration.')
    except (OSError, ValueError, EOFError, KeyError, IndexError, struct.error) as e:
        print(f'FAIL: {e}', file=sys.stderr)
        return 1
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
