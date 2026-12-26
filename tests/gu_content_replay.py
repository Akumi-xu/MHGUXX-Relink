"""Replay Relink Lua, native and WASM startup batches using only the built-in ARM adapter."""
import json
from pathlib import Path
import struct
import sys

# Only the offline GU fixtures are imported. No NRO or external runtime is built or loaded.
if len(sys.argv) != 4:
    sys.exit('usage: gu_content_replay.py <mhgu-mods checkout> <replay image> <test mods dir>')
sys.path.insert(0, str(Path(sys.argv[1]).resolve() / 'plugins/mhgu-sdk-runtime/tests'))
from verify_equipment_registry import ARMOR_SERIES_FNS, EQUIPMENT_HOOKS, install_fake_heap, make_table_obj
from verify_weapon_ids import HOOKS, ROOT
from verify_style import (ART_CAPACITY, ART_READY, MANAGER, boot,
                          character_save, select_character, save_character, service)
from verify_style import hunters, MENU_OPEN, MENU_UPDATE
from verify_trade import A, B, UP, DOWN, Facility, setup_items

SAVE = "save_0/relink-content-0.json"
COMPAT = 0x277848
PAD = 0x27EBBC
GAUGE = 0x2A2720


def api_for(g, identifier, magic):
    name = g.alloc(len(identifier)+1)
    g.cpu.mem_write(name, identifier + bytes(1))
    addr = g.run(g.test_get, name, int.from_bytes(magic, 'little'))
    assert addr, identifier
    return addr


def load_adapter(g):
    raw = Path(sys.argv[2]).read_bytes()
    base = 0xf8100000
    version, start, apply, end, text_end, g.test_get = struct.unpack_from('<6I', raw)
    assert version == 0x31475552 and base + len(raw) <= end <= 0xf9000000
    assert all(base < f < text_end for f in (start, apply, g.test_get))
    g.cpu.mem_map(base, end-base)
    g.cpu.mem_write(base, raw)
    services = g.alloc(24)
    ret = g.alloc(24)

    def attach(addr, handler, previous, _):
        g.hook(ret, addr, handler, previous)
        return 1

    def log(addr, length, fatal, _):
        g.logs.append(bytes(g.cpu.mem_read(addr, length)).decode())
        assert not fatal, g.logs[-5:]

    def load(slot, addr, size, _):
        assert slot == 0
        if SAVE not in g.files:
            return 0xffffffff
        blob = g.files[SAVE]
        if addr:
            assert size == len(blob)
            g.cpu.mem_write(addr, blob)
        return len(blob)

    def store(slot, addr, size, backup):
        assert slot == 0 and backup in (0, 1, 2)
        if not g.write_success:
            return 1
        g.files[(SAVE, backup) if backup else SAVE] = bytes(g.cpu.mem_read(addr, size))
        return 0

    for i, fn in enumerate((lambda align, size, *_: g.alloc(size), lambda *_: 0, attach, log, load, store)):
        code = g.alloc(4)
        g.stub(code, fn)
        g.put(services+4*i, code)
    assert g.run(start, 0, services, count=45000000) == 0
    return apply


def start(elf, batches, equipment=None):
    g = boot(elf, None, order=())
    g.files[SAVE] = character_save({}, equipment=equipment)
    install_fake_heap(g)
    g.inline_hooks.update(EQUIPMENT_HOOKS, HOOKS, [0x3B9B60, 0x3B9CCC, PAD, GAUGE])
    g.grid_hooks = g.grid_hooks | set(HOOKS)
    g.put(0x1839618, 0x1732A68)  # retail species 57 resource directory
    dti = g.get(0x1731E2C + 4 * 44)
    g.put(dti, g.alloc(16))
    g.put(dti+24, 0x3000)
    entry = load_adapter(g)
    buf = g.alloc(65536)

    def send(data, expected=0):
        g.cpu.mem_write(buf, data)
        rc = g.run(entry, buf, len(data), count=45_000_000)
        assert rc == expected, (rc, g.logs[-6:])

    assert g.run(entry, buf, 65537) == g.run(entry, 0, 1) == 1
    demo, rows = batches
    send(b'{', 2)
    send(demo.replace(b'swap_x_a', b'registered'), 2)
    send(rows.replace(b'"icon_slot":201', b'"icon_slot":1'), 2)
    send(b'{"items":[{"id":5301,"name":"Early","description":"test"}],"maps":[{"id":71,"areas":0,"name":"Bad"}]}', 2)
    send(b'{"items":[{"id":1,"name":"Protected","description":"test"}]}', 2)
    send(b'{"unexpected":[]}', 2)
    invalid_moves(g, send)
    send(demo)  # preflight rejection must not consume item 5301
    send(rows)
    send(demo, 2)
    select_character(g, 0)
    return g, send


