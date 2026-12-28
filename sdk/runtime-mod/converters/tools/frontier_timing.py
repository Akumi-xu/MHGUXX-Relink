"""Frontier authored frames. Controller, replay, equipment and table clocks stay distinct."""
import json
import re
import struct

from .frontier_quest import read_archive


# Pinned mhgu-mods controller literals only. Never evaluate or run plugin source.
def _magnet(text):
    events = []
    for arm, rows in re.findall(r"(?m)^        (\(.*?\)) => &\[([^;]*?)\],\n", text):
        for states, clip in re.findall(r"\(([\d |]+), (\d+)\)", arm):
            for row in rows.strip().rstrip(',').splitlines():
                m = re.fullmatch(r"\((\d+), (\w+), (\w+)(?:\(([\d, ]+)\))?, (\d+), (\[.*\])\)", row.strip().rstrip(','))
                if not m:
                    raise ValueError(f"unknown magnet spike event: {row}")
                frame, audience, kind, args, node, xyz = m.groups()
                event = dict(clip=int(clip), states=list(map(int, states.split('|'))), frame=int(frame),
                             clock="pose", audience=audience, kind=kind, node=int(node), offset=json.loads(xyz))
                if kind in ('World', 'Joint'):
                    event['bank'], event['selector'] = map(int, args.split(','))
                elif kind == 'Part':
                    event.update(bank=4037, selector=int(args))
                elif kind == 'Mark':
                    event.update(bank=4037, selector=7)
                elif kind == 'Sound':
                    event['cue'] = int(args)
                if kind in ('Part', 'Line', 'Mark'):
                    event['marked_distance_gt'] = 500 if kind == 'Line' else 1
                events.append(event)
    return events


def _axe(text):
    # Keep guards symbolically, not a Cartesian product of equipment, tier, state and local player.
    events, stack = [], []
    text = text[text.index('    match clip {') + len('    match clip {'):text.index('        _ => {}')]
    text = re.sub(r'//[^\n]*', '', text)
    text = re.sub(r'v\.\w+\(\n.*?\);', lambda m: ' '.join(m[0].split()), text, flags=re.S)
    for row in map(str.strip, text.splitlines()):
        if not row:
            continue
        if row == '}':
            stack.pop()
        elif m := re.fullmatch(r'([\d |]+) => \{', row):
            stack.append(dict(clips=list(map(int, m[1].split('|')))))
        elif row.startswith('if '):
            gate = stack[-1].copy()
            for cond in row[3:-2].split(' && '):
                if m := re.fullmatch(r'v\.(crossed|swing_window\.contains)\(&?(\d+)\.0?\)', cond):
                    gate.update(clock='crossed' if m[1] == 'crossed' else 'motion', frame=int(m[2]))
                elif cond == 'monster_guard':
                    gate['states'] = [90, 92]
                elif cond == 'unlocked':
                    gate['unlocked'] = True
                elif cond.startswith('state == '):
                    gate['states'] = [int(cond[9:])]
                elif cond.startswith('tier '):
                    gate['tiers'] = {'>= 2':[2, 3], '< 3':[1, 2], '== 1':[1], '== 2':[2], '== 3':[3]}[cond[5:]]
                else:
                    raise ValueError(f'unknown axe guard: {cond}')
            stack.append(gate)
        elif m := re.fullmatch(r'v\.(\w+)\((.*)\);', row):
            gate = stack[-1].copy()
            clips = gate.pop('clips')
            kind, args = m.groups()
            args = re.sub(r'\[0\.0?; 3\]', '[0,0,0]', args.rstrip(' ,'))
            args = re.sub(r'Some\(([^)]+)\)', lambda value: str(int(value[1], 0)), args)
            args = re.sub(r'Lifetime::(\w+)', r'"\1"', args).replace('v.phial.bank', '"phial"')
            args = re.sub(r'v.phial.accent\((\d+)\)', r'"accent\1"', args)
            values = json.loads('[' + args + ']')
            fields = {'sound': 'channel cue', 'ground': 'selector offset', 'swing': 'bank selector offset pitch_roll scale',
                      'joint': 'bank selector node offset life', 'pose': 'bank selector node offset life',
                      'rotated_pose': 'bank selector node offset life yaw'}[kind]
            gate.update(zip(fields.split(), values, strict=True))
            events.extend(dict(clip=clip, kind=kind, **gate) for clip in clips)
        else:
            raise ValueError(f'unknown axe timeline row: {row}')
    if stack:
        raise ValueError('unbalanced axe timeline')
    return events


def _shock(text, fx):
    # Both sequences sample world points on the request clock, not the hunter's clip.
    routes = dict(re.findall(r'(?m)^    (\w+) = (\d+),$', fx))
    events = []
    for name, request, count in [('ENHANCED', 15, 10), ('ORDINARY', 16, 6)]:
        rows = text.split(f'const {name}: &[TimedEvent] = &[', 1)[1].split('];', 1)[0]
        pattern = (r'\(\s*(\d+)\.,\s*\[([\d., -]+)\],\s*Event::(\w+)\('
                   r'(?:(\d+), )?(?:None|(?:Some\()?Route::(\w+)\)?)\),?\s*\),')
        entries = re.findall(pattern, rows)
        if len(entries) != count or re.sub(pattern, '', rows).strip():
            raise ValueError(f'incomplete magnet spike request {request}')
        for frame, offset, kind, hit, route in entries:
            event = dict(request=request, frame=int(frame), kind=kind, offset=list(map(float, offset.split(','))))
            if hit:
                event['pulse'] = int(hit)
            if route:
                event['route'] = int(routes[route])
            events.append(event)
    return events


