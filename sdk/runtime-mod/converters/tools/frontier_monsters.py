"""Stage independent PC monster motion banks; never remap a PAC by its GU target ID."""
import json
import math
import os
import re
import struct
import subprocess
import sys

from .frontier_quest import emit, enemy_commands, read_archive

GENERATORS = {
    'em007_11-varusaburosu': 'varusaburosu-assets',
    'em057_11-howling-zinogre': 'howling-zinogre-assets',
    'em110-supremacy-doragyurosu': 'doragyurosu-assets',
    'em111-voljang': 'voljang-assets',
}


def build_bindings(exe, dat, gu, vita, profile, work, dest, files):
    """Keep each generated Rust file paired with the very same ARC and command table."""
    tag = json.loads(files['profile.json'])['actors']['body']['tag']
    work.mkdir(parents=True)
    arc = work/f'{tag}.arc'
    subprocess.run([exe, '--profile', profile, '--dat', dat, '--romfs', gu.parent, '--vita', vita, '--output', arc],
                   cwd=work, check=True, env={**os.environ, 'MHFZ_PYTHON': sys.executable})
    raw = read_archive(arc, 32)
    emit(dest, f'enemy/{tag}/main.emc', enemy_commands(raw, tag, files))
    emit(dest, f'arc/enemy/{tag}.arc', raw)
    emit(work, 'target/assets/bindings.rs', read_archive(arc.with_suffix('.bindings.rs'), 32))


def validate_lmt(lmt, clips, joints):
    if not clips and not lmt:
        return
    if not clips or len(lmt)<8:
        raise ValueError('missing monster LMT clips')
    magic, version, count = struct.unpack_from('<4sHH', lmt)
    if (magic, version) != (b'LMT\0', 67) or not 0 < count <= 200:
        raise ValueError('invalid monster LMT directory')
    offsets = struct.unpack_from(f'<{count}I', lmt, 8)
    if [i for i, offset in enumerate(offsets) if offset] != list(clips):
        raise ValueError('monster LMT clip mismatch')
    end = 8+4*count
    for slot, row in clips.items():
        pos = offsets[slot]
        tracks, n, frames, loop, *travel = struct.unpack_from('<IIIi3f', lmt, pos)
        events, = struct.unpack_from('<I', lmt, pos+52)
        if (pos < end or tracks != pos+64 or frames != row['frames'] or not 0 < frames <= 4096
                or loop != -1 or n > 3*joints+1 or not tracks+36*n <= events <= len(lmt)-320
                or not all(map(math.isfinite, travel))):
            raise ValueError('invalid monster LMT clip')
        row['end_translation'] = travel
        for i in range(n):
            kind, usage, _, bone, weight, size, at = struct.unpack_from('<4BfII', lmt, tracks+36*i)
            if (usage not in (0,1,2,4) or not (bone==255 if usage==4 else bone<joints) or weight != 1
                    or kind not in ((2,6) if usage==0 else (1,4))
                    or (kind<4 and (size or at)) or (kind>=4 and (size != 8*frames or not tracks+36*n <= at <= events-size))):
                raise ValueError('invalid monster LMT track')
        for i in range(4):
            runs, at = struct.unpack_from('<II', lmt, events+72*i+64)
            if runs!=1 or at!=events+288+8*i or struct.unpack_from('<II', lmt, at)!=(0,frames):
                raise ValueError('invalid monster LMT event duration')
        end = events+320
    if len(lmt) != (end+15)//16*16:
        raise ValueError('trailing monster LMT data')


def motion_fx(table, clips, bones):
    # Type 2: signed motion numbers, then a first-row directory, then 32-byte rows.
    _, count, n, _, first, end = struct.unpack_from('<4H2h', table)
    if end-first != count or len(table) != 12+4*count+32*n:
        raise ValueError('invalid monster FX range')
    rows = list(struct.iter_unpack('<3fh5H8s', table[12+4*count:]))
    seen = set()
    for motion, index in enumerate(struct.unpack_from(f'<{count}I', table, 12), first):
        if index == 0xffffffff:
            continue
        if index >= n or rows[index][3] != motion:
            raise ValueError('invalid monster FX index')
        while index<n and rows[index][3]==motion:
            x,y,z,_,frame,bone,selector,bank,flags,extra = rows[index]
            if bone not in bones or not all(map(math.isfinite, (x,y,z))):
                raise ValueError('unknown monster FX joint or offset')
            clip = motion-1000 if 1000 <= motion < 1200 else None
            status = ('special_motion' if clip is None else 'missing_clip' if clip not in clips else
                      'outside_clip' if frame >= clips[clip]['frames'] else 'in_range')
            yield dict(motion=motion, clip=clip, frame=frame, status=status, bone=bone, joint=bones[bone],
                       offset=[x,y,z], selector=selector, bank=bank, flags=flags, extra=extra.hex())
            seen.add(index)
            index += 1
    if len(seen)!=n:
        raise ValueError('unindexed monster FX row')


