"""Two presets side by side (the presets screen's Compare): what one has that the other does not, block by block
and parameter by parameter, from their stored bytes (protocol.Pedal.get) and the names and ranges the pedal gives
their parameters (protocol.Pedal.describe). Read only: nothing is loaded, so the edited preset's unsaved edits stay.

Blocks are matched by effect, in signal order (the second Fuzz of one with the second Fuzz of the other), not by
slot: the same chain built in another order still pairs up. Values count as equal within half a step.
"""
from waveod_studio import wvpreset as WP


def _block_names(blocks):
    return {b.slot: b for b in blocks}


def _pairs(chain_a, chain_b):
    """[(slot in a or None, slot in b or None)] in a's order, then what only b has, in its order"""
    taken, pairs = set(), []
    for s in chain_a:
        nth = sum(1 for t in chain_a[:chain_a.index(s)] if t.id == s.id)
        same = [t for t in chain_b if t.id == s.id]
        match = same[nth] if nth < len(same) else None
        if match is not None:
            taken.add(match.slot)
        pairs.append((s, match))
    pairs += [(None, t) for t in chain_b if t.slot not in taken]
    return pairs


def _close(p, a, b):
    step = p.step if p.step > 0 else (p.max - p.min) / 1000 or 1e-6
    return abs(a - b) <= step / 2


def _params(sa, sb, desc):
    out = []
    if desc is None:
        return out
    for p in desc.params:
        if p.knob >= len(sa.knobs) or p.knob >= len(sb.knobs):
            continue
        va, vb = sa.knobs[p.knob], sb.knobs[p.knob]
        if not _close(p, va, vb):
            out.append(dict(name=p.name, a=p.fmt(va), b=p.fmt(vb)))
    return out


def _scenes_differ(sa, sb, both):
    """the scenes of two presets, through the blocks paired: names, each block's switch per scene and the scene
    parameters' values (a block only one preset has says nothing about the scenes)"""
    if [s['name'] for s in sa['scenes']] != [s['name'] for s in sb['scenes']]:
        return True
    for x, y in both:
        if [s['on'].get(x.slot) for s in sa['scenes']] != [s['on'].get(y.slot) for s in sb['scenes']]:
            return True
    slot_b = {x.slot: y.slot for x, y in both}
    pb = {(q['slot'], q['knob']): q['values'] for q in sb['params']}
    paired_b = set()
    for q in sa['params']:
        if q['slot'] not in slot_b:
            continue
        key = (slot_b[q['slot']], q['knob'])
        other = pb.get(key)
        if other is None or any(abs(u - v) > 1e-4 for u, v in zip(q['values'], other)):
            return True
        paired_b.add(key)
    return any(key not in paired_b for key in pb if key[0] in slot_b.values())


def _route(pr):
    """the route chunk: 4 bytes (the mode in byte 1), an i8 cell per slot (SLOTS), then the joints and lanes"""
    b = pr.chunk(WP.ROUTE)
    return bytes(b) if b else b''


def compare(a, b):
    """a, b: dict(index, label, data (waveod-format bytes), table (controls.Table), blocks ([controls.Block])).
    -> dict(a, b, fields [{key, a, b}], blocks [{menu, name, status (same / changed / only_a / only_b), on [a, b],
    moved, params [{name, a, b}]}], routing, scenes, controls, mods, same)"""
    pa, pb = WP.Preset.decode(a['data']), WP.Preset.decode(b['data'])
    na, nb = _block_names(a['blocks']), _block_names(b['blocks'])
    fields = []
    for key, va, vb in (('name', pa.name, pb.name), ('volume', pa.volume, pb.volume), ('bpm', pa.bpm, pb.bpm),
                        ('route', pa.route_mode(), pb.route_mode()), ('style', pa.style, pb.style)):
        if va != vb:
            fields.append(dict(key=key, a=va, b=vb))
    ca, cb = pa.chain(), pb.chain()
    pairs = _pairs(ca, cb)
    # the blocks both have: their place among those in b's order, against a's (moved = another place)
    both = [(sa, sb) for sa, sb in pairs if sa is not None and sb is not None]
    rank_b = {id(sb): k for k, (_, sb) in enumerate(sorted(both, key=lambda p: cb.index(p[1])))}
    blocks, moved_any = [], False
    for sa, sb in pairs:
        if sa is not None and sb is not None:
            desc = na.get(sa.slot) or nb.get(sb.slot)
            params = _params(sa, sb, desc)
            on = [bool(sa.on), bool(sb.on)]
            moved = rank_b[id(sb)] != both.index((sa, sb))
            moved_any |= moved
            blocks.append(dict(menu=sa.menu, name=desc.name if desc else '', on=on, moved=moved, params=params,
                               status='changed' if params or on[0] != on[1] or moved else 'same'))
        elif sa is not None:
            d = na.get(sa.slot)
            blocks.append(dict(menu=sa.menu, name=d.name if d else '', on=[bool(sa.on), None], moved=False,
                               params=[], status='only_a'))
        else:
            d = nb.get(sb.slot)
            blocks.append(dict(menu=sb.menu, name=d.name if d else '', on=[None, bool(sb.on)], moved=False,
                               params=[], status='only_b'))
    # the routing: the blocks both have in another order, or the mode, joints and lanes (the cells move with every
    # block added or taken out: they say nothing of their own)
    ra, rb = _route(pa), _route(pb)
    cells = WP.SLOTS + 4
    routing = moved_any or ra[:4] + ra[cells:] != rb[:4] + rb[cells:]
    scenes = _scenes_differ(pa.scenes(), pb.scenes(), both)
    controls = a['table'].encode() != b['table'].encode()
    mods = pa.mods() != pb.mods()
    same = not fields and not routing and not scenes and not controls and not mods and \
        all(x['status'] == 'same' for x in blocks)
    return dict(a=dict(index=a['index'], label=a['label'], name=pa.name),
                b=dict(index=b['index'], label=b['label'], name=pb.name),
                fields=fields, blocks=blocks, routing=routing, scenes=scenes, controls=controls, mods=mods, same=same)
