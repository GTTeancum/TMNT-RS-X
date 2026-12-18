"""Checks both private config profiles using one owned archive read."""
import argparse
import json
from pathlib import Path
import struct

from normalize_opening import (
    ATTACKS, BUG_ANIM, BUG_TEMPLATE, CAP, CROWD, INTRO, P, PLAYFIELD, SCENE,
    SEQUENCES, SETTINGS, SPIDER, TROUBLE, Reader, actor, get_many, recover_entries,
)
from normalize_opening_full_block import BLOCK, CAMERA, CAMERA_ID


def lp(s):
    s=s.encode()
    assert len(s)<128
    return bytes([len(s)])+s


def change_unique(data, old, new):
    assert len(old)==len(new) and data.count(old)==1
    return data.replace(old,new,1)


def encode(data):
    return json.dumps(data,indent=2,sort_keys=True,allow_nan=False).encode()+b'\n'


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('archive',type=Path)
    p.add_argument('legacy_fixture',type=Path)
    p.add_argument('full_fixture',type=Path)
    a=p.parse_args()
    files=get_many(a.archive,(SCENE, INTRO, CROWD, TROUBLE, SPIDER, CAP, BUG_TEMPLATE,
                              SEQUENCES, ATTACKS, SETTINGS, BUG_ANIM, PLAYFIELD))
    before={k:v for k,v in files.items() if k!=PLAYFIELD}
    original=recover_entries(before)
    assert encode(original)==a.legacy_fixture.read_bytes()
    actual=recover_entries(files,full_block=True)
    assert encode(actual)==a.full_fixture.read_bytes()
    b=actual['authored']
    c=b['full_block']
    rows=b['camera_block']['rows']
    assert all(b[key]==original['authored'][key] for key in ('intro','wall_bug','combat','continuation'))
    assert len(rows)==14 and c['solo_progression']==[0,1,2,3,4,6,8,12,13]
    assert c['excluded_solo_rows']==[5,7,9,10,11]
    assert [x['actor'] for x in rows[11]['members']]==['BugTrooperMelee_025','BugTrooperMelee_026']
    assert rows[7]['members']==rows[6]['members'] and rows[11]['threshold']==1
    assert c['passive_rows']==[1,3] and rows[3]['kind']=='passive_cutscene'
    assert list(c['actors_by_row'])==[str(i) for i in (2,4,6,8,12,13)]
    assert len({x['actor_id'] for x in c['actors_by_row'].values()})==6
    assert [x['kind'] for x in c['actors_by_row']['8']['spawn_sequence']['actions']]==[
        'SpawnTrigger','FallFromDropPosition','JumpToPosition']
    assert c['actors_by_row']['13']['spawn_sequence']['actions'][1]['vertical_degrees']==0
    assert c['camera_gate']['scene_camera']['id']!=c['camera_gate']['scene_block']['id']
    assert c['camera_gate']['never_unlock'] is False
    assert c['camera_gate']['final_timeout_enabled'] is False
    assert c['terrain']['magic']=='MVQ2' and c['terrain']['encoded_size_bytes']==808
    print('PASS: byte-identical legacy/owned full decode; all 14 rows and six distinct solo actors')

    def reject(label,key,mutate,why):
        broken={**files,key:mutate(files[key])}
        try:
            recover_entries(broken,full_block=True)
        except (ValueError,KeyError,struct.error) as e:
            assert why in str(e),(label,e)
            print('PASS rejects',label)
        else:
            raise AssertionError('accepted bad full config: '+label)

    def swapped_row11(data):
        a,b=(lp(m['actor_id']) for m in rows[11]['members'])
        g=lp(rows[11]['group'])+struct.pack('<I',1)
        return change_unique(data,a+b+g,b+a+g)
    reject('reordered alternate group',SCENE,swapped_row11,'group identity/order changed')
    def changed_never_unlock(data):
        _,_,_,r,raw=actor(data,'CameraBlockTriggerReadWriter',BLOCK)
        r.str();r.take(4);assert r.u32()==0;r.flag();r.take(16);r.flag();r.take(12)
        offset=r.pos
        assert raw[offset]==0
        return change_unique(data,raw,raw[:offset]+b'\1'+raw[offset+1:])
    reject('changed NeverUnlock flag',SCENE,changed_never_unlock,'ownership settings changed')
    def changed_camera_identity(data):
        _,_,_,_,raw=actor(data,'BeatEmUpCameraReadWriter',CAMERA)
        old=CAMERA_ID.encode()
        changed=old[:-1]+b'2'
        return change_unique(data,raw,change_unique(raw,old,changed))
    reject('changed camera object',SCENE,changed_camera_identity,'initial camera object changed')
    def missing_floor(data):
        r=Reader(data);r.str();r.take(8);r.str();r.str();r.take(9);r.str();r.str();r.take(9);r.str()
        w=r.unpack('<h');r.take(3)
        off=r.pos+2*((792//8)*w+840//8)
        assert data[off:off+2]==b'\4\0'
        return data[:off]+b'\0'+data[off+1:]
    reject('missing MVQ2 floor',PLAYFIELD,missing_floor,'nonflat')
    try:
        recover_entries(before,full_block=True)
    except KeyError as e:
        assert e.args==(PLAYFIELD,)
        print('PASS rejects full mode without owner collision file')
    else:
        raise AssertionError('full mode ignored required authored collision')


if __name__=='__main__':
    main()
