"""Offline motion markers from the pinned controllers, not hit volumes or a selector AI."""
import re


# Source IDs, not GU model/variant numbers. Only read these literal tables; never load plugins.
CONTROLLERS = {'em007_11-varusaburosu': 'em130', 'em057_11-howling-zinogre': 'em146_b',
               'em110-supremacy-doragyurosu': 'em095_c', 'em111-voljang': 'em158'}


def numbers(pattern):
    if '..=' in pattern:
        a, b = map(int, pattern.split('..='))
        return range(a, b+1)
    return list(map(int, pattern.split('|')))


def sequences(source, text):
    # Resolved group-3 slots. Keep EMD-dependent cuts symbolic, not an assumed duration.
    base = {'em130':160, 'em095_c':131, 'em158':140}[source]
    table = text.split('fn sequence(', 1)[1].split('\n}', 1)[0]
    rows = []
    if source == 'em130':
        for slot, clips in [(128,[1]), (129,[1]), (130,[51]), (131,[80,111]), (147,[80,81]),
                            (132,[147,103,136,123]), (133,[103,136])]:
            rows.append(dict(group=3, slot=slot, steps=[dict(clip=c) for c in clips]))
    for slots, rhs in re.findall(r'(?ms)^        ([\d |]+) => (.*?)(?=^        (?:\d|_))', table):
        if items := re.match(r'(?:&|clips!)\[([\d, ]+)\]', rhs):
            steps = [dict(clip=int(n)) for n in items[1].split(',')]
        else:
            steps = []
            for n, cut in re.findall(r'(?:clip|until)\((\d+)(?:, ([^)]+))?\)', rhs):
                step = dict(clip=int(n))
                if cut:
                    step['until'] = int(cut) if cut.isdigit() else cut
                steps.append(step)
        if not steps:
            raise ValueError('unknown monster sequence')
        for slot in numbers(slots):
            if source == 'em130':
                for step in steps:
                    cut = {51:90 if slot==49 else None, 130:90, 137:128, 149:256}.get(step['clip'])
                    if cut:
                        step['until'] = cut
            rows.append(dict(group=3, slot=base+slot, steps=steps))
    return rows


def voljang(text):
    # Two match blocks (area effects and combat) can both fire at the same pose.
    body = text.split('fn frame(', 1)[1].split('\n    }\n}', 1)[0]
    for clip, start, end in [(134,40,292), (138,53,173), (144,84,174), (145,84,174)]:
        for period, first in [(10,1), (12,3)]:
            shots = [first] if clip==145 else [first+1] if clip==144 else [first, first+1]
            for frame in range(start, end+1, period):
                yield dict(clip=clip, frame=frame, kind='actor', rows=shots, period=period,
                           guard='self.area && !self.glow' if period==10 else 'self.area')
    for i, block in enumerate(body.split('match (self.clip, f) {')[1:]):
        block = block.split('_ =>', 1)[0]
        arms = list(re.finditer(r'(?m)^ +(\(\d+, [\d |.=]+\))\s*(?:if ([^;]+?))?\s*=>', block))
        if len(arms) != block.count('=>'):
            raise ValueError('unknown Voljang motion guard')
        for j, arm in enumerate(arms):
            clip, frames = arm[1][1:-1].split(', ')
            guard = ' '.join((arm[2] or '').split())
            if not i:
                guard = 'self.area' + (' && ' + guard if guard else '')
            rhs = block[arm.end():arms[j+1].start() if j+1 < len(arms) else None]
            calls = re.findall(r'\b(?:self\.|BASE\.)?(melee|floor|actor|wave|fireball|send|plume|play_monster)\(', rhs)
            if not calls:
                raise ValueError(f'unknown Voljang marker {arm[1]}')
            times = numbers(frames)
            if '..=' in frames:
                if '% 4 == 0' not in guard:
                    raise ValueError('unknown Voljang range')
                times = times[::4]
            for f in times:
                row = dict(clip=int(clip), frame=f, guard=guard, calls=calls)
                if 'if self.area' in rhs:
                    row['conditional_calls'] = dict(floor='self.area', wave='self.area && self.rage')
                if attacks := re.findall(r'melee\(ctx, (\d+)\)', rhs):
                    row['attacks'] = list(map(int, attacks))
                if 'if self.rage { 36 } else { 64 }' in rhs:
                    row['attack_by_rage'] = dict(enraged=36, calm=64)
                yield row
    yield dict(clip=81, frame=32, kind='stop_beam', clock='prev < frame <= sample')


