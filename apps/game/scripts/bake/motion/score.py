"""
How good a take is, as a candidate (sweep.py calls this): checks any move has to pass (its bones keep their length,
its feet don't skate while they're down) and its kind's own (a stride's pace and how cleanly it loops, a jump's time
up, a strike's hit), against what its sweep expects. Out: a score 0..1, the faults that drop it, and notes.
Standard library only, as the cutters are.
"""
import cycles

LIMBS = [('RightHip', 'RightKnee'), ('RightKnee', 'RightAnkle'), ('LeftHip', 'LeftKnee'), ('LeftKnee', 'LeftAnkle'),
         ('RightShoulder', 'RightElbow'), ('RightElbow', 'RightWrist'), ('LeftShoulder', 'LeftElbow'), ('LeftElbow', 'LeftWrist')]
STRETCHES = 0.08  # a limb whose length varies more than this (its spread over its mean) is broken
SKATES = 0.6      # legs/s: a foot that's down sliding faster than this is broken


def score(kind, expect, cut, take_path):
    """{'score', 'fails', 'notes', 'numbers'} for a cut (cycles.py's or clip.py's JSON) of the take at take_path."""
    t = cycles.Take(take_path)
    fails, notes, numbers, penalty = [], [], {}, 0.0

    stretch = max(spread_of([cycles.length(cycles.sub(p[t.idx[a]], p[t.idx[b]])) for p in t.P]) for a, b in LIMBS)
    numbers['stretch'] = stretch
    if stretch > STRETCHES:
        fails.append(f'a limb stretches {stretch:.0%}')
    penalty += stretch * 3

    skate = skating(t)
    numbers['skate'] = skate
    if skate > SKATES:
        fails.append(f'feet skate {skate:.2f} legs/s')
    penalty += skate * 0.5

    penalty += {'cycle': cycle, 'jump': jump, 'strike': strike}[kind](expect, cut, fails, notes, numbers)
    return {'score': round(max(0.0, 1 - penalty), 3) if not fails else 0.0, 'fails': fails, 'notes': notes,
            'numbers': {k: round(v, 3) for k, v in numbers.items()}}


def cycle(expect, c, fails, notes, numbers):
    numbers.update(pace=c['pace'], strides=c['strides'], seam=c.get('seam', 0), spread=c.get('spread', 0))
    penalty = outside(c['pace'], expect.get('pace'), 'pace', 'legs/s', fails, notes)
    if c['strides'] < 3:
        fails.append(f'only {c["strides"]} strides to average')
    penalty += c.get('seam', 0) * 2 + c.get('spread', 0)
    if c.get('seam', 0) > 0.1:
        notes.append(f'its ends were {c["seam"]:.2f} legs apart, closed')
    return penalty


def jump(expect, c, fails, notes, numbers):
    air = (c['back'] - c['off']) / c['fps']
    numbers.update(air=air, pace=c['pace'])
    return outside(air, expect.get('air'), 'up', 's', fails, notes)


def strike(expect, c, fails, notes, numbers):
    if c.get('hit', -1) < 0:
        fails.append('no hit found')
    numbers.update(seconds=len(c['frames']) / c['fps'])
    return 0.0


def outside(x, want, what, unit, fails, notes):
    """A penalty for x outside [lo, hi]: a fault past 15% of the range's edge, a note inside that."""
    if not want:
        return 0.0
    lo, hi = want
    off = max(lo - x, x - hi, 0) / max(hi - lo, 1e-6)
    if off > 0.15:
        fails.append(f'{what} {x:.2f} {unit}, wanted {lo}–{hi}')
    elif off > 0:
        notes.append(f'{what} {x:.2f} {unit}, a little outside {lo}–{hi}')
    return off


def skating(t):
    """The most a foot that's down slides, on average over the take (legs/s): its ankle across the ground."""
    worst = 0.0
    for side, ankle in ((0, 'RightAnkle'), (1, 'LeftAnkle')):
        moved, time = 0.0, 0.0
        for i in range(1, t.n):
            if t.feet[side][i] and t.feet[side][i - 1]:
                d = cycles.sub(t.P[i][t.idx[ankle]], t.P[i - 1][t.idx[ankle]])
                moved += (d[0] ** 2 + d[2] ** 2) ** 0.5
                time += 1 / t.fps
        if time > 0.2:
            worst = max(worst, moved / time / t.leg)
    return worst


def spread_of(xs):
    mean = sum(xs) / len(xs)
    return (max(xs) - min(xs)) / mean if mean else 0.0