def build_controllers(plugins):
    result = {}
    for bank, path, parse in [('frontier_ms', 'magnet-spike/src/native_media/rows.rs', _magnet),
                              ('frontier_sa', 'switch-axe-extreme/src/fx/timeline.rs', _axe)]:
        events = parse((plugins / path).read_text(encoding='utf-8'))
        if len(events) != {'frontier_ms': 91, 'frontier_sa': 179}[bank] or any(
                'frame' not in e or not 1000 <= e['clip'] < 1500 for e in events):
            raise ValueError(f'invalid controller: {path}')
        result[bank] = dict(controller=events, scene=[])
    ms = plugins / 'magnet-spike/src'
    result['frontier_ms']['scene'] = _shock((ms/'shock.rs').read_text(encoding='utf-8'),
                                           (ms/'fx.rs').read_text(encoding='utf-8'))
    return result


def _native(bank, events, scene, gates, selectors):
    if bank == 'frontier_ms':
        # Entering 1082 queues the rear impact even while blending. Flight uses action time.
        for state, request in [(161,16), (162,15)]:
            events.append(dict(clip=1082, states=[state], frame=56, clock='entry', kind='rear_impact', request=request))
        for clip, states, landing in [(1472,[58,61,62],65), (1460,[68,71,72],75)]:
            gates.append(dict(states=states, step=0, clock='entry', frame=0, kind='attraction', request='Launch',
                              offset=[30,0,-20] if clip == 1472 else [20,0,140]))
            gates.append(dict(states=states, clip=clip, clock='action', frame=34, kind='flight', landing=landing))
        gates.append(dict(clip=1442, states=[99], frame=154, clock='pose', kind='bind_exit',
                          requires='no_target', target=100, also_on_lost_target=True))
        # battle.rs / peer.rs check eligibility separately. The contact delay runs from effect birth.
        for audience, frame, arm in [('Local',184,[43]), ('Peer',164,[44,43])]:
            gates.append(dict(clip=1488, states=[105,157], step=0, frame=frame, clock='pose', kind='bind_finisher',
                              audience=audience, arm_events=arm, requires='pending_and_owner', family=121, row=8))
        # Additional requests from native_media::advance. Age is relative to each request.
        scene.append(dict(request='Launch', frame=2, bank=4037, selector=3, joint=8))
        scene.append(dict(request='Line', frame=0, every=4, bank=4037, selector=0,
                          distance_start=300, distance_step=220, max_index=254))
        for i, (x,z) in enumerate([(-80,350), (70,450), (-20,600)]):
            scene.append(dict(request='AdvancingImpact', frame=6*i, bank=4037, selector=94,
                              offset=[x,0,z], family=121, row=10))
        for i in (1,2,3):
            scene.append(dict(request='Charge', frame=8*i, bank=4037, selector=21, joint=8, offset=[0,0,40*i]))
        for frame, key, x, z in [(0,50,-40,-120), (0,50,-190,-50), (2,50,-180,110), (6,50,-80,270), (8,51,150,260)]:
            scene.append(dict(request='Impact', frame=frame, bank=4038, selector=key, offset=[x,0,z]))
        for e in scene:
            if e.get('kind') == 'Hit':
                e.update(family=121, row=12)
            elif e.get('kind') == 'Opening':
                e['cues'] = [23,5]
            if 'bank' in e:
                e['route'] = selectors[e['bank'], e['selector']]
    else:
        # charged_swing is separate from fx/timeline.rs. The head after wrap uses the new phase.
        for clip in (1065, 1068, 1490, 1498):
            sword = clip in (1065, 1068)
            for frame in ((24,) if clip == 1068 else (24, 54)):
                events.append(dict(clip=clip, frame=frame, clock='crossed', kind='charged_swing',
                                   phase='fixed_false' if clip == 1068 else 'previous_or_wrapped_head',
                                   bank='phial', selector=31 if sword else 13))
                if sword:
                    events.append(dict(clip=clip, frame=frame, clock='crossed', kind='charged_accent',
                                       bank='phial', selector=27 if frame == 24 else 26))
        for clip, start, end in [(1423,22,126), (1455,114,216), (1456,88,124)]:
            events.append(dict(clip=clip, frame=start, end_exclusive=end, clock='pose', kind='ground',
                               scene_tick_period=4, selector=17, offset=[0,0,-40]))
        # Periodic checks use the shared 30 Hz scene tick. Sound has its own cooldown in GU frames.
        for clip, start, end in [(1414,68,84), (1456,100,142)]:
            events.append(dict(clip=clip, frame=start, end_exclusive=end, kind='cartridge', clock='pose',
                               requires='not_tracked', route=len(selectors)+3, node=18, offset=[-9,-3,0]))
        events.append(dict(clip=1440, frame=0, clock='first_visible', kind='transform', unlocked=True, channel=0, cue=26))
        for tier in (1,2,3):
            if tier > 1:
                events.append(dict(clip=1455, frame=60, clock='pose', kind='tier_up', tiers=[tier],
                                   requires='tier_increased', bank=4014, selector=17+tier, node=21))
            events.append(dict(clip=1455, frame=114, end_exclusive=216, clock='pose', kind='discharge_glow',
                               tiers=[tier], scene_tick_period=5 if tier == 1 else 4, bank='phial', selector=3+tier,
                               node=21, offset=[-20,0,40]))
        for clip in (1055,1479):
            events.append(dict(clip=clip, frame=34, clock='pose', kind='sprint_accent', bank=4013, selector='accent0',
                               scene_tick_period=27, node=21, offset=[0,0,60]))
            events.append(dict(clip=clip, frame=34, clock='pose', kind='sprint_glow', bank='phial', selector=25,
                               scene_tick_period=5, node=21, offset=[0,0,40], yaw=-32768))
        for clip in (1447,1448):
            events.append(dict(clip=clip, frame=50, clock='pose', kind='hold', bank='phial', selector=20,
                               scene_tick_period=8, node=21, offset=[0,0,20]))
        for clips, start, end, cue, delay in [([1455],114,216,28,40), ([1055,1479],22,None,20,30),
                                               ([1447,1448],10,40,21,30), ([1447,1448],40,None,22,30)]:
            for clip in clips:
                events.append(dict(clip=clip, frame=start, end_exclusive=end, clock='pose', kind='sound',
                                   channel=0, cue=cue, shared_cooldown=delay))
    for e in events:
        if bank == 'frontier_ms' and e['states'][0] in (58, 61, 62, 68, 71, 72):
            # The attraction cursor is shared across clips; do not restart at the coast pose.
            e['shared_cursor'] = True
        if e['kind'] == 'LateralImpact':
            e['request_by_state'] = {s: 15 if s in (159,160) else 16 for s in e['states']}
        elif e['kind'] in ('AdvancingImpact', 'Line', 'Shock'):
            e['request'] = 'Impact' if e['kind'] == 'Shock' else e['kind']
        elif e['kind'] == 'Counter':
            e.update(family=121, row_by_state={57:5,76:6,77:7}, initial_distance=100, travel_per_tick=40)
        if e['kind'] == 'ground':
            e['routes'] = [selectors[b, e['selector']] for b in (4035, 4036)]
        elif e.get('bank') == 'phial':
            e['routes'] = [selectors[b, e['selector']] for b in range(4016, 4020)]
        elif isinstance(e.get('selector'), str):
            k = int(e['selector'].removeprefix('accent'))
            ids = [16, 17, 18, 19] if k == 4 else [k, k+4, k+8, k+12]
            e['routes'] = [selectors[e['bank'], i] for i in ids]
        elif 'bank' in e:
            e['route'] = selectors[e['bank'], e['selector']]


