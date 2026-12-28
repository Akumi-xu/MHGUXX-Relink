"""Read the 202612260750 Frontier release as data. Never run or install its plugins."""
import hashlib
import json
import os
import re
import struct
import subprocess

from .frontier_quest import emit, enemy_commands, members, read_archive
from .frontier_timing import WEAPONS

SHA256 = '789adcd3212ccf84ce1c0ef2a7c6611d943c8929c7c5d7d4561415fedc3734ec'
LANGUAGES = ('eng', 'fre', 'ger', 'ita', 'spa', 'chS', 'chT')
# Only for the digest above. Ranges within NRO read-only data, in bytes:
# action program, sound directory + events, motion FX, routes.
TABLES = {
    'frontier_db':  ((0x2479d,40028), (0x230cd,5720),  (0x2e432,540),   (0x2e64e,144)),
    'frontier_gs':  ((0x20dbc,42204), (0x1fc77,4364),  (0x2b3a8,342),   (0x2b550,144)),
    'frontier_gl':  ((0x2dd1c,34340), (0x2b5b1,10064), (0x36b32,7812),  (0x369e4,296)),
    'frontier_ls':  ((0x2cb00,37018), (0x35c11,4232),  (0x2bc1f,2502),  (0x2c62b,332)),
    'frontier_ms':  ((0x58feb,89708), (0x89be8,17900), (0x85367,17046), (0x8515f,520)),
    'frontier_sa':  ((0x2aa93,86258), (0x55120,8732),  (0x57a50,11772), (0x576f0,864)),
    'frontier_sns': ((0x1c578,30108), (0x1ad19,3512),  (0x1bbc8,2430),  (0x1bb34,96)),
    'frontier_tf':  ((0x32f3d,83006), (0x5d811,16172), (0x5bbbb,7254),  (0x5b9b8,504)),
}
EXTRA = {
    'frontier_ms': {'frontier_ms_selectors.bin': (0x84e83,732)},
    'frontier_sa': {'effects/selectors.bin': (0x573a0,848)},
    'frontier_tf': {'dragon.bin': (0x32e4c,241), 'pierce_offsets.bin': (0x4738e,396)},
    'frontier_gl': {'shell_geometry.bin': (0x2aaa1,684), 'shell_parameters.bin': (0x2aea6,886),
                    'reload_hinges.bin': (0x2b4cb,216)},
}


def supported(name, info):
    return (info.get('motion_bank') in TABLES or info.get('converter') == 'mhfz-monster-port'
            or name in ('frontier-equipment', 'frontier-maps', 'mhgu-utilities', 'tarnished'))


def unpack(path, root):
    # Give bsdtar the exact bytes we checked, not a second read from a mutable input path.
    data = read_archive(path.absolute(), 102)
    if hashlib.sha256(data).hexdigest() != SHA256:
        raise ValueError('--frontier-pack requires the original 202612260750 .7z (SHA-256 mismatch)')
    archive = root/'release.7z'
    archive.write_bytes(data)
    tar = 'tar.exe' if os.name == 'nt' else 'bsdtar'
    subprocess.run([tar, '-xf', archive, '-C', root, '1-frontier-weapons', '2-frontier-monsters',
                    '3-frontier-maps', '8-er-weapons'], check=True)


def rodata(nro):
    ro, size = struct.unpack_from('<II', nro, 0x28)
    if nro[16:20] != b'NRO0' or not 0 < ro < ro + size <= len(nro):
        raise ValueError('invalid packaged NRO')
    return ro, nro[ro:ro+size]


def tarnished_routes(nro, arc, files):
    # tarnished/assets/src/effects.rs: route layer counts, including the blade arc and six 3x3 sweeps.
    _, segment = rodata(nro)
    particles = {p: unpack for p, kind, _, _, unpack in members(arc) if kind == 0x5a525c16}
    for name, counts in [('starscourge', [3,3,6,7]), ('ruins', [4,7,10]), ('rivers', [2,1,8]+[9]*6)]:
        pel = particles[rf'effect\pel\tarnished\{name}']()
        table = b''.join(struct.pack('<HH', sum(counts[:i]), n) for i,n in enumerate(counts))
        if (not pel.startswith(struct.pack('<4sIII', b'PEL\0', 15, 0, sum(counts))) or segment.count(table) != 1):
            raise ValueError(f'packaged particle route mismatch: {name}')
        files[f'target/assets/{name}_routes.bin'] = table