def howling(folder):
    # sound::pose is the plus bank on the late < 2 path, not mhfdat's MOT channel.
    pose = (folder/'sound.rs').read_text(encoding='utf-8').split('let (cue, joint) = match (clip, frame) {',1)[1]
    for line in pose.split('_ => return',1)[0].strip().splitlines():
        lhs, rhs = line.split(' => ')
        cue, joint = re.fullmatch(r'\((\d+), (?:None|Some\(port::(JOINT_\d+)\))\),', rhs).groups()
        for pattern, frame in re.findall(r'\(([\d |]+), (\d+)\)', lhs):
            for clip in numbers(pattern):
                yield dict(clip=clip, frame=int(frame), plus_cue=int(cue), joint=joint,
                           guard='late < 2 && special' if 'if special' in lhs else 'late < 2')
    # lightning::marker: the opening handoff at 124 excludes 195:128, not the ordinary attack.
    for clip, first, save, fire in [(173,50,146,154), (195,24,122,128)]:
        for frame in range(first, first+21, 2):
            yield dict(clip=clip, frame=frame, attack='ATTACK_STEP_BURST', joint='JOINT_9', advance=frame<first+20)
        yield dict(clip=clip, frame=save, kind='save_aftershock', joint='JOINT_21')
        yield dict(clip=clip, frame=fire, attack='ATTACK_AFTERSHOCK', requires_saved_point=True, excluded_on_opening=clip==195)
    for clip, frame, attack in [(128,4,'GROUND_BURST'), (149,4,'GROUND_BURST'), (168,76,'POUNCE_FLASH'),
                                (168,76,'POUNCE_WAVE'), (191,286,'RING_27'), (191,360,'RING_28'),
                                (192,20,'RING_29'), (177,314,'PHASE_SHOCK')]:
        yield dict(clip=clip, frame=frame, attack='ATTACK_'+attack)
    for clip, frame in [(130,58), (165,58), (179,102), (180,102), (190,38)]:
        row = dict(clip=clip, frame=frame, attack='ATTACK_SPECIAL_BOLT')
        if clip in (130,165):
            row.update(guard='special', otherwise='ATTACK_LIGHTNING', otherwise_delay=4)
        yield row


def controller(source, folder):
    text = (folder/'combat.rs').read_text(encoding='utf-8')
    events = []
    if source == 'em146_b':
        swings = (folder/'combat/swings.rs').read_text(encoding='utf-8').split('const SWINGS:', 1)[1]
        for kind, clip, frame, attack, flags in re.findall(r'(swing|timed)\((\d+), (\d+), (ATTACK_\w+)(?:, (CHARGED|0))?\)', swings):
            channel = None if kind=='timed' else 'secondary' if (clip,frame)==('150','114') else 'primary'
            events.append(dict(clip=int(clip), frame=int(frame), attack=attack,
                               flags=64 if flags=='CHARGED' else 0, channel=channel))
        events.extend(howling(folder))
        chains = [dict(opening=True, steps=[dict(clip=195, start=20, start_source='EMD[195].shorts[1]', until=124), dict(clip=177)]),
                  dict(steps=[dict(clip=156, until=110), dict(clip=164)])]
        clock = 'late = (now - frame) / clip_speed; body_marker requires late < 2 * attack.1'
    else:
        chains = sequences(source, (folder/'actions.rs').read_text(encoding='utf-8'))
        if source == 'em158':
            events = list(voljang(text))
            clock = 'prev <= frame < sample or entry at prev, once; extra = rage'
        else:
            table = text.split('fn markers(', 1)[1].split('\n}', 1)[0]
            clock = 'prev < frame <= sample' if source=='em130' else 'MotionSegment.markers'
            for patterns, values in re.findall(r'([\d |.=]+) => &\[([^\]]+)\]', table):
                for clip in numbers(patterns):
                    if source == 'em130':
                        for f, attack in re.findall(r'\((\d+), (\d+)\)', values):
                            events.append(dict(clip=clip, frame=int(f), marker=int(attack)))
                    else:
                        events.extend(dict(clip=clip, frame=int(f)) for f in re.findall(r'\d+', values))
            if source == 'em130':
                events.append(dict(clip=132, frame=42, kind='cactus.sow'))
                events.extend(dict(clip=135, frame=f, kind='FX_1141_17', joint=j) for f,j in [(70,35),(90,3),(110,3)])
                events.extend(dict(clip=134, frame=f, kind='FX_1140_8', joint=43, guard='tail_attached')
                              for f in range(200,260,2))
                events.extend(dict(clip=136, frame=f, kind='FX_1142_25', cue=69, guard='previous=103 && area')
                              for f in range(0,61,10))
            if source == 'em095_c' and '166 => &FAN_MARKERS' in table:
                times = [74,270] + [290+2*(i+i//2) for i in range(37)]
                events.extend(dict(clip=166, frame=f, kind='fan') for f in times)
    expected = {'em130':(215,44), 'em146_b':(84,2), 'em095_c':(130,32), 'em158':(210,21)}
    if (len(events),len(chains)) != expected[source]:
        raise ValueError(f'incomplete monster controller: {source}')
    events.sort(key=lambda e: (e['clip'], e['frame']))
    return dict(source=source, clock=clock, markers=events, sequences=chains)