def _handoffs(bank):
    # w13w source joints from magnet-spike/tests/verify_swing_frames.py::handoff_frames,
    # not GU LMT masks. Hold the outgoing key through fractional samples just before the cut.
    if bank == 'frontier_ms':
        cuts = [(1003,74,8,2), (1005,84,8,2), (1008,19,8,2), (1009,40,8,2), (1016,12,8,12),
                (1016,54,12,8), (1023,18,2,8), (1035,103,12,8), (1043,11,8,12), (1043,140,12,8),
                (1061,9,12,8), (1081,109,12,8), (1083,28,12,8), (1402,13,12,8), (1406,31,8,12),
                (1416,26,12,8), (1417,20,12,8), (1440,24,2,8), (1446,21,8,12), (1462,30,8,2),
                (1463,38,8,2), (1467,21,12,8), (1468,33,8,12), (1470,10,12,8)]
        for clip, frame, old, new in cuts:
            yield dict(clip=clip, frame=frame, from_joint=old, to_joint=new, hold_sample=frame-1,
                       source='verify_swing_frames.py', clock='pose')
        # socket() is known even when either archive has a null slot. Never substitute w12:1441.
        yield dict(clip=1441, frame=22, from_joint=2, to_joint=8, requires='blend <= 0',
                   hunter_groups=[4,5], weapon_group=4, slot=41, source='motion.rs::socket', clock='pose')
        for frame, old, new in [(21,2,8), (340,8,2)]:
            yield dict(clip=1018, frame=frame, from_joint=old, to_joint=new, source='motion.rs::socket', clock='socket')
    elif bank == 'frontier_tf':
        # tonfa/motion.rs::on_back evaluates each hand separately, including during sharpening.
        for clip, primary, offhand, back in [(1002,10,10,False), (1003,38,66,True), (1009,66,56,True),
                                             (1010,68,56,True), (1209,12,20,False), (1209,246,254,True),
                                             (1210,12,20,False), (1210,332,340,True)]:
            for hand, frame in [('primary',primary), ('offhand',offhand)]:
                yield dict(clip=clip, frame=frame, clock='socket', hand=hand, on_back=back, source='motion.rs::on_back')