def tables(g, send):
    items = api_for(g, b'mhgu::ItemRegistry', b'ITM1')
    assert all(g.run(g.get(items+8), item) for item in (5301, 5302))
    maps = api_for(g, b'mhgu::Stage', b'STG2')
    assert g.run(g.get(maps+4), 71)
    species = g.get(api_for(g, b'mhgu::MonsterRegistryV1', b'MGR1'))
    assert g.run(g.get(species+8), 0xb39)
    manager = g.alloc(256)
    assert g.run(0x3B9B60, manager, 11000021) == 1
    assert g.run(0x3B9CCC, manager, 11000021) == 0
    armor = make_table_obj(g, ARMOR_SERIES_FNS, 1287)
    g.stub(g.trampolines[0x129958], lambda *_: 1)
    assert g.run(0x129958, armor, g.alloc(16)) == 1
    assert g.get(armor+100) == 1402 and g.half(g.get(armor+108)+1401*140+16) == 1
    api = api_for(g, b'mhgu::WeaponRegistryV9', b'WPN9')
    for wid, level, attack in [(31001, 0, 82), (31001, 1, 92), (31002, 0, 110), (31003, 0, 110)]:
        assert g.half(g.run(g.get(api+28), wid, level)) == attack
    clash = dict(id=31004, model_id=1, name='bad', details='bad', levels=[dict(attack=1)],
                 icon_slot=201, icon='GUI\\other')
    send(json.dumps(dict(weapons=[dict(weapon=0, equipments=[clash])])).encode(), 2)
    assert not g.run(g.get(api+28), 31004, 0)
    control = dict(id=60003, weapon=1, art_slots=1, input='swap_x_a')
    binding = dict(id=60003, weapon=1, art_slots=1, name='Existing', details='', controller='registered')
    send(json.dumps(dict(controllers=[control], styles=[dict(binding, art_slots=2)])).encode(), 2)
    send(json.dumps(dict(controllers=[control, control], styles=[binding])).encode(), 2)
    linked = json.dumps(dict(controllers=[control], styles=[binding])).encode()
    send(linked)
    send(linked, 2)
    print('Registered controller binding, slot mismatch and duplicate checks passed')
    print('Items, armor load, stage, variant, quest classification, high-ID weapons and rejection paths passed')


# Equipment-box fixture adapted from mhgu-mods verify_menu.py (runtime/gu/LICENSE-MIT).
def setup_style_box(g):
    actor, _, remote = hunters(g)
    eq = g.run(0x275A30, g.get(0x1885B58))
    g.put(actor + 5060, eq)
    g.cpu.mem_write(eq + 1241, b"\x05")
    network = g.alloc(0x16280)
    g.put(0x18843F0, network)
    ui, panel, info, widgets = [g.alloc(256) for _ in range(4)]
    pad = g.alloc(28000)
    g.put(0x188C670, pad)
    noop = g.alloc(4)
    g.stub(noop, lambda *_: 0)
    vt = g.alloc(128)
    for i in (24, 28, 32, 96):
        g.put(vt + i, noop)
    for p in (widgets, info):
        g.put(p, vt)
    for offset in (12, 48, 84):
        g.run(0x54ED74, ui + offset)
    g.put(panel + 76, g.alloc(160))
    g.put(panel + 88, widgets)
    g.put(widgets + 92, 8)
    g.put(widgets + 112, 0x16398B4)
    g.put(widgets + 120, 2)
    labels, marks, visible = {}, {}, {}

    def label(obj, widget, part, p):
        labels[obj, widget, part] = g.string(p)

    for addr in (0x56EA08, 0x56E808):
        g.stub(addr, label)
    g.stub(0x54533C, lambda _, w, on, _2: visible.update({w: on}))
    g.stub(0x56E530, lambda p, w, part, on: marks.update({(p, w, part): on}))
    # GUI rendering, message catalog, sound, networking, art inventory and actor rebuild are boundaries.
    # The box init, native cursor navigation, yes/no dialog and stock equipment writes run unchanged.
    msg = g.alloc(16)
    g.cpu.mem_write(msg, b"GU text\0")
    for addr in (0x55BC4C, 0x55BC7C):
        g.stub(addr, lambda *_: msg)
    for addr in (
        0x54AAE4,
        0x56DE60,
        0x56DFAC,
        0x6398F4,
        0x56E7B8,
        0x56E528,
        0x570468,
        0x638D34,
        0x638390,
        0x639130,
        0x524040,
        0x4EEB78,
        0x4EEC94,
        0x638730,
        0x638424,
        0x56E538,
        0x56E5A8,
        g.get(0x1749A88 + 352),
    ):
        g.stub(addr, lambda *_: 0)

    def open_box():
        g.run(g.hooks[MENU_OPEN], ui, panel, info, 1)

    def press(mask):
        g.put(pad + 27644, mask)
        g.run(g.hooks[MENU_UPDATE], ui)
        return g.get(ui + 128)

    def row():
        return g.run(0x557D78, ui + 12)

    return open_box, press, row, actor, remote, eq, ui, labels, widgets


