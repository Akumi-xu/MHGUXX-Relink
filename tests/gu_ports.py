"""Synthetic converter output for GU controller replay. No motion, model or audio assets."""
import json
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'sdk/runtime-mod/converters'))
import import_ports as ports


def program(tonfa):
    n, version, contacts = (153, 3, 117) if tonfa else (165, 8, 1)
    data = bytearray(16 + 24 * n)
    data += b'HZ\x50\x14'
    struct.pack_into('<4sHHII', data, 0, b'FTFA' if tonfa else b'FMSA', version, n, contacts, len(data))
    data.extend(bytes(40 * contacts))
    for i in range(n):
        struct.pack_into('<II', data, 16 + i * 24, 1, len(data))
        data += struct.pack('<6H', 3, 1000 + i, 0, 0, 0, 1)
    if tonfa:
        data += b'TFMK' + bytes(117 + 102 + 75 + 24) + struct.pack('<6I', *range(100, 106))
        data += b'TFPR' + bytes(152)
        struct.pack_into('<HH', data, len(data)-152+20, 50, 5)
        return bytes(data)
    rows = bytearray(13 * 40)
    for i, kind in [(1, 0), (3, 225), (8, 236)]:
        struct.pack_into('<HHH', rows, 40*i+2, 12, 0, kind)
    for i in [5, 6, 7, 10]:
        rows[40*i+15] = 2
    rows[40*12+15] = 1
    rows[40*12+28] = 12
    data += b'MSFX' + struct.pack('<I', 13) + rows
    data += b'MSHT' + struct.pack('<HH18xHH', 120, 9, 121, 14)
    for i in range(14):
        shock = i in (5, 6, 7, 10, 12)
        joint = 126 if i == 1 else 127 if i == 3 or shock else 0
        data += struct.pack('<HHH8xf24x', 1, joint, int(shock), 20.)
    costs = bytearray(n)
    costs[12] = 3  # one segment more than the starting gauge
    costs[90] = 1
    data += b'MSTR' + bytes(n*2) + b'MSCT' + costs + b'MSPR'
    params = [1] * 83
    params[17:20] = (400, 200, 100)
    data += struct.pack('<83H', *params)
    modes = bytearray([255]*n)
    modes[12], modes[38] = 1, 0
    modes[90], modes[91] = 1, 0
    return bytes(data + modes)


TF = 'app:/nativeNX/relink/tonfa/'
MS = 'app:/nativeNX/relink/magnet-spike/'


def populate(g):
    g.files.update({TF+'tonfa.ftfa': program(True), TF+'dragon.bin': bytes(241),
                    TF+'routes.bin': bytes(256), TF+'motion_fx.bin': bytes(18),
                    TF+'pierce_offsets.bin': bytes(12), TF+'trail_spans.bin': bytes(8),
                    TF+'frontier_tf_sound.flse': struct.pack('<HH', 2000, 0)*500, MS+'magnet_spike.fmsa': program(False),
                    MS+'frontier_ms_routes.bin': bytes(256), MS+'frontier_ms_motion_fx.bin': bytes(18),
                    MS+'frontier_ms_sound.flse': struct.pack('<HH', 2000, 0)*500, MS+'frontier_ms_selectors.bin': bytes(6)})