# Upstream fx.rs callbacks, alongside specific observations from each plugin's verify_* replays.
# Observations do not imply the missing fields of an 18-byte motion_fx row.
def triggers(bank, path, count, selectors, full=False):
    events, scene, probes, gates = [], [], [], []
    if bank in ('frontier_ms', 'frontier_sa'):
        compiled = json.loads(read_archive(path / 'controller.json', 1))
        events, scene = compiled['controller'], compiled['scene']
        if (len(events), len(scene)) != ((91, 16) if bank == 'frontier_ms' else (179, 0)):
            raise ValueError('incomplete weapon controller')
        _native(bank, events, scene, gates, selectors)
    if bank in ('frontier_tf', 'frontier_ms'):
        clip, first = (1210, count-27) if bank == 'frontier_tf' else (1018, count-3)
        for frame in (100, 146, 192, 240, 274):
            events.append(dict(clip=clip, frame=frame, clock='motion', kind='sharpen', route=first+(frame == 274)))
    if bank == 'frontier_ms':
        # Recognition can arrive a few polls after the original press.
        probes.append(dict(states=[0], frame=105, end_exclusive=106, kind='last_press', button='X', target=3))
        for state, press, execute, target in [(11,44,72,97), (39,24,66,94)]:
            probes.append(dict(states=[state], frame=press, execute=execute, kind='bind_branch', target=target,
                               command=9, condition=1, buttons=['A','A+X','R+A+X']))
        for state, step, frame, speed in [(11,0,18,20), (11,0,58,-5), (11,0,68,0), (161,0,10,60), (161,1,68,0)]:
            probes.append(dict(states=[state], step=step, frame=frame,
                               kind='forward_speed', per_fz_tick=speed, source='docs/battle.md'))
        for frame, event in [(80,39), (164,44), (184,43)]:
            probes.append(dict(states=[105,157], clip=1488, frame=frame, kind='bind_event', event=event,
                               source='docs/battle.md'))
    elif bank == 'frontier_sa':
        for state, target in [(106,123), (107,124), (108,123), (152,128), (153,129), (154,128)]:
            probes.append(dict(states=[state], frame=18, execute=38, kind='hold_X', target=target))
        for strength, target in [(49,70), (50,153)]:
            probes.append(dict(states=[5], frame=56, kind='sword_X+A', stick_sample=strength, target=target))
        for state, frame in [(121,56), (116,24), (122,24), (125,14)]:
            probes.append(dict(states=[state], frame=frame, kind='charge_contact', source='verify_draw_attacks.py'))
    elif bank == 'frontier_tf':
        for clip in (1022, 1023):
            for node in (14, 18):
                events.append(dict(clip=clip, frame=8, clock='motion', kind='jump_ground', route=count-28,
                                   node=node, audience='Local'))
        for clip, frame, reach in [(1418, 42, 250), (1463, 30, 100)]:
            events.append(dict(clip=clip, frame=frame, clock='motion', kind='pierce', route=count-25, reach=reach, height=75))
        events.append(dict(clip=1463, frame=32, clock='motion', kind='descent', every=2, route=count-24,
                           delayed_route=count-23, scene_delay=2, requires='no_pending_descent', coalesce_in_sample=True))
        for clip, states, frames, period in [(1416, [46,59], [14,94,154], 50), (1403, [87], [0,30,64], 24),
                                            (1409, [94], [40,100,60], 50)]:
            for stage, frame in enumerate(frames):
                events.append(dict(clip=clip, states=states, frame=frame, cycle=int(clip == 1409 and stage == 2),
                                   clock='pose', kind='charge', stage=stage+1, route=count-5+stage*2,
                                   flash_route=count-6+stage*2 if stage else None, local_sound_period=period,
                                   local_cue=20 if stage == 2 else 19, local_start_cue=21 if stage else None))
        for hand, start, end in [('primary',22,288), ('offhand',12,300)]:
            for frame, slot in [(start,9), (end,15)]:
                events.append(dict(clip=1210, frame=frame, clock='pose', kind='piston', hand=hand, part_slot=slot))
        for i, slots in enumerate([[7], [8,18], [9,10,19,28], [14,22], [15,16,23,24,25,26]]):
            gates.append(dict(clock='part', frame=2, kind='piston_flash', part_slots=slots, route=count-12+i))
        for clip, frame in [(1417,48), (1407,26)]:
            events.append(dict(clip=clip, frame=frame, clock='pose', kind='ground_release', requires='release_pending'))
        gates.append(dict(states=[130,131,132], frame=0, clock='pose', kind='ground_release', requires='release_pending'))
        # flight.rs: use the state if the clip varies. Falling and landing are separate checks.
        for clip, frame in [(1435,36), (1436,40), (1437,46)]:
            gates.append(dict(states=[52,53,54], clip=clip, frame=frame, clock='pose', kind='resume_fall'))
        gates.extend([
            dict(states=[34], clip=1448, frame=20, clock='pose', kind='kick_bounce', requires='rebound'),
            dict(states=[9], frame=22, clock='pose', kind='landing', requires='landed', target=13),
            dict(states=[9], frame=26, clock='pose', kind='pierce_acceleration'),
            dict(states=[11,12,23], frame=52, clock='pose', kind='end_launch', except_clip=1445),
            dict(states=[145,146,147,148], frame=42, clock='restart', kind='steep_descent'),
            dict(states=[149,150,151,152], frame=28, clock='pose', kind='resume_fall'),
        ])
        # Scene timers retain a partial two-frame tick, not unused complete ticks.
        scene.append(dict(request='EvadeBonus', frame=0, nodes=[14,18], route=count-19))
        scene.append(dict(request='EvadeBonus', frame=8, every=8, nodes=[14,18], route=count-18,
                          requires='bonus_active', carry_modulo=2))
        for tier, period in [(1,8), (2,8), (3,6)]:
            scene.append(dict(request='Dance', states=[57,58,*range(118,127),137,138], reset_states=[57,137,138],
                              frame=period, every=period, tier=tier, carry_modulo=2, nodes=[14,18],
                              route=count-23+tier, requires='tier_active_and_not_finished', shared_cursor=True))
        # verify_port.py identifies the bank and root, not the individual selectors.
        probes = [dict(clip=c, frame=f, bank=4012, node=0) for c in range(1028, 1032) for f in (6, 12)]
        probes.append(dict(clip=1429, frame=38, bank=4012, states=[58], type=6))
        for state, clip in [(5,1418), (9,1463)]:
            probes.append(dict(states=[state], clip=clip, frame=2, sampled_at=4, kind='pierce_rings',
                               bank=4010, selectors=[12,13]))
        probes.extend([dict(states=[5], clip=1418, frame=42, kind='sound', channel='blade', cue=11),
                       dict(states=[5], clip=1418, frame=44, kind='contact_sample', rows=[12,14]),
                       dict(states=[80], frame=36, kind='forward_R+Y', target=136, source='docs/implementation.md'),
                       dict(states=[136], clip=1430, frame=6, kind='entry', event=14, event_frame=0,
                            value=7, source='docs/implementation.md')])
    elif bank == 'frontier_gs':
        events.append(dict(clip=1449, frame=50, clock='reached', kind='uppercut', route=3, joint=0, pad=2))
        for clip, frame, dry in [(1449,50,5), (1450,70,6)]:
            events.append(dict(clip=clip, frame=frame, clock='reached', kind='uppercut_ground', routes=[dry,16]))
        for frame, route in [(90,19), (90,20), (92,21), (100,7), (108,7)]:
            events.append(dict(clip=1476, frame=frame, clock='crossed', kind='guard_counter', route=route,
                               coalesce_in_sample=route == 7))
        probes = [dict(clip=c, frame=f, bank=b, selector=i, source='docs/implementation.md') for c,f,b,i in
                  [(1469,50,4022,15), (1469,54,4035,14), (1474,2,4022,17), (1474,2,4035,15)]]
        probes.extend(dict(clip=1476, frame=f, kind='guard_blade', route=23, joint=8, offset=[10,0,50])
                      for f in (18,42,68))
        probes.extend([dict(clip=1476, frame=86, kind='guard_contact', row=247, duration=20),
                       dict(clip=1406, frame=52, kind='sweep_contact', row=2, duration=14),
                       dict(clip=1406, frame=100, kind='X+A', requires='monster_hit', target_clip=1441)])
    elif bank == 'frontier_gl':
        # hunter_fx::motion_fx appends this non-table callback to a full export itself.
        if not full:
            events.append(dict(clip=1447, frame=40, clock='motion', kind='guard_flash', bank=4006, selector=3,
                               node=14, mode=0, offset=[0,75,10], route=73))
        events.extend(dict(clip=1427, frame=100, cycle=i, clock='reached', kind='ignition_blade',
                           start_sound=i == 0) for i in (0, 1))
        for state, clip, frame in [(3,1407,42), (37,1442,22), (38,1441,22), (47,1437,32), (49,1460,32)]:
            events.append(dict(states=[state], clip=clip, step=0, frame=frame, clock='reached',
                               kind='muzzle_charge' if state < 47 else 'first_chamber'))
        wyvern = [48,50,59,60,61,*range(87,106)]
        gates.extend([dict(states=wyvern, frame=2, clock='pose', kind='wyvern_fire'),
                      dict(states=wyvern, frame=44, clock='reached', kind='cooldown_steam'),
                      dict(states=[66], frame=8, clock='pose', kind='vent')])
        for key, target in [('X',9), ('A',14)]:
            probes.append(dict(states=[0], frame=36, end_exclusive=80, clock='press', kind='followup',
                               button=key, confirmation_polls=2, target=target))
        for clip in (1477,1480):
            probes.append(dict(clip=clip, frame=32, kind='forward_explosion', bank=4027, selector=22, route=15))
        probes.extend([dict(states=[4], clip=1406, frame=54, start=10, kind='followup', button='X', target=21),
                       dict(states=[75], clip=1483, frame=6, kind='armour_sound', channel=5, source='docs/implementation.md'),
                       dict(states=[75], clip=1405, frame=26, start=20, kind='voice_or_silence', source='docs/implementation.md')])
    elif bank == 'frontier_sns':
        gates.extend([dict(kind='evade_buffer', frame=10, end_exclusive=48, clock='pose', requires='evading'),
                      dict(kind='evade_followup', frame=24, clock='action', requires='roll_branch'),
                      dict(kind='sprint_followup', states=[53], clip=1448, frame=30, clock='pose', targets=[36,42,1])])
        for clip, end in enumerate((16,12,14,20), 1465):
            gates.append(dict(kind='shield_advance', states=[47,48,49,50], clip=clip, frame=0,
                              end_exclusive=end, clock='root', source_clip=clip-11))
        probes = [dict(clip=1447, frame=f, bank=b, selector=i) for f,b,i in
                  [(14,4020,0), (22,4020,0), (30,4020,0), (58,4020,4), (58,4020,9), (58,4035,3), (58,4020,5)]]
        probes.extend([dict(clip=1447, frame=54, bank=4035, selector=2, surface='dry'),
                       dict(clip=1447, frame=54, bank=4036, selector=2, surface='wet'),
                       dict(states=[38,39], frame=10, bank=4020, selector=17, mode=0),
                       dict(states=[37], frame=10, bank=4020, selector=17, mode=3),
                       dict(states=[42], frame=20, bank=4020, selector=18, mode=0, type=6),
                       dict(states=[43], frame=24, bank=4020, selector=11, mode=0, type=6, node=0)])
        for state, clip, frame, part, row, duration in [(35,1429,32,'blade',131,10), (12,1417,18,'blade',100,6),
                                                        (10,1437,4,'shield',179,14), (10,1437,28,'blade',22,6)]:
            probes.append(dict(states=[state], clip=clip, frame=frame, kind='contact_sample', part=part,
                               row=row, duration=duration, source='verify_contacts.py'))
    elif bank == 'frontier_db':
        gates.extend([dict(clip=1450, frame=50, clock='action', kind='leap', requires='aerial_motion'),
                      dict(clip=1445, frame=46, clock='action', kind='early_exit', requires='op3_until')])
        for clip, start, end in [(1426,0,16), (1427,0,28), (1428,0,28), (1429,0,30),
                                 (1445,4,20), (1446,4,20), (1447,4,20)]:
            gates.append(dict(clip=clip, frame=start, end_exclusive=end, kind='evade_travel',
                              clock='weapon_motion' if clip >= 1445 else 'common'))
        probes = [dict(clip=1444, states=[72], frame=f, type=3, bank=4021, selector=i, node=10) for f,i in [(22,2), (30,2), (56,3)]]
        probes.extend(dict(clip=c, frame=8, bank=4021, selector=1, node=10, mode=4) for c in (1445,1446))
        for mode, a in enumerate([4,8,8,72]):
            for key, state in [('X',0), ('A',a)]:
                probes.append(dict(states=[state], clip={0:1401,72:1444}.get(state,1411), frame=0, mode=mode,
                                   kind='stationary_open', button=key, blend=6 if state in (4,8) else 4,
                                   source='verify_draw_attacks.py'))
        for i, frame in enumerate((24,30,38,46,54)):
            probes.append(dict(states=[78], frame=frame, kind='aerial_contact', hand_slot=i%2,
                               hitstop_ticks=2, source='verify_draw_attacks.py'))
        for state, frame in [(40,12), (84,10)]:
            probes.append(dict(states=[state], clip=1426, frame=frame, kind='evade_contact', hand_slots=[0,1]))
        for state, clip, opening in [(21,1414,48), (21,1414,116), (56,1430,92), (56,1430,142)]:
            probes.append(dict(states=[state], clip=clip, frame=opening, kind='evade_cancel',
                               target_by_activation={68:36,69:83}))
        probes.append(dict(states=[21], clip=1414, frame=66, execute=122, kind='X+A', target=56))
    elif bank == 'frontier_ls':
        # instant.rs samples the path before the collision request, not at the FX frame.
        gates.extend([dict(clip=1451, states=[77], frame=26, clock='action', kind='sweep_sample', last_samples=[30,42]),
                      dict(clip=1451, states=[77], frame=46, clock='action', kind='sweep_strike', requires='world_contact'),
                      dict(clip=1448, frame=148, clock='action', kind='release_mark', requires='pending_mark',
                           also_on_clip_exit=True)])
        gates.extend([dict(states=[78], frame=8, end_exclusive=36, clock='action', kind='parry_success',
                           requires='guard_contact', monster_target=80, other_target=79, buffer_early=True),
                      dict(states=[85], clip=1409, frame=30, clock='pose', kind='sprint_followup', X=0, A=20),
                      dict(states=[47], frame=30, clock='action', kind='thrust_release', requires='thrust_released',
                           targets=[48,49,50], charged_targets=[51,52,53])])
        for states, start, end, route, joint in [([48,49,50],16,16,1,8), ([51,52,53],36,60,2,8), ([81],36,60,2,12)]:
            for frame in range(start, end+1, 2):
                events.append(dict(states=states, frame=frame, clock='reached', kind='thrust_pulse',
                                   requires='not_blending', route=route, joint=joint))
        for frame, kind in [(2,'dash_opening'), (18,'dash_strike'), (24,'dash_impact')]:
            gates.append(dict(states=[72], frame=frame, clock='reached', kind=kind, requires='dash_slash'))
        for frame in (24,54,84):
            events.append(dict(states=list(range(57,66)), clip=1437, frame=frame, clock='reached',
                               kind='discharge_chain', routes=[8,9,10], layers='chain_descending'))
        for frame, kind in [(122,'discharge_strike'), (128,'discharge_wave'), (136,'discharge_trail'), (180,'discharge_end')]:
            gates.append(dict(states=list(range(54,66)), clip=1437, frame=frame, clock='reached', kind=kind))
        # long-sword-extreme/tests/verify_port.py::release_motion_fx only observes five fields.
        probes = [dict(clip=1448, frame=f, type=k, bank=b, selector=i, node=n) for f,k,b,i,n in [
            (4,6,4023,2,10), (14,0,5,10,0), (14,6,4023,9,0), (28,0,5,10,0), (28,5,4035,6,0),
            (34,6,4023,18,10), (36,6,4023,8,10), (54,0,5,10,0), (54,5,4035,2,0), (56,6,4023,8,0), (60,6,4023,18,0)]]
        probes.extend(dict(states=[state], frame=f, kind='evade_cancel', rejected_at=f-1) for state,f in [(0,80),(4,38)])
        probes.extend(dict(states=[78], frame=f, kind='guard_close', bonus_frames=f-28, source='docs/implementation.md')
                      for f in (28,30,32))
    source = {'frontier_db':'verify_deflection.py', 'frontier_sns':'verify_particles.py',
              'frontier_gs':'verify_style.py', 'frontier_ms':'verify_inputs.py', 'frontier_sa':'verify_chains.py'}
    for probe in probes:
        probe.setdefault('source', source.get(bank, 'verify_port.py'))
    return dict(controller=events, gates=gates, scene=scene, handoffs=list(_handoffs(bank)), observations=probes)


