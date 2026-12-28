"""Validate offline Frontier effect sets before publishing converter output."""
import json
import math
from pathlib import Path
import struct
import subprocess
import tempfile

from .frontier_quest import has_parameters, members, read_archive
from .frontier_timing import resolve_clocks, table_clocks, triggers, unused_handoffs

TEX, MRL, MOD, EFL, PEL = 0x241F5DEB, 0x2749C8A8, 0x58A15856, 0x6D5AE854, 0x5A525C16


def check_material(data, textures):
    if not data.startswith(b'MRL\0\x22\0\0\0'):
        raise ValueError('invalid Frontier material')
    count, _, start = struct.unpack_from('<3I', data, 12)
    if not count or start+76*count > len(data):
        raise ValueError('invalid Frontier material directory')
    for i in range(start, start+76*count, 76):
        if data[i+12:i+76].split(b'\0',1)[0].decode('ascii') not in textures:
            raise ValueError('missing Frontier texture')


def geometry(raw, bank, layers):
    return geometry_rows(members(raw), bank, layers)


def geometry_rows(rows, bank, layers):
    # Verify dependencies in GU load order, including each PEL -> EFL -> MOD -> MRL -> TEX edge.
    prefix = rf'effect\{bank}' + '\\'
    textures, materials, meshes = set(), set(), set()
    effects, done = 0, False
    for name, kind, _, _, unpack in rows:
        data = unpack()
        if done or not name.startswith(prefix) or not name[len(prefix):].replace('_','').isalnum():
            raise ValueError(f'unexpected FX path: {name}')
        if kind == TEX and data.startswith(b'TEX\0') and name not in textures:
            textures.add(name)
        elif kind == MRL and name not in materials:
            check_material(data, textures)
            materials.add(name)
        elif kind == MOD and data.startswith(b'MOD\0') and name in materials and name not in meshes:
            meshes.add(name)
        elif kind == EFL and name == prefix+f'e{effects}' and data.startswith(b'EFL\0'):
            start = 128 + (struct.unpack_from('<I', data, 52)[0] >> 8)
            mesh = data[start:data.index(0, start, start+64)].decode('ascii')
            if mesh not in meshes or struct.unpack_from('<HH', data, 16) != (1, 1):
                raise ValueError('invalid FX model reference')
            effects += 1
        elif kind == PEL and name == prefix+'particles' and effects == layers:
            if struct.unpack_from('<4s3I', data) != (b'PEL\0', 15, 0, layers):
                raise ValueError('invalid FX particle count')
            at = 16
            for i in range(layers):
                ref = (prefix+f'e{i}').encode('ascii')
                if not data.startswith(bytes([len(ref)]) + ref + b'\0', at):
                    raise ValueError('incorrect FX particle list')
                at += len(ref)+2
                if struct.unpack_from('<H', data, at+48)[0] != i:
                    raise ValueError('incorrect FX particle ID')
                at += 160
            if data[at:] != bytes(4):
                raise ValueError('invalid FX particle trailer')
            done = True
        else:
            raise ValueError(f'unexpected or out-of-order FX member: {name}')
    if not done or not layers or not textures or not meshes or materials != meshes:
        raise ValueError('incomplete FX archive')
    return dict(layers=layers, meshes=len(meshes), textures=len(textures))


def effect_tables(bank, parts):
    routes = list(struct.iter_unpack('<HH', parts['routes.bin']))
    layers = 0
    for start, size in routes:
        if start != layers or not size:
            raise ValueError('invalid FX layer range')
        layers += size
    selectors = {}
    if 'selectors.bin' in parts:
        fmt = '<HHH' if bank == 'frontier_ms' else '<HH'
        for i, (b, key, *index) in enumerate(struct.iter_unpack(fmt, parts['selectors.bin'])):
            route = index[0] if index else i
            if (b, key) in selectors or route >= len(routes):
                raise ValueError('invalid FX selector')
            selectors[b, key] = route
    if 'motion_fx.bin' in parts:
        previous = 0
        for clip, frame, kind, b, key, *_ in struct.iter_unpack('<5H2B3h', parts['motion_fx.bin']):
            if (not 1000 <= clip < 1500 or clip < previous or kind > 7
                    or bank == 'frontier_tf' and kind in (2,3,4,6) and key >= len(routes)
                    or bank == 'frontier_ms' and kind != 1 and ((b,key) not in selectors or kind == 5 and (b+1,key) not in selectors)):
                raise ValueError('invalid Frontier motion FX')
            previous = clip
        if not previous:
            raise ValueError('empty Frontier motion FX')
    return routes, layers, selectors