def check(g, send):
    batch = dict(ports=['tonfa', 'magnet-spike'], weapons=[
        dict(weapon=17, archive='arc\\test', effect_presets={'demo:bank':dict(template='frontier_tf:sound_bank',
             params=dict(slot=2, srqr='sound\\se\\demo'))}, equipments=[dict(id=4353, name='Pair', details='Test', effects=['demo:bank'],
             model='weapon\\tf', offhand_model='weapon\\tf_off', levels=[dict(attack=100)])]),
        dict(weapon=16, equipments=[dict(id=4097, name='Split', details='Test', model='weapon\\ms', archive='arc\\test', levels=[dict(attack=90)])])])
    payload = json.dumps(batch).encode()
    send(payload, 2)
    assert 'missing' in g.logs[-1], g.logs[-2:]
    populate(g)
    for key, offset in [(TF+'frontier_tf_sound.flse', 0), (TF+'tonfa.ftfa',16), (TF+'tonfa.ftfa',-132), (MS+'magnet_spike.fmsa',-331+38),
                        (MS+'magnet_spike.fmsa',-335), (MS+'magnet_spike.fmsa',-1), (TF+'dragon.bin',-1)]:
        saved = g.files[key]
        if offset == -1:
            g.files[key] = saved[:-1]
        else:
            bad = bytearray(saved)
            struct.pack_into('<H', bad, offset, 65535 if offset == 16 else 0)
            g.files[key] = bytes(bad)
        send(payload, 2)
        assert 'invalid' in g.logs[-1], g.logs[-2:]
        g.files[key] = saved
    send(b'{"ports":["tonfa","tonfa"]}', 2)
    send(b'{"ports":["magnet-spike"],"icons":[{"slot":255,"path":"a"}]}', 2)
    send(payload.replace(b'"model": "weapon\\\\tf", ', b''), 2)
    send(json.dumps(dict(batch,effect_presets=batch['weapons'][0]['effect_presets'])).encode(),2)
    send(b'{"ports":["frontier-maps"],"maps":[{"id":70,"areas":1,"name":"duplicate"}]}',2)
    send(b'{"ports":["frontier-maps"],"effect_presets":{"test:spark":{"template":"spark"}}}', 2)
    send(b'{"ports":["frontier-maps","mhgu-utilities"]}')
    send(b'{"ports":["mhgu-utilities"]}',2)
    for name in ['tonfa', 'magnet-spike', 'frontier-equipment']:
        cfg, _ = ports.registration(name)
        data = ports.encode(cfg)
        send(data)
        send(data, 2)
    send(b'{"ports":["frontier-equipment"]}', 2)
    extra = batch['weapons'][0]
    row = dict(extra['equipments'][0], id=4355)
    row.pop('offhand_model')
    send(ports.encode({'weapons': [dict(weapon=17, archive=extra['archive'], equipments=[row])]}), 2)
    assert 'missing port weapon model' in g.logs[-1], g.logs[-2:]
    print('GU ports: two action banks, subhand, 20 weapons, preflight and duplicate protection OK')


def other_tables(g, send):
    low = ports.load(ports.PLUGINS / 'mhgu-sdk-runtime/examples/equipment/weapon/native_greatsword.json')
    row, target = low['equipments']
    for rows in ([dict(row, id=1), target], [row, row, target], [row], [dict(row, derivations=[dict(target=201, level=99)]), target]):
        send(ports.encode(dict(weapons=[dict(low, equipments=rows)])), 2)
    examples = ports.tables(ports.PLUGINS / 'mhgu-sdk-runtime/examples')
    # The w18 example and reward rows require the author's matching species and weapon type.
    examples['weapons'] = [w for w in examples['weapons'] if w['weapon'] < 16]
    examples.pop('rewards')
    examples['quests'] = [q for q in examples['quests'] if q['category'] != 'hub']  # hub IDs collide with Howling Zinogre
    send(ports.encode(examples))
    send(ports.encode(dict(weapons=[low])), 2)
    send(ports.encode(examples), 2)
    for name in ports.PORTS:
        if name.startswith('em'):
            batch, _ = ports.registration(name)
            # Use test species instead of local-only monster bindings. Howling already exists in the fixture.
            batch.pop('ports')
            roster = ports.actors(ports.PLUGINS / name / 'port.toml')
            batch['monsters'] = [dict(id=a.species, name=a.tag, template=57) for a in roster if a.species != 0xb39]
            send(ports.encode(batch))
    print('GU converters: SDK native weapon classes, armor, amulets, presets, items and quest rows OK')