def weapon_tables(nro, arc, info):
    bank = info['motion_bank']
    names = info.get('romfs') or info['build']
    ro, segment = rodata(nro)
    suffix = WEAPONS[bank][2].decode().lower()
    keys = []
    for pattern in (rf'.+\.{suffix}', rf'{bank}_sound\.f[a-z]se', r'.*motion_fx\.bin', r'.*routes\.bin'):
        key, = [f for f in names if re.fullmatch(pattern, f)]
        keys.append(key)
    spans = dict(zip(keys, TABLES[bank], strict=True), **EXTRA.get(bank, {}))
    tables = {}
    for key, (start, length) in spans.items():
        if not ro <= start < start+length <= ro+len(segment):
            raise ValueError(f'packaged table outside read-only segment: {key}')
        tables[key] = nro[start:start+length]
    if bank == 'frontier_ms' and segment.count(tables[keys[0]]) != 5:
        raise ValueError('inconsistent packaged FMSA copies')
    if bank in ('frontier_sns', 'frontier_ls', 'frontier_tf'):
        # The compiler can fold the span constant. The converted strip retains its Z maximum.
        ids = (600,608) if bank == 'frontier_tf' else (501,)
        meshes = {p: unpack for p, kind, _, _, unpack in members(arc) if kind == 0x58a15856}
        values = b''.join(meshes[rf'effect\{bank}\m{i}']()[104:108] for i in ids)
        tables['trail_spans.bin' if len(ids) == 2 else 'effects/trail_span.bin'] = values
    if set(names) != tables.keys():
        raise ValueError(f'incomplete packaged tables: {bank}')
    return tables


def port_assets(root, name, info, batch, files, dest):
    """Whitelist RomFS resources; keep registration in the in-tree Relink manifests."""
    if name == 'mhgu-utilities':
        return
    folder = ('3-frontier-maps' if name == 'frontier-maps' else '2-frontier-monsters' if name.startswith('em')
              else '8-er-weapons' if name == 'tarnished' else '1-frontier-weapons')
    nx = root/folder/'romfs/nativeNX'

    def copy(path):
        emit(dest, path, read_archive(nx/path, 32))

    def match(path, rows):
        source = json.loads(read_archive(nx/'table'/path, 1))
        if source != rows:
            raise ValueError(f'packaged registration differs from Relink: {path}')

    if name == 'frontier-maps':
        copy('loc/arc/stage/map_com/m70.arc')
        copy('arc/stage/m70d/m70d.arc')
        for lang in info['languages']:
            copy(f'{lang}/arc/stage/map_com/m70_{lang}.arc')
            for i in (0,1):
                copy(f'{lang}/arc/stage/mapUI/m70d/a0{i}_ui_{lang}.arc')
        for i in (0,1):
            copy(f'arc/stage/m70d/a0{i}.arc')
            copy(f'sound/bgm/map/m70d/wav/m70a0{i}d.opus')
        return
    if name.startswith('em'):
        tag = json.loads(files['profile.json'])['actors']['body']['tag']
        slug = name.split('-',1)[1].replace('-', '_')
        for key, folder in [('items','item'), ('rewards','monster_reward'), ('quests','quest')]:
            if key in batch:
                match(f'{folder}/{slug}.json', batch[key] if key == 'quests' else {key: batch[key]})
        arc = read_archive(nx/f'arc/enemy/{tag}.arc', 32)
        commands = enemy_commands(arc, tag, files)
        if commands != read_archive(nx/f'enemy/{tag}/main.emc'):
            raise ValueError(f'mismatched packaged commands: {tag}')
        emit(dest, f'arc/enemy/{tag}.arc', arc)
        emit(dest, f'enemy/{tag}/main.emc', commands)
        copy(f'GUI/frontier/species/{tag}.tex')
        for quest in batch['quests']:
            q = quest['quest_id']
            copy(f'loc/arc/quest/q{q}.arc')
            copy(f'loc/quest/questData/questData_{q}.ext')
            copy(f'loc/quest/questLink/questLink_{q}.qdl')
            for lang in LANGUAGES:
                copy(f'{lang}/quest/questData/questData_{q}_{lang}.gmd')
        return
    slug = name.replace('-', '_')
    for row in batch.get('weapons', []):
        manifest = 'frontier_relics' if name == 'frontier-equipment' else slug
        match(f"equipment/weapon/w{row['weapon']:02}/{manifest}.json", row)
    if name == 'frontier-equipment':
        copy('arc/frontier/relics.arc')
        return
    if name == 'tarnished':
        arc = read_archive(nx/'arc/er/tarnished.arc', 32)
        tarnished_routes(read_archive(nx/'plugins/tarnished.nro', 1), arc, files)
        emit(dest, 'arc/er/tarnished.arc', arc)
        copy('GUI/er_tarnished/icon.tex')
        return
    if 'build' in info:
        copy('arc/frontier/common.arc')
    tag = slug if 'icon' in info else info['motion_bank'].removeprefix('frontier_')
    arc = read_archive(nx/f'arc/frontier/{tag}.arc', 32)
    icon = read_archive(nx/f'GUI/frontier_{slug}/icon.tex', 1) if 'icon' in info else None
    return arc, icon, weapon_tables(read_archive(nx/f'plugins/{slug}.nro', 1), arc, info)
