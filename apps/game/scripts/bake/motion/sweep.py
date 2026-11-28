"""
The night's work (bun bake:motion --sweep [role...]): every sweep in sweeps.json generated, each take cut by its
kind and scored, into .output/motion/candidates.json, which a source checkout's game lists in the debugger's Body tab
beside what ships, to keep or reject (picks.json). Resumable: takes already made, and candidates already cut from
them, are kept; run it again and it carries on. A take that can't be cut, or fails its score, is dropped with why.

  .output/motion/candidates/<role>/<variant>.json   each candidate: its cut, its score, how it was made
  .output/motion/candidates.json                    all of them, as motion.json is (the game reads it)
  .output/motion/sweep.log                          what each run did
"""
import json, subprocess, sys, time
from pathlib import Path

import bake, catalogue, score

CANDIDATES = bake.ROOT / '.output/motion/candidates'
INDEX = bake.ROOT / '.output/motion/candidates.json'
LOG = bake.ROOT / '.output/motion/sweep.log'
CUTTERS = {'cycle': 'cycles.py', 'jump': 'clip.py', 'strike': 'clip.py'}
TRIES, WAIT = 3, 60  # the GPU busy (another program's memory): try again after a minute, a few times


def main(roles):
    sweeps = [s for s in json.load(open(bake.HERE / 'sweeps.json'))['sweeps'] if not roles or s['role'] in roles]
    if not sweeps:
        sys.exit(f'no sweeps for {", ".join(roles)}')
    log(f'sweep: {len(sweeps)} sweeps')
    made = [(s, name, seed) for s in sweeps for name in s['prompts'] for seed in s['seeds']]
    wanted = {}
    for s, name, seed in made:
        move = variant(s, name, seed, 0)
        if not bake.takes(s['role'], move):
            wanted[bake.key(s['role'], move)] = (s['role'], move)
    generate(list(wanted.values()))
    for s, name, seed in made:
        for t, path in enumerate(bake.takes(s['role'], variant(s, name, seed, 0))):
            cut(s, f'{name}-s{seed}-t{t}', variant(s, name, seed, t), path)
    write()


def variant(s, name, seed, take):
    """A library variant, as it'd be kept: what made it, its take, and how it's cut."""
    k = {'prompt': s['prompts'][name], 'duration': s['duration'], 'seed': seed}
    if 'path' in s:
        k['path'] = s['path']
    v = {'kimodo': k, 'take': take, 'kind': s['kind'], 'frozen': f'frozen/{s["role"]}/{name}-s{seed}-t{take}.json'}
    if 'cut' in s:
        v['cut'] = s['cut']
    return v


def generate(wanted):
    for attempt in range(1, TRIES + 1):
        try:
            bake.generate(wanted)
            return
        except subprocess.CalledProcessError:
            if attempt == TRIES:
                raise
            log(f'generating failed (try {attempt} of {TRIES}): waiting {WAIT} s for the GPU')
            time.sleep(WAIT)
            wanted = [(role, move) for role, move in wanted if not bake.takes(role, move)]


def cut(s, name, v, path):
    """The take at path cut and scored into its candidate file, unless it already is."""
    out = CANDIDATES / s['role'] / f'{name}.json'
    made = {'take': str(path), 'kind': s['kind'], 'cut': s.get('cut', []), 'expect': s.get('expect', {})}
    if out.exists() and json.load(open(out)).get('made') == made:
        return
    done = subprocess.run([sys.executable, '-I', str(bake.HERE / CUTTERS[s['kind']]), str(path), s['role']] + s.get('cut', []),
                          capture_output=True, text=True)
    if done.returncode:
        mark = {'fails': [done.stderr.strip().splitlines()[-1] if done.stderr.strip() else 'cut failed'], 'score': 0.0}
        c = None
    else:
        c = json.loads(done.stdout)
        mark = score.score(s['kind'], s.get('expect', {}), c, str(path))
    out.parent.mkdir(parents=True, exist_ok=True)
    json.dump({'role': s['role'], 'variant': name, 'library': v, 'made': made, 'mark': mark, 'cut': c}, open(out, 'w'))
    log(f'{s["role"]} {name}: ' + (f'{mark["score"]:.2f}' if not mark['fails'] else 'dropped: ' + '; '.join(mark['fails'])))


def write():
    """candidates.json: every candidate that passed, not rejected, not already shipped, as motion.json is."""
    lib = json.load(open(bake.HERE / 'library.json'))
    rejected = set(json.load(open(bake.HERE / 'picks.json')).get('rejected', []))
    shipped = {f'{role}/{v}' for section in ('cycles', 'clips') for role, m in lib[section].items() for v in m['variants']}
    out = {'_': 'Candidates from bun bake:motion --sweep: not shipped. The Body tab lists them to keep or reject.',
           'joints': None, 'phases': catalogue.PHASES, 'cycles': {}, 'clips': {}, 'dropped': []}
    for path in sorted(CANDIDATES.glob('*/*.json')):
        c = json.load(open(path))
        cid = f'{c["role"]}/{c["variant"]}'
        if cid in rejected or cid in shipped:
            continue
        if c['mark']['fails']:
            out['dropped'].append({'id': cid, 'fails': c['mark']['fails']})
            continue
        section, one = ('cycles', catalogue.cycle) if c['made']['kind'] == 'cycle' else ('clips', catalogue.clip)
        out['joints'] = out['joints'] or c['cut']['joints']
        entry = {**one(c['cut']), 'about': catalogue.about(c['library']), 'score': c['mark']['score'],
                 'notes': '; '.join(c['mark']['notes'])}
        role = out[section].setdefault(c['role'], {'chosen': c['variant'], 'variants': {}})
        role['variants'][c['variant']] = entry
        if entry['score'] > role['variants'][role['chosen']]['score']:
            role['chosen'] = c['variant']
    out['joints'] = out['joints'] or json.load(open(bake.HERE / 'frozen/walk/mocap.json'))['joints']  # (none yet: the figure's)
    partial = INDEX.with_suffix('.json.part')  # (the game may be reading it: whole, or not there yet)
    partial.write_text(json.dumps(out, sort_keys=True, separators=(',', ':')) + '\n')
    partial.replace(INDEX)
    kept = sum(len(r['variants']) for s in ('cycles', 'clips') for r in out[s].values())
    log(f'candidates: {kept} to look at, {len(out["dropped"])} dropped ({INDEX})')


def log(line):
    print(line, flush=True)
    with open(LOG, 'a') as f:
        f.write(f'{time.strftime("%Y-%m-%d %H:%M:%S")} {line}\n')
