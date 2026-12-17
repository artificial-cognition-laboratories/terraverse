"""
A clip as the motion store keeps it (apps/game/assets/motion/<role>/<variant>.json), as library/universe/entities/figure/src/store.cpp
reads it. Numbers to 4 places, keys in order, so the same clip always writes the same file.
"""
import json

JOINTS = 20
PHASES = 32


def about(variant):
    """Where a variant came from, a line."""
    if 'kimodo' in variant:
        k = variant['kimodo']
        return f'Kimodo: "{k["prompt"]}", {k["duration"]} s, seed {k["seed"]}, take {variant["take"]}'
    return variant['source']


def cycle(c):
    if len(c['phases']) != PHASES:
        raise ValueError(f'{c["name"]}: {len(c["phases"])} phases, not {PHASES}')
    return {'pace': r(c['pace']), 'period': r(c['period']), 'strides': c['strides'], 'way': round(c.get('way', 0), 1),
            'phases': [[[r(x) for x in j] for j in ph] for ph in c['phases']], 'down': [[bool(d) for d in ph] for ph in c['down']]}


def clip(c):
    return {'fps': round(c['fps'], 1), 'pace': r(c['pace']), 'off': c['off'], 'back': c['back'], 'hit': c.get('hit', -1),
            'frames': [[[r(x) for x in j] for j in f] for f in c['frames']], 'down': [[bool(d) for d in f] for f in c['down']]}


def r(x):
    x = round(x, 4)
    return 0.0 if x == 0 else x  # (no -0.0)