def part_clocks(parts):
    if parts['source'] != 'w13w.mot' or parts['tracks'] != 11 or not parts['clips']:
        raise ValueError('invalid magnet spike part tracks')
    lengths = {}
    sizes = {0:85, 1:70, 2:25, 4:100}
    for row in parts['clips']:
        group, slot = row['group'], row['slot']
        if (not 0 <= slot < sizes.get(group, 0) or (group, slot) in lengths
                or not 0 < row['frames'] <= 4096 or not -1 <= row['loop'] < row['frames']):
            raise ValueError('invalid w13w slot')
        lengths[group, slot] = row['frames']
    return lengths


def private_steps(actions):
    # Opcode 2 names a state, not a motion; clips below 1000 are shared hunter motions.
    return [s for a in actions for s in a['steps'] if s['op'] != 2 and s['clip'] >= 1000]


def unused_handoffs(bank, actions, hunter_clips, parts):
    # Only 1441 has been cross-checked against socket(), both hunter banks and the part bank.
    if (bank != 'frontier_ms' or not parts or not any(g == 4 for g, _ in parts)
            or not any(1400 <= c < 1500 for c in hunter_clips) or 1441 in hunter_clips or (4,41) in parts):
        return []
    played = {s['clip'] for s in private_steps(actions)}
    if not played or 1441 in played:
        return []
    return [cut for cut in _handoffs(bank) if cut['clip'] == 1441]