def styles(g):
    open_box, press, row, actor, remote, eq, ui, labels, widgets, *_ = setup_style_box(g)
    _, selected = service(g)
    g.cpu.hook_del(g.traps.pop(0x524040))
    g.stub(0x524040, lambda player, art, *_: art in (1, 2, 3, 4, 5, 6, 11, 23))
    g.cpu.hook_del(g.traps.pop(0x54AAE4))  # build the real GU list, not just the cursor
    g.cpu.mem_write(eq+576, struct.pack('<4H', 1, 4, 5, 0))
    open_box()
    assert labels[widgets, 0x4f, 2] == 'Cross Grip' and labels[widgets, 0x4e, 2] == 'No Arts'
    for _ in range(3):
        press(DOWN)
    assert row() == 7 and press(A) == 2 and press(A) == 5
    assert g.run(selected, 0) == 60001
    assert bytes(g.cpu.mem_read(eq+576, 8)) == struct.pack('<4H', 1, 0, 0, 0)
    manager = g.get(0x1885B58)
    assert g.run(ART_CAPACITY, manager, 5) == 1 and g.run(COMPAT, manager, 0, 4) == 1
    g.run(0x557D90, ui+12, 1)
    assert press(A) == 6  # second art allowed even though Valor only has one
    assert press(0x1000) == 6  # X: GU's list of compatible, unlocked Arts
    assert g.get(ui+136) == 1
    assert g.get(ui+144) == 3 and g.half(ui+68) == 3
    assert struct.unpack('<3I', g.cpu.mem_read(g.get(ui+140), 12)) == (1, 2, 3)
    assert press(B) == 5
    g.run(0xE79B4, eq+4, 1, 2)
    g.run(0x557D90, ui+12, 2)
    assert press(A) == 5  # capacity exhausted
    g.stub(g.originals[ART_READY], lambda *_: 1)
    assert g.run(ART_READY, actor, 0) == 1
    g.stub(g.originals[PAD], lambda *_: 7)
    g.stub(0x65F8EC, lambda *_: 0)
    g.put(actor + 5068, 1)
    g.cpu.mem_write(actor + 10057, b'\x01')
    for flags, expected in ((0, (0x100, 0x20, 0x120, 0)), (64, (0x20, 0x100, 0x120, 0))):
        g.put(actor+5172, flags)
        g.cpu.mem_write(actor+5108, struct.pack('<4H', 0x20, 0x100, 0x120, 0))
        g.run(PAD, actor)
        assert struct.unpack('<4H', g.cpu.mem_read(actor+5108, 8)) == expected
    assert press(B) == 1 and row() == 7
    press(UP)
    assert row() == 6 and press(A) == 2 and press(A) == 5
    assert g.run(selected, 0) == 60002
    assert not g.get(eq+576) and press(A) == 5
    assert g.run(ART_READY, actor, 0) == 0 and g.run(ART_READY, remote, 0) == 1
    print('Style box, confirmation, controller, compatible list, capacity 2/0 and local-only ready passed')

    previous = g.files[SAVE]
    save_character(g, success=False)
    assert g.files[SAVE] == previous
    save_character(g)
    saved = g.files[SAVE]
    assert json.loads(saved)['data']['weapon_styles']['0']['selected'] == 60002
    g.files[SAVE] = b'corrupt'
    select_character(g, 0)
    save_character(g)
    assert g.files[SAVE] == b'corrupt'
    # Even successful new-character creation must not replace an unreadable sidecar.
    g.put(MANAGER + 56, 0)
    g.put(MANAGER + 60, 6)
    g.run(g.hooks[0x3E6434], MANAGER)
    assert g.get(MANAGER + 60) == 9 and g.files[SAVE] == b'corrupt'
    g.files[SAVE] = saved
    select_character(g, 0)
    assert g.run(selected, 0) == 60002
    print('Failed save, successful save/reload and damaged sidecar checks passed')