def motion_sound(data, source, clips, bones):
    # The em095_c extension selects alternate table zero. Do not confuse ID 95 with GU 110.
    def word(at):
        if not 0 <= at <= len(data)-4:
            raise ValueError('short monster sound directory')
        return struct.unpack_from('<I', data, at)[0]
    species = int(source[2:5])
    if source=='em095_c':
        directory = word(0x5c0)
        if not directory or word(directory) & 0xffff != species:
            raise ValueError('wrong alternate monster sound table')
        table = word(directory+4)
    else:
        directory = word(0x8fc)
        table = word(directory+4*species) if directory else 0
    if not table:
        return
    budget = 65536
    for slot, clip in clips.items():
        at = table + slot*8
        start, count = word(at), word(at+4)
        budget -= count
        if not count:
            continue
        if not start or budget < 0 or start+count*16 > len(data):
            raise ValueError('invalid monster sound rows')
        for frame,cue,bone,channel,guard,param,extra,reserved in struct.iter_unpack('<HHBB6shBB', data[start:start+16*count]):
            if extra>1 or reserved:
                raise ValueError('invalid monster sound bank')
            status = ('inactive' if channel not in clip['active'] else 'outside_clip' if frame>=clip['frames'] else
                      'conditional' if any(guard) else 'in_range')
            yield dict(clip=slot, frame=frame, cue=cue, channel=channel, bone=bone, joint=bones.get(bone),
                       condition=guard.hex(), parameter=param, extra=bool(extra), status=status)


def unpack(raw, source, parameters=None):
    header, sep, raw = raw.partition(b'\n')
    if not sep:
        raise ValueError('missing monster metadata')
    meta = json.loads(header)
    bones = {j['id']:i for i,j in enumerate(meta['joints'])}
    clips = {c['clip']:c for c in meta['clips']}
    if (not 0 < len(bones) <= 255 or len(bones)!=len(meta['joints']) or len(clips)!=len(meta['clips'])
            or not meta['roots'] or any(not 0<=r<len(bones) for r in meta['roots'])):
        raise ValueError('invalid monster skeleton or duplicate clip')
    for row in clips.values():
        active, idle = set(row['active']), set(row['idle'])
        if (not active or active & idle or not active | idle <= set(range(8))
                or not set(row['secondary']) <= active):
            raise ValueError('invalid monster motion channels')
    fx = meta['effects'] = []
    for table, size in enumerate(meta.pop('tables')):
        if not 12 <= size <= len(raw):
            raise ValueError('short monster FX table')
        fx.extend(dict(e, table=table) for e in motion_fx(raw[:size], clips, bones))
        raw = raw[size:]
    validate_lmt(raw, clips, len(bones))
    if parameters is not None:
        meta['sound'] = list(motion_sound(parameters, source, clips, bones))
    return meta, raw


def write_json(dest, name, obj):
    emit(dest, name, json.dumps(obj, allow_nan=False, separators=(',', ':')).encode())


def build_monsters(exe, dat, dest):
    # Keep the exact species and variant. Prefer the ordinary bank, then its HD counterpart.
    candidates, opaque, blocked = {}, [], set()
    for root in (dat/'emmodel', dat/'emmodel-hd'):
        if root.is_symlink() or root.resolve()!=root:
            raise ValueError('invalid monster input directory')
        for path in sorted(root.glob('*.pac')):
            if not re.fullmatch(r'em[0-9]{3}(?:_[a-z0-9]+)*(?:-hd)?\.pac', path.name):
                continue
            source = path.stem.removesuffix('-hd')
            if read_archive(path, 64, header=True)==b'ecd\x1a':
                opaque.append(path.relative_to(dat).as_posix())
                blocked.add(source)
            else:
                candidates.setdefault(source, path)
    if not candidates and not opaque:
        raise ValueError('missing Frontier monster PACs')
    tables = {}
    for name in ['mhfdat.bin', 'mhfemd.bin', 'mhfsdt.bin']:
        path = dat/name
        if not path.exists() and not path.is_symlink():
            tables[name] = 'missing'
        else:
            header = read_archive(path, 64, header=True)
            tables[name] = 'ecd' if header==b'ecd\x1a' else 'plain' if header==b'mhf\x1a' else 'unknown'
    parameters = read_archive(dat/'mhfdat.bin', 64) if tables['mhfdat.bin']=='plain' else None
    if tables['mhfdat.bin']=='unknown' or parameters is not None and len(parameters)<0x900:
        raise ValueError('expected plain mhfdat.bin')
    banks = {}
    for source, path in sorted(candidates.items()):
        meta, lmt = unpack(subprocess.check_output([exe, path]), source, parameters)
        meta['source'] = source
        folder = dest/source
        if lmt:
            emit(folder, 'fz_pose.lmt', lmt)
        loose = meta.pop('unbound')
        if loose:
            write_json(folder, 'unbound.json', loose)
        write_json(folder, 'timing.json', meta)
        banks[source] = dict(path=path.relative_to(dat).as_posix(), joints=len(meta['joints']), clips=len(meta['clips']),
                             frames=sum(c['frames'] for c in meta['clips']), effects=len(meta['effects']),
                             unbound=len(loose), keyed_unbound=sum(bool(u['axes']) for u in loose))
    write_json(dest, 'index.json', dict(banks=banks, opaque=opaque, tables=tables))
    return banks, blocked - banks.keys()