def resolve_clocks(timing, bank, body, parts=None):
    events = timing['controller']
    if bank == 'frontier_sa' and 1498 in body:
        # crossed_frame is half-open and only restarts on a real wrap. No carry from 1498.
        lead = body[1498]
        for i, e in enumerate(events):
            if (e.get('clip') == 1498 and e['kind'] == 'charged_swing' and e['frame'] == 54
                    and lead['loop'] == -1 and e['frame'] >= lead['frames']):
                timing['unreachable'] = [dict(events.pop(i), reason='non_looping_lead', frames=lead['frames'])]
                break
    if bank != 'frontier_ms':
        return
    if parts:
        for cut in timing['handoffs']:
            key = divmod(cut['clip']-1000, 100)
            cut['weapon_frames'] = parts.get(key)
            cut['missing_weapon_clip'] = key not in parts
            if key in parts and cut['frame'] >= parts[key]:
                raise ValueError('magnet spike handoff outside weapon motion')
    if not body:
        return
    # Playback.next is an event index, not elapsed frames. Use the target row's offset;
    # the two wrists at frame 30 have the same kind but different selectors.
    def indices(clip, state):
        return [i for i, e in enumerate(events) if e.get('shared_cursor') and e['clip']==clip and state in e['states']]

    for state, opener, target, last, start in [(61,1069,1472,28,34), (62,1414,1472,10,10),
                                              (71,1079,1460,28,34), (72,1415,1460,10,10)]:
        if body.get(opener, {}).get('frames') != last+1 or body.get(target, {}).get('frames', 0) <= max(30,start):
            continue
        if 'actions' in timing:
            steps = next((a['steps'] for a in timing['actions'] if a['state']==state), [])
            if len(steps)<2 or (steps[0]['clip'], steps[1]['clip'], steps[1]['start']) != (opener, target, start):
                continue
        src, dst = indices(opener, state), indices(target, state)
        for rows in (src, dst):
            if [(events[i]['frame'], events[i]['kind'], events[i].get('selector')) for i in rows] != [
                    (10,'Part',5), (10,'Mark',7), (24,'Line',None), (30,'Part',1), (30,'Part',2)]:
                raise ValueError('inconsistent magnet spike shared cursor')
        for cursor, (i,j) in enumerate(zip(src, dst)):
            if events[i]['frame'] > last:
                events[i]['continuation'] = dict(state=state, clip=target, last=last, entry=start, cursor=cursor,
                    controller_index=j, first_unblended_frame=max(start, events[j]['frame']), source='verify_peer.py')