def invalid_moves(g, send):
    def reject(moves, arts=(), banks=()):
        style = dict(id=60001, name='Invalid', details='', weapon=0, controller='stock', art_slots=2,
                     moves=moves, hunter_arts=arts, motion_banks=banks)
        send(json.dumps(dict(styles=[style])).encode(), 2)
        assert g.logs[-1].startswith(('style 60001:', 'batch: unknown field `unknown`')), g.logs[-1]

    m = {'id': 1, 'button': 'x', 'motion': 5102, 'end': 40}
    h = dict(frame=5, duration=4, template=1, power=20)
    a = dict(id=1001, name='Private', cost=12, move_id=1)
    paid = {k: v for k, v in m.items() if k != 'button'}
    reject([m, m])
    reject([m, dict(m, id=2)])
    reject([dict(m, next=2)])
    reject([dict(m, next=2), dict(paid, id=2, next=1)])
    reject([dict(m, hits=[h, dict(h, frame=6)])])
    reject([dict(m, hits=[dict(h, frame=38)])])
    reject([dict(m, branches=[dict(button='a', move_id=1, **{'from': 0, 'to': 40})])])
    reject([paid])
    reject([m], [a])
    reject([paid, dict(m, id=2, next=1)], [a])
    reject([paid], [dict(a, id=190)])
    reject([paid], [dict(a, cost=0)])
    reject([paid], [a, a])
    reject([paid], [a, dict(a, id=1002)])
    reject([paid, dict(m, id=2, branches=[dict(button='b', move_id=1, **{'from': 1, 'to': 3})])], [a])
    reject([dict(m, motion=8001)])
    reject([dict(m, motion=8001)], banks=[r'player\mot\..\bad'])
    reject([dict(m, motion=8128)], banks=[r'player\mot\extra'])
    reject([dict(m, rate=0)])
    reject([dict(m, unknown=True)])