def build_effects(exe, dat, gu, bank, files, clips, staging, program=None, weapon_frames=None):
    table = dat / 'mhfdat.bin'
    full = has_parameters(dat)
    clocks = {}
    if full:
        clocks = table_clocks(read_archive(table, 64), bank)
        clocks['action_source'] = table.name
    elif program:
        clocks = table_clocks(program[1], bank, program=True)
        clocks['action_source'] = program[0]
    with tempfile.TemporaryDirectory(dir=staging) as tmp:
        path = Path(tmp).resolve() / 'effects'
        subprocess.run([exe, dat, gu, bank, path], check=True)
        names = ['geometry.arc', 'routes.bin', 'bindings.tsv']
        names += {'frontier_tf': ['pierce_offsets.bin', 'trail_spans.bin'], 'frontier_ms': ['selectors.bin'],
                  'frontier_sa': ['selectors.bin'], 'frontier_sns': ['trail_span.bin'],
                  'frontier_ls': ['trail_span.bin']}.get(bank, [])
        if full:
            names.append('motion_fx.bin')
        parts = {name: read_archive(path / name) for name in names}
        routes, layers, selectors = effect_tables(bank, parts)
        summary = geometry(parts['geometry.arc'], bank, layers)
        bindings = parts['bindings.tsv'].splitlines()
        if (len(bindings) < 2 or bindings[0] != b'mesh\tmaterial\ttexture_slot\tatlas'
                or any(row.count(b'\t') != 3 or not all(v.isdigit() for v in row.split(b'\t')) for row in bindings[1:])):
            raise ValueError('invalid FX mesh bindings')
        if 'trail_spans.bin' in parts or 'trail_span.bin' in parts:
            if bank == 'frontier_tf':
                spans = struct.unpack('<2f', parts['trail_spans.bin'])
                offsets = list(struct.iter_unpack('<3f', parts['pierce_offsets.bin']))
                if len(routes) < 28 or len(offsets) != routes[-25][1] or not all(math.isfinite(x) for r in offsets for x in r):
                    raise ValueError('invalid pierce layer offsets')
            else:
                spans = struct.unpack('<f', parts['trail_span.bin'])
            if not all(0 < x < math.inf for x in spans):
                raise ValueError('invalid blade span')
        timing = triggers(bank, path, len(routes), selectors, full)
    timing.update(clocks)
    outside = 0
    missing_clips = set()
    body = {c['clip']: c for c in clips if 'clip' in c and not c['female_override']}
    resolve_clocks(timing, bank, body, weapon_frames)
    unused = {cut['clip'] for cut in unused_handoffs(bank, clocks.get('actions', []),
              {c['clip'] for c in clips if 'clip' in c}, weapon_frames)}
    for cut in timing['handoffs']:
        if cut['clip'] in unused:
            cut['unreferenced'] = True
    for event in timing['controller'] + timing['observations'] + timing['gates'] + timing['scene'] + timing['handoffs']:
        indices = [event.get(k) for k in ('route', 'delayed_route', 'flash_route')]
        if any(not 0 <= i < len(routes) for i in indices + event.get('routes', []) if i is not None):
            raise ValueError('trigger references missing FX route')
        if not body or 'clip' not in event:
            continue
        if event['clip'] not in body:
            event['missing_clip'] = True
            if not event.get('unreferenced'):
                missing_clips.add(event['clip'])
        elif event['frame'] >= body[event['clip']]['frames'] and 'continuation' not in event:
            event['outside_clip'] = True
            outside += 1
    if not full:
        summary['missing'] = ['mhfdat.bin'] + {
            'frontier_db': ['full_fire_tint'], 'frontier_sns': ['vacuum_3013_10'],
            'frontier_tf': ['motion_routes'], 'frontier_ms': ['motion_routes'],
        }.get(bank, [])
    parts['triggers.json'] = json.dumps(timing, ensure_ascii=False, indent=2).encode()
    files.update({'native-only/effects/'+k: v for k,v in parts.items()})
    return dict(summary, routes=len(routes), motion_table=full, motion_events=len(parts.get('motion_fx.bin', b''))//18,
                action_source=clocks.get('action_source'), action_states=len(clocks.get('actions', [])),
                source_fx=len(clocks.get('source_fx', [])), sound=len(clocks.get('sound', [])),
                controller=len(timing['controller']), gates=len(timing['gates']), scene=len(timing['scene']),
                observations=len(timing['observations']), handoffs=len(timing['handoffs']),
                continued=sum('continuation' in e for e in timing['controller']), unreachable=len(timing.get('unreachable', [])),
                unused_handoffs=sorted(unused), missing_clips=sorted(missing_clips) if clips else None, outside_clip=outside if clips else None)