def equipment(lmt, slots, group):
    # GU LMT v67 group zero: active socket masks followed by one reset sample.
    for slot, offset in enumerate(slots):
        if not offset:
            continue
        frames, loop = struct.unpack_from('<Ii', lmt, offset+8)
        base, = struct.unpack_from('<I', lmt, offset+52)
        if not frames or not -1 <= loop < frames or not offset+64 <= base <= len(lmt)-72:
            raise ValueError('invalid hunter motion clock')
        *kinds, n, at = struct.unpack_from('<32HII', lmt, base)
        if not 1 <= n <= min(256, frames) or not base+72 <= at <= len(lmt)-8*n:
            raise ValueError('invalid equipment directory')
        runs, frame = [], 0
        for i in range(n):
            mask, length = struct.unpack_from('<II', lmt, at+i*8)
            active = [kind for bit, kind in enumerate(kinds) if mask & (1 << bit)]
            if not length or 0 in active or i == n-1 and (mask or n > 1 and length != 1):
                raise ValueError('invalid equipment event')
            if mask:
                runs.append(dict(frame=frame, duration=length, sockets=active))
            frame += length
        if frame != frames:
            raise ValueError('incomplete equipment timeline')
        row = dict(group=group, slot=slot, frames=frames, loop=loop, equipment=runs)
        if group != 'reload':
            row.update(clip=1000+100*int(group)+slot%128, female_override=slot>=128)
        yield row


WEAPONS = {  # mhfz-weapon-port::hunter::actions, not GU weapon IDs
    'frontier_gs': (0, 74, b'FGSA'), 'frontier_sns': (4, 53, b'FSNS'),
    'frontier_db': (6, 89, b'FDBA'), 'frontier_ls': (7, 85, b'FLSA'),
    'frontier_gl': (9, 82, b'FGLA'), 'frontier_tf': (11, 153, b'FTFA'),
    'frontier_sa': (12, 178, b'FSAA'), 'frontier_ms': (13, 165, b'FMSA'),
}
STATE_COUNTS = {magic: n for _, n, magic in WEAPONS.values()}