def custom_moves(g, send):
    from verify_style import DISPATCH, WEAPON_DISPATCH, CHANGE_ACTION
    open_box, press, row, p, remote, eq, ui, labels, _ = setup_style_box(g)
    g.cpu.hook_del(g.traps.pop(0x524040))
    g.stub(0x524040, lambda player, art, *_: art == 1)
    g.cpu.mem_write(eq+576, struct.pack('<4H', 1, 0, 0, 0))
    open_box()
    panel, info = g.get(ui+4), g.get(ui+8)
    for _ in range(3):
        press(DOWN)
    assert row() == 7 and press(A) == 2 and press(A) == 5
    assert press(0x20) == 5 and g.half(eq+576) == 1  # cannot overwrite a retail art
    g.run(0x557D90, ui+12, 1)
    assert press(0x20) == 5
    assert labels[info, 2, 2] == 'Twin Arc' and '100' in labels[info, 3, 2]
    for table in (0x1639978, 0x163996c):
        assert labels[panel, g.get(table+4), 1] == 'Twin Arc'
    assert press(A) == press(A | B) == press(0x8000) == 5  # no retail selection or swap over this slot
    g.run(0x557D90, ui+12, 2)
    assert press(A) == press(0x20) == 5
    assert bytes(g.cpu.mem_read(eq+576, 8)) == struct.pack('<4H', 1, 0, 0, 0)
    save_character(g)
    saved = g.files[SAVE]
    assert json.loads(saved)['data']['weapon_styles']['0']['custom_arts'] == {'60001': [0, 1001, 0]}
    g.run(0x557D90, ui+12, 1)
    assert press(0x1000) == 5 and labels[info, 2, 2] == 'Relink'
    save_character(g)
    assert 'custom_arts' not in json.loads(g.files[SAVE])['data']['weapon_styles']['0']
    doc = json.loads(saved)
    slots = doc['data']['weapon_styles']['0']['custom_arts']['60001']
    for malformed in ([1001, 1001, 0], [0, 190, 0]):
        slots[:] = malformed
        bad = g.files[SAVE] = json.dumps(doc).encode()
        select_character(g, 0)
        save_character(g)
        assert g.files[SAVE] == bad
    slots[:] = [0, 1001, 2123]  # temporarily absent art outside current capacity
    g.files[SAVE] = json.dumps(doc).encode()
    select_character(g, 0)
    assert press(0x1000) == 5
    save_character(g)
    assert json.loads(g.files[SAVE])['data']['weapon_styles']['0']['custom_arts']['60001'] == [0, 0, 2123]
    g.files[SAVE] = saved
    select_character(g, 0)
    assert press(0x80) == 5 and press(A) == 5
    assert press(B) == 1
    press(UP)
    assert press(A) == 2 and press(A) == 5 and not g.get(eq+576)
    assert press(B) == 1
    press(DOWN)
    assert press(A) == 2 and press(A) == 5 and g.get(eq+576) == 1
    assert labels[panel, g.get(0x1639978+4), 1] == 'Twin Arc'
    print('Private art selection, mixed retail slots, capacity, clear, save/reload and style switch passed')

    # Synthetic LMT/HDP records. Keep GU's lookup, motion setter, action transition
    # and collision constructor; stub scene notifications, audio and the ground exit.
    def bank(clips):
        obj, header = g.alloc(112), g.alloc(8 + 256*4)
        g.put(obj+80, 1)
        g.put(obj+100, header)
        g.put(header+4, 256 << 16)
        for slot, frames in clips.items():
            clip = g.alloc(64)
            g.put(clip+8, frames)
            g.put(clip+12, 0xffffffff)
            g.put(clip+52, g.alloc(288))
            g.put(header+8+slot*4, clip)
        return obj

    for addr in (0x2AC690, 0x27C8F8, 0xE6890, 0x2827B4, 0x227B3C, 0x2F722C, 0x2C7E28,
                 0x282FD8, 0x2864C4, 0x2864D4, 0x65F8EC, g.originals[DISPATCH]):
        g.stub(addr, lambda *_: 0)
    for off in (408, 432, 604, 628, 896, 1012, 1356, 1780, 1792, 1796, 1732, 1744, 1748, 1736, 1740, 1724, 1120, 1812):
        g.stub(g.get(0x1749A88 + off), lambda *_: 0)
    g.stub(0x65FA04, lambda *_: 0x800)
    g.stub(0x27C664, lambda *_: 1)
    g.stub(0x13EFDC4, lambda dest, n, *_: g.cpu.mem_write(dest, bytes(n)))
    g.stub(0x16B920, lambda *_: 1)
    g.run(0x1687A8, p+12320)
    hdp, vt, rows = g.alloc(112), g.alloc(72), g.alloc(16+56*7)
    g.put(hdp, vt)
    g.put(vt+64, 0x270D8C)
    g.put(vt+68, 0x270D98)
    g.put(hdp+100, rows)
    g.put(hdp+104, rows+16)
    g.put(rows+8, 7)
    g.put(p+12696, hdp)
    g.put(p+12700, g.alloc(112))
    resources, methods, load, release = [g.alloc(n) for n in (256, 64, 4, 4)]
    g.put(0x2126A64, resources)
    g.put(resources, methods)
    g.put(methods+48, load)
    g.put(methods+60, release)
    g.stub(release, lambda *_: 0)
    extra = bank({2:25, 130:25})
    g.stub(load, lambda _, kind, path, flags: extra if g.string(path) == r'player\mot\extra' else 0)
    stock = bank({102:49, 103:53, 111:81})
    g.put(p+3844+5*4, stock)
    g.put(p+240, g.alloc(32))
    g.put(p+1188, 1)
    g.put(p+5068, 1)
    g.cpu.mem_write(p+5078, struct.pack('<H', 100))
    g.cpu.mem_write(p+10057, b'\x01')
    g.cpu.mem_write(p+1206, b'\x02')
    g.put(p+28, 0x3f800000)
    # Keep GU's own charge and readiness functions for the mixed loadout.
    for actor in (p, remote):
        g.cpu.mem_write(actor+10078, struct.pack('<3H', 300, 32767, 32767))

    def idle(*_):
        g.cpu.mem_write(p+9478, struct.pack('<3H', 1, 0, 0))
        g.cpu.mem_write(p+5, b'\1')

    def tick(frame=0, buttons=0, art=0):
        g.cpu.mem_write(p+1276, struct.pack('<2f', frame+1, frame))
        g.cpu.mem_write(p+5108, struct.pack('<4H', buttons, 0, buttons, 0))
        g.put(p+5180, 0)
        g.run(PAD, p)
        if art:
            g.run(0x285EA0, p, 63 + art)
        g.run(WEAPON_DISPATCH if g.half(p+9478) == 16 else DISPATCH, p)
        return g.half(p+9482)

    g.stub(0x2B6E5C, idle)
    idle()
    hit = p+12320
    assert tick(buttons=0x120) == 0x8001 and g.half(p+1204) == 0x566
    assert tick(9, 0x100) == 0x8001 and not g.half(hit+56)
    assert tick(11) == 0x8001 and g.half(hit+56) == 45
    assert struct.unpack('<f', g.cpu.mem_read(hit+96, 4))[0] == 3
    g.cpu.mem_write(hit+56, bytes(2))
    assert tick(11) == 0x8001 and not g.half(hit+56)  # no duplicate hit in hitstop
    assert tick(15, 0x100) == 0x8002 and g.half(p+1204) == 0x567
    assert g.get(p+5296) == 0x3f8ccccd  # 110%
    assert tick(12) == 0x8002 and g.half(hit+56) == 65
    assert tick(42) == 0 and g.half(p+9478) == 1
    assert not g.half(rows+16+5*56+4) and not g.half(rows+16+6*56+4)
    assert tick(buttons=0x120) == 0x8001
    g.run(CHANGE_ACTION, p, 64, 1, 0)
    assert tick(11) == 1 and g.half(p+9478) == 64
    idle()
    print('Private action IDs, motion, timed HDP hits, hitstop, combo, recovery and interruption passed')

    # GU's status widget receives one private bar at the second slot offset.
    status = 0x64571C
    widget, layout, table, sharp, root, node, parts, front, back = [
        g.alloc(n) for n in (244, 688, 80, 228, 228, 228, 12, 228, 228)]
    g.put(widget+36, layout)
    g.put(layout+248, table)
    g.put(layout+664, 20)
    g.put(table+5*4, sharp)
    g.put(table+10*4, root)
    g.put(root+84, 3)
    g.put(table+18*4, node)
    g.put(node+212, 5)
    g.put(node+216, parts)
    for i, poly in enumerate((front, back), 1):
        g.put(parts+i*4, poly)
        g.put(poly, 0x178fc48)
    bars = {}
    g.stub(g.originals[status], lambda *_: 31)
    g.stub(0x666380, lambda *_: 1)
    g.stub(0x54501C, lambda *_: 18)
    g.stub(0xA38FFC, lambda *_: 3)
    g.stub(0x545BCC, lambda _, i, xy, _2: bars.update(pos=struct.unpack('<2f', g.cpu.mem_read(xy, 8))))
    g.stub(0x545D60, lambda *_: 0)
    g.stub(0xA4E214, lambda poly, size, *_: bars.update({poly: struct.unpack('<f', g.cpu.mem_read(size, 4))[0]}))
    g.stub(0xA4E074, lambda *_: 0)

    def meter():
        bars.clear()
        assert g.run(status, widget) == 31 and bars['pos'] == (75., 3.)
        return bars[front]

    def ready():
        return g.run(ART_READY, p, 1)

    network = g.get(0x18843F0)
    assert tick(buttons=0x120) == 0x8001
    g.cpu.mem_write(network+1598, b'\x01')
    assert tick(10) == 0 and tick(buttons=0x120) == 0
    g.run(CHANGE_ACTION, p, 16, 0x8001, 0)
    assert g.half(p+9482) == 0
    g.run(GAUGE, p, 100)
    assert not ready() and tick(art=2) == 0 and g.get(p+5180) == 2
    g.cpu.mem_write(network+1598, b'\x00')
    assert not ready()
    g.put(p+5172, 64)
    assert tick(buttons=0x120) == 0  # item picker owns input
    g.put(p+5172, 0)
    g.run(GAUGE, remote, 100)
    g.put(p+5068, 0)
    g.run(GAUGE, p, 100)
    g.put(p+5068, 1)
    g.run(GAUGE, p, 99)
    assert not ready() and tick(art=2) == 0 and 15 < meter() < 16
    g.run(GAUGE, p, 1)
    assert g.half(p+10072) == 200 and g.half(p+10074) == 0  # native gauge only for retail ID 1
    assert ready() and meter() == 16 and not g.run(ART_READY, remote, 1) and not g.run(ART_READY, p, 0)
    assert tick(buttons=0x120, art=1) == 0 and g.get(p+5180) == 1  # native command preserved
    g.put(p+3844+5*4, 0)
    assert tick(art=2) == 0 and ready()  # missing resource, no spend
    g.put(p+3844+5*4, stock)
    g.put(rows+8, 6)  # second HDP template is missing
    assert tick(art=2) == 0 and ready()
    g.put(rows+8, 7)
    assert tick(art=2) == 0x8003 and not ready() and g.half(p+1204) == 0x56f
    assert meter() == 0
    assert tick(12) == 0x8003 and g.half(hit+56) == 55
    assert tick(32) == 0x8003 and g.half(hit+56) == 120
    assert g.cpu.mem_read(hit+108, 1) == b'\x05' and g.cpu.mem_read(hit+86, 1) == b'\x0c'
    assert tick(60) == 0
    assert tick(art=2) == 0
    g.run(GAUGE, p, 120)
    assert g.half(p+10072) == 300 and g.run(ART_READY, p, 0)
    assert tick(buttons=0x120) == 0x8001 and tick(19, art=2) == 0x8001 and ready()
    g.put(p+10068, 1)
    assert tick(20) == 0x8003 and not ready() and g.get(p+10068) == 3
    assert tick(60) == 0
    g.run(GAUGE, p, 100)
    assert ready()
    select_character(g, 0)
    assert not ready()
    print('Offline gate, charge/HUD, retail input, missing resources, art cost, multi-hit, cancel, queue and reset passed')

    # Another style shares the gauge hook, not the IDs, charge or selected slots.
    send(json.dumps({'styles': [{
        'id': 60004, 'weapon': 0, 'controller': 'stock', 'name': 'Alternate', 'details': '', 'art_slots': 3,
        'motion_banks': [r'player\mot\extra'],
        'moves': [{'id': 0, 'motion': 8002, 'start': 2, 'end': 20, 'replace': 19, 'next': 255},
                  {'id': 255, 'motion': 5102, 'end': 25}] +
                 [{'id': i, 'motion': 5102, 'end': 10} for i in (1, 2, 3)],
        'hunter_arts': [dict(id=art, name=str(art), cost=i*10, move_id=i)
                        for i, art in enumerate((191, 1001, 65535), 1)]}]}).encode())
    g.files[SAVE] = character_save({0: 60004})
    select_character(g, 0)
    assert tick() == 0  # retire the previous controller before GU requests its first action
    g.put(eq+576, 0)
    open_box()
    assert row() == 6 and press(A) == 2 and press(A) == 5
    for i, art in enumerate((191, 1001, 65535)):
        g.run(0x557D90, ui+12, i)
        assert press(0x20) == 5 and labels[info, 2, 2] == str(art)
    assert press(B) == 1
    g.run(GAUGE, p, 20)
    assert [g.run(ART_READY, p, i) for i in range(3)] == [1, 1, 0]
    assert tick(art=1) == 0x8001 and tick(10) == 0
    assert [g.run(ART_READY, p, i) for i in range(3)] == [0, 1, 0]
    g.run(GAUGE, p, 10)
    assert tick(art=3) == 0x8003 and tick(10) == 0
    assert [g.run(ART_READY, p, i) for i in range(3)] == [1, 1, 0]
    print('Three custom slots, unique selection, independent costs and shared gauge hook passed')
    g.cpu.mem_write(network+1598, b'\x01')
    g.run(CHANGE_ACTION, p, 16, 19, 0)
    assert g.half(p+9482) == 19  # no private replacement in a network session
    g.cpu.mem_write(network+1598, b'\x00')
    idle()
    for female in (0, 1):
        g.cpu.mem_write(eq+1240, bytes([female]))
        g.run(CHANGE_ACTION, p, 16, 19, 0)
        assert tick() == 0x8000 and g.half(p+1204) == 0xf02 + 128*female
        assert g.get(p+3844+15*4) == extra
        assert tick(20) == 0x80ff and g.half(p+1204) == 0x566
        assert tick(25) == 0
    g.run(CHANGE_ACTION, p, 16, 20, 0)
    assert g.half(p+9482) == 20
    print('Private bank, model variant, native replacement, auto chain and stock fallback passed')


