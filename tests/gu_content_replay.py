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
    g.inline_hooks.update(EQUIPMENT_HOOKS, HOOKS, [0x3B9B60, 0x3B9CCC, PAD])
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
        0x227BA8,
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
        trade(start(image, batches, 31001)[0])
        grid(start(image, batches)[0])