def program_header(magic):
    return struct.pack('<4sHH', magic, {b'FSAA': 5, b'FMSA': 8}.get(magic, 3), STATE_COUNTS[magic])


def magnet_parameters(data, at, states):
    # The end of the step/branch/event directory must meet MSFX exactly, not a tag within a row.
    if not data.startswith(b'MSFX', at) or at+8 > len(data):
        raise ValueError('missing MSFX contact table')
    count, = struct.unpack_from('<I', data, at+4)
    at += 8+40*count
    if count < 13 or not data.startswith(b'MSHT', at):
        raise ValueError('invalid MSFX or MSHT directory')
    at += 4
    for family, selectors in ((120,9), (121,14)):
        if not data.startswith(struct.pack('<HH', family, selectors), at):
            raise ValueError('invalid Magnet Spike shape bank')
        at += 4
        for _ in range(selectors):
            if at+2 > len(data):
                raise ValueError('truncated Magnet Spike shape')
            at += 2 + 40*struct.unpack_from('<H', data, at)[0]
    for tag, size in ((b'MSTR',2*states), (b'MSCT',states), (b'MSPR',83*2+states)):
        if not data.startswith(tag, at):
            raise ValueError('missing Magnet Spike action parameters')
        at += 4+size
    if at != len(data):
        raise ValueError('invalid Magnet Spike action length')


def table_clocks(data, bank, *, program=False):
    """Read FZ action gates and raw source tracks, independently of the SDT hit volumes.

    A validated target/assets program has the same state descriptors but no source FX/audio.
    """
    weapon, states, magic = WEAPONS[bank]
    if not program and (not data.startswith(b'mhf\x1a') or len(data) < 0x664):
        raise ValueError('expected plain mhfdat.bin')

    def word(at):
        if at + 4 > len(data):
            raise ValueError('short Frontier timing directory')
        return struct.unpack_from('<I', data, at)[0]

    def pointer(at):
        pos = word(at)
        if not minimum <= pos < len(data):
            raise ValueError('invalid Frontier timing pointer')
        return pos

    remaining = 65536
    def rows(at, fmt):
        nonlocal remaining, minimum
        n = word(at)
        if program and word(at+4) != (minimum if n else 0):
            raise ValueError('non-contiguous Frontier program directory')
        remaining -= n
        if not n:
            return ()
        start = pointer(at+4)
        end = start + struct.calcsize(fmt)*n
        if remaining < 0 or end > len(data):
            raise ValueError('invalid Frontier timing rows')
        if program:
            minimum = end
        return struct.iter_unpack(fmt, data[start:end])

    if program:
        base = 16
        minimum = base + 24*states + 4
        if (not data.startswith(program_header(magic)) or word(12) != minimum
                or data[minimum-4:minimum-2] != b'HZ' or word(8) > 65535):
            raise ValueError('wrong Frontier program directory')
        minimum += word(8)*40
        if minimum > len(data) or magic == b'FMSA' and not word(8):
            raise ValueError('short Frontier contact table')
    else:
        minimum = 0x664
        entry = pointer(0x614) + 8*weapon
        if word(entry) != states:
            raise ValueError('wrong Frontier action state count')
        base = pointer(entry+4)
    actions = []
    branch_fmt = '<3H' + 'HBb2H'*2 + 'H' + 'HBb2H'*2
    for state in range(states):
        at = base + 24*state
        steps = [dict(zip(('op','clip','start','blend','until','loops'), row)) for row in rows(at, '<6H')]
        branches = [dict(priority=r[0], condition=r[1], command=r[2], accept=r[3:8], close=r[8:13],
                         target=r[13], execute=r[14:19], expire=r[19:24]) for r in rows(at+8, branch_fmt)]
        events = [dict(gate=r[:5], event=r[5], value=r[6]) for r in rows(at+16, '<HBb4H')]
        if steps or branches or events:
            actions.append(dict(state=state, steps=steps, branches=branches, events=events))
    if not actions:
        raise ValueError('empty Frontier action clock')
    result = dict(actions=actions, gate_fields=['step','mode','blend','frame','cycle'])
    if program:
        if magic == b'FMSA':
            magnet_parameters(data, minimum, states)
        return result
    for descriptor, key, fmt in [(0x618,'source_fx','<4H2B3h'), (0x61c,'sound','<11H')]:
        track = result[key] = []
        for clip, n, pos in rows(pointer(descriptor) + 8*(weapon+1), '<HHI'):
            end = pos + struct.calcsize(fmt)*n
            remaining -= n
            if remaining < 0 or not 1000 <= clip < 1500 or n and (pos < minimum or end > len(data)):
                raise ValueError(f'invalid Frontier {key} clock')
            for row in struct.iter_unpack(fmt, data[pos:end]):
                if key == 'sound':
                    track.append(dict(clip=clip, frame=row[0], channel=row[1], condition=row[2],
                                      choices=list(zip(row[3::2], row[4::2]))))
                else:
                    track.append(dict(clip=clip, frame=row[0], type=row[1], bank=row[2], selector=row[3],
                                      node=row[4], mode=row[5], offset=row[6:]))
        if not track:
            raise ValueError(f'empty Frontier {key} clock')
    return result