def trade(g):
    api = api_for(g, b'mhgu::WeaponRegistryV9', b'WPN9')
    manager = g.alloc(40032)
    g.put(0x1885B58, manager)
    local = manager + 124
    g.stub(0x276278, lambda *_: 0)
    g.stub(0x275A30, lambda *_: local)
    g.put(local+28, 7 | (1 << 16))
    g.put(0x188C670, g.alloc(27704))
    wallet = g.get(0x1897F78)
    g.put(wallet+36, 5000)
    pouch, box, _ = setup_items(g)
    g.stub(0xB84114, lambda *_: 0)
    out = g.alloc(8)
    for smith in (False, True):
        menu = Facility(g, smith)
        menu.connect()
        g.run(0x557D90, menu.cursor, 0)
        menu.press(0x1000)
        menu.press(A)

        assert menu.rows[0] == 'Workshop Edge'
        assert menu.rows[1] == 'Icon' and g.half(menu.header+16+24+4) == 201
        menu.press(A)
        menu.press(A)
        assert g.run(g.get(api+16), 2+int(smith), out) and g.half(out+4) == 31001
        menu.answer_equip(False)
        menu.press(B)
    assert g.get(wallet+36) < 5000 and g.half(pouch+28)+g.half(box+28) == 4
    menu.press(B)
    menu.open_upgrades()
    # Locked branch until the first instance reaches level 2.
    branch = menu.owner+11952
    assert (g.half(branch+6), g.half(branch+10), g.half(branch+12)) == (0x82, 2, 31002)
    before = g.get(wallet+36)
    for key in (A, A, A, 0):
        menu.press(key)
    assert g.run(g.get(api+16), 1, out) and (g.half(out+4), g.half(out+6)) == (31001, 1)
    assert g.get(wallet+36) < before and not g.get(pouch+30) and not g.get(box+30)
    for _ in range(6):
        if g.cpu.mem_read(menu.owner+4, 2) == bytes([7, 1]):
            break
        menu.press(B)
    g.put(box+34, (1 << 16) | 102)
    entries = g.get(g.get(0x18583A8)+28)
    g.cpu.mem_write(g.get(entries+108)+56*102+14, b'\x63')
    menu.press(A)
    assert g.half(branch+6) == 2
    assert g.half(menu.owner+10454) == 31002
    before = g.get(wallet+36)
    for key in (A, A, 0):
        menu.press(key)
    assert g.run(g.get(api+16), 1, out) and (g.half(out+4), g.half(out+6)) == (31002, 0)
    assert g.run(g.get(api+16), 2, out) and g.half(out+4) == 31001
    assert g.get(wallet+36) < before and not g.get(box+34)
    print('Shop, forge, upgrade, derivation, material and price deductions, sibling ID and private icon passed')


