"""Pasting a copied block into a stored preset (the Studio's block clipboard).

The pedal keeps its presets as "WP" chunks (wvpreset). Pasting into a stored preset is the same upkeep the
firmware does when a block is placed on the rig (rig_place -> preset_unassign_slot / scene_all): the model
is either already there (only on and the knobs change) or it enters the first free slot, and the stale
assignments of that slot are forgotten. Colours, MIDI and the other blocks are left alone.
"""
import math

from waveod_studio import controls as CT
from waveod_studio import wvpreset as WP
from waveod_studio.i18n import tr

PRESET_COUNT = 240
PRESET_EMPTY = 2


def paste(p, index, clip):
    """the block copied (menu, index, id, on, knobs[15]) into the stored preset `index`; dict(slot, replaced).

    `p` is the pedal (get, put, rig, catalog). Never the active preset: the page uses the live EDIT_* path
    there, and a PUT on the active preset would reload the rig."""
    index = int(index)
    if not 0 <= index < PRESET_COUNT:
        raise RuntimeError(tr('py.block_paste_empty', label=index))
    origin, data = p.get(index)
    if origin == PRESET_EMPTY:
        raise RuntimeError(tr('py.block_paste_empty', label=WP.preset_label(index)))
    if int(p.rig()['index']) == index:
        raise RuntimeError(tr('py.block_paste_active'))

    menu, lib_index, id_, on, knobs = _clip(clip)
    item = _catalog_item(p.catalog(menu), lib_index, id_)
    if item is None:
        raise RuntimeError(tr('py.block_paste_missing'))
    if item.get('kind') == 'routing':
        raise RuntimeError(tr('py.block_paste_routing'))
    if item.get('kind') == 'missing':
        raise RuntimeError(tr('py.block_paste_missing'))

    pr = WP.Preset.decode(data)
    hit = next((s for s in pr.chain() if _same_model(s, menu, lib_index, id_)), None)
    if hit is not None:                             # the slot's own id/index stay: only on and the knobs change
        pr.set_slot(hit.slot, on, hit.menu, hit.index, hit.id, knobs)
        p.put(index, pr.encode())
        return dict(slot=hit.slot, replaced=True)

    free = next((s for s in range(WP.SLOTS) if s not in {x.slot for x in pr.slots()}), None)
    if free is None or (pr.main() or {}).get('count', 0) >= WP.SLOTS:
        raise RuntimeError(tr('py.block_paste_full', label=WP.preset_label(index)))
    _add(pr, free, menu, item.get('index', lib_index), item.get('id', id_), on, knobs)
    p.put(index, pr.encode())
    return dict(slot=free, replaced=False)


def _add(pr, slot, menu, index, id_, on, knobs):
    """the new block in `slot`: SLOT, MAIN order/count, route cell and the slot's stale assignments dropped"""
    pr.set_slot(slot, on, menu, index, id_, knobs)
    m = pr.main() or dict(volume=50, pan=0, bpm=120, fx_loop=0, exp_group=0, count=0, order=[])
    pr.set_main(dict(m, count=m['count'] + 1, order=list(m['order']) + [slot]))
    pr.set_route_cell(slot, -1)
    if pr.chunk(WP.SCENES) is not None:
        sc = pr.scenes()
        for scene in sc['scenes']:
            scene['on'][slot] = bool(on)
        sc['params'] = [x for x in sc['params'] if x['slot'] != slot]
        for prm in sc['params']:                    # a shorter chunk: the missing scenes keep the first value
            v = list(prm['values'])
            prm['values'] = [v[n] if n < len(v) else v[0] for n in range(len(sc['scenes']))]
        pr.set_scenes(sc)
    if pr.chunk(WP.CONTROLS) is not None:
        table = CT.Table.decode(pr.chunk(WP.CONTROLS))
        if table is not None:                       # MIDI links have the channel in `slot`: never touched here
            table.links = [l for l in table.links
                           if not (l.slot == slot and l.action in (CT.PARAM, CT.BLOCK))]
            pr.set_controls(table)
    pr.forget_qk(slot)
    pr.forget_exp(slot)
    pr.set_ctrl_column(slot)


def _clip(clip):
    """the clip checked: menu, library index, id, the on flag (0/1) and the 15 finite knob positions"""
    try:
        menu = int(clip['menu'])
        lib_index = int(clip['index'])
        id_ = int(clip['id'])
        on = clip['on']
        knobs = list(clip['knobs'])
    except (KeyError, TypeError, ValueError):
        raise RuntimeError(tr('py.block_clip_bad'))
    if not (isinstance(on, bool) or (isinstance(on, int) and on in (0, 1))):
        raise RuntimeError(tr('py.block_clip_bad'))
    if not -0x8000 <= lib_index <= 0x7FFF or not 0 <= id_ <= 0xFFFFFFFF:
        raise RuntimeError(tr('py.block_clip_bad'))
    if len(knobs) != WP.KNOBS:
        raise RuntimeError(tr('py.block_clip_bad'))
    if not all(isinstance(k, (int, float)) and not isinstance(k, bool) and math.isfinite(k) for k in knobs):
        raise RuntimeError(tr('py.block_clip_bad'))
    if not 0 <= menu <= 15:
        raise RuntimeError(tr('py.block_paste_missing'))
    return menu, lib_index, id_, int(on), [float(k) for k in knobs]


def _catalog_item(items, index, id_):
    """the catalog entry of the model: by id, or by the library index only when the clip carries no id"""
    items = items or []
    if id_:
        return next((x for x in items if x.get('id') == id_), None)
    return next((x for x in items if x.get('index') == index), None)


def _same_model(s, menu, index, id_):
    """a chain slot is the copied model: same menu and id (the library index when the clip has no id)"""
    if s.menu != menu:
        return False
    return s.id == id_ if id_ else s.index == index