def grid(g):
    from verify_equipment_box import EquipmentGame
    from unicorn.arm_const import UC_ARM_REG_SP
    g.box, g.owner = g.alloc(0x40000), g.alloc(5000)
    g.put(0x1856FE8, g.box)
    g.put(g.owner+88, 2)
    g.put(g.owner+132, 4)
    g.stub(0xDDD48, lambda *_: 0)
    g.stub(0x525878, lambda *_: 0)
    g.stub(0x276278, lambda *_: 0)
    g.put(g.box+32, 7 | (1 << 16))
    doc = json.loads(character_save({}, equipment=31003))
    doc['data']['equipment_box']['positions'] = {'1': 1999}
    g.files[SAVE] = json.dumps(doc).encode()
    select_character(g, 0)
    record = EquipmentGame.in_grid(g, 0x14394C, 0, 19, 99)
    assert g.half(record+4) == 7
    owner = g.alloc(1024)
    g.stub(g.originals[0x72C7E0], lambda *_: 1)
    assert EquipmentGame.in_grid(g, 0x72C7E0, record, 0, first=owner)
    assert g.half(owner+894) == 201 and g.string(g.get(owner+900)) == 'Icon'
    drawn = []
    g.stub(0x56E6A8, lambda *args: drawn.append(g.get(g.cpu.reg_read(UC_ARM_REG_SP))))
    g.stub(0x56E6FC, lambda *_: 0)
    EquipmentGame.in_grid(g, 0x56EA38, 12, 101, record, 0, 0, first=owner)
    assert drawn == [201], drawn
    print('Box record and socket management header retain icon slot 201')


if __name__ == '__main__':
    path = Path(sys.argv[3])
    import verify_style, verify_menu, verify_trade
    verify_style.api_for = verify_menu.api_for = verify_trade.api_for = api_for
    image = (ROOT / 'research/mhgu/main.elf').read_bytes()
    baseline = None
    for backend in ('lua', 'native', 'wasm'):
        files = [path / f'bridge-{backend}-{kind}.json' for kind in ('demo', 'rows')]
        batches = [f.read_bytes() for f in files]
        parsed = list(map(json.loads, batches))
        if baseline is None:
            baseline = parsed
        assert parsed == baseline, backend
        print(f'-- {backend} --')
        game, send = start(image, batches)
        tables(game, send)
        styles(game)
        custom_moves(*start(image, batches))
        trade(start(image, batches, 31001)[0])
        grid(start(image, batches)[0])
