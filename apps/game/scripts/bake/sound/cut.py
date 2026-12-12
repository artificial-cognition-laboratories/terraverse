"""
A take cut into grains, cleaned and scored, for sweep.py; run in the model's environment (numpy, soundfile,
torchaudio).

  cut.py <take.wav> <out dir> <cut.json>

cut.json: {kind: grains|one-shot, channels: 1|2, level: dB, seconds: [shortest, longest], attack: s}. A `grains` take
(footsteps, chops: several of one thing with gaps between) is cut at each hit; a `one-shot` take (a tree's fall) is one
sound, trimmed to it. A grain is played the moment its event happens (a foot comes down), so it starts at its impact:
whatever comes before (a scuff, a swish) is cut away, one whose loudest comes more than `attack` s after it starts is
refused (it would sound late), and so is one with a second impact in it (heel then toe, a stumble). Each is cleaned: folded to mono (a world sound is placed by OpenAL, which places only mono), its
rumble under 40 Hz taken out, faded at its edges, and levelled so its loudest 50 ms sits at `level` dBFS (never past
-1 dBFS peak). Written as <out dir>/<n>.ogg; printed as a list of {file, start, end, seconds, peak, score, fails, notes}.
A grain that fails is still listed, with why, but not written.
"""
import json, sys
from pathlib import Path
import numpy as np

HOP = 0.005          # s: the envelope's step
WINDOW = 0.010       # s: what each of its points averages
RISE = 18            # dB over the take's floor for a hit to start
QUIET = 0.060        # s: this long back near the floor, a hit has ended
LEAD, FADE_IN, FADE_OUT = 0.002, 0.001, 0.015  # s (the envelope looks WINDOW ahead: a hit's start is already early)
ONSET = 20           # dB under its peak: where an impact starts, back from its loudest
TAIL = 45            # dB under its peak: where it's over
AGAIN = 10           # dB: a rise this sharp after the peak has passed is another impact
HIGHPASS = 40        # Hz
MAX_PEAK = -1        # dBFS
LOUDEST = 0.050      # s: the window a grain is levelled by
SPAN = 30            # dB: a hit comes within this of the take's loudest (the model's gaps are near silent)


def main():
    take, out, cut = Path(sys.argv[1]), Path(sys.argv[2]), json.load(open(sys.argv[3]))
    import soundfile
    audio, rate = soundfile.read(str(take), dtype='float32', always_2d=True)
    audio = highpass(audio, rate)
    mono = audio.mean(axis=1)
    env = envelope(mono, rate)
    floor = float(np.percentile(env, 10))
    spans = hits(env, floor, rate) if cut['kind'] == 'grains' else [whole(env, floor)]
    out.mkdir(parents=True, exist_ok=True)
    grains = []
    for n, (a, b) in enumerate(spans):
        attack, extra = 0.0, 0
        if cut['kind'] == 'grains':
            a, b, attack, extra = impact(env, a, b, floor)
        start, end = max(0, int((a * HOP - LEAD) * rate)), min(len(mono), int(b * HOP * rate))
        if cut['kind'] == 'grains':  # a grain's long tail (grass rustling on) is trimmed: the next one covers it
            end = min(end, start + int(cut['seconds'][1] * rate))
        piece = (mono[start:end, None] if cut['channels'] == 1 else audio[start:end]).copy()
        g = {'file': f'{n}.ogg', 'start': round(start / rate, 3), 'end': round(end / rate, 3),
             'seconds': round((end - start) / rate, 3)}
        # a one-shot (a fall: crack, crash, branches) is many sounds by nature; a grain must be one
        g['attack'] = round(attack, 3)
        g.update(score(env[a:b], floor, g['seconds'], cut['seconds'], extra, attack, cut.get('attack')))
        if not g['fails']:
            piece, g['peak'] = level(fade(piece, rate), rate, cut['level'])
            soundfile.write(str(out / g['file']), piece, rate, format='OGG', subtype='VORBIS')
        grains.append(g)
    print(json.dumps(grains))


def highpass(audio, rate):
    import torch, torchaudio
    t = torch.from_numpy(audio.T.copy())
    return torchaudio.functional.highpass_biquad(t, rate, HIGHPASS).numpy().T


def envelope(mono, rate):
    """Loudness in dB every HOP s, each the RMS over WINDOW s."""
    hop, width = int(HOP * rate), int(WINDOW * rate)
    padded = np.pad(mono ** 2, (0, width))
    sums = np.convolve(padded, np.ones(width) / width, mode='valid')[: len(mono)]
    return 10 * np.log10(sums[::hop] + 1e-12)


def hits(env, floor, rate):
    """Each hit as [first, last) envelope steps: from where it rises RISE dB over the floor until it's been back near
    the floor (within half of RISE) for QUIET s, or the next hit starts."""
    top = float(env.max())
    start_at = max(floor + RISE, top - SPAN)
    end_at, quiet = max(floor + RISE / 2, top - SPAN - 10), int(QUIET / HOP)
    spans, i = [], 0
    while i < len(env):
        if env[i] < start_at:
            i += 1
            continue
        a, below, j = i, 0, i + 1
        while j < len(env) and below < quiet:
            below = below + 1 if env[j] < end_at else 0
            j += 1
        spans.append((a, j - below + min(below, quiet // 2)))  # its tail kept a little past where it went quiet
        i = j
    return spans


def whole(env, floor):
    """A one-shot: from where it first rises to where it last falls back near the floor."""
    loud = np.nonzero(env >= max(floor + RISE / 2, float(env.max()) - SPAN - 20))[0]
    return (int(loud[0]), int(loud[-1]) + 1) if len(loud) else (0, len(env))


def impact(env, a, b, floor):
    """A hit's span trimmed to its one impact: from where it rises to within ONSET dB of its loudest (anything before,
    a scuff or a swish, cut away) to where it's fallen TAIL dB under it. With how long it took to reach its loudest
    (s), and how many more impacts follow (a sharp rise, AGAIN dB, once the first has peaked)."""
    peak = a + int(np.argmax(env[a:b]))
    top = float(env[peak])
    onset = peak
    while onset > a and env[onset - 1] >= top - ONSET:
        onset -= 1
    over = max(top - TAIL, floor + 3)
    end = peak
    while end < b and env[end] >= over:
        end += 1
    extra, low, i, settle = 0, top, peak + 1, int(0.030 / HOP)
    while i < end:
        low = min(low, float(env[i]))
        if i > peak + settle and env[i] - low >= AGAIN and env[i] >= top - ONSET:
            extra += 1
            low = float(env[i])
        i += 1
    return onset, min(end + int(FADE_OUT / HOP), b), (peak - onset) * HOP, extra


def score(env, floor, seconds, bounds, extra, attack, slowest):
    fails, notes = [], []
    if slowest is not None and attack > slowest:
        fails.append(f'{attack * 1000:.0f} ms to its loudest: late')
    shortest, longest = bounds
    if seconds < shortest:
        fails.append(f'{seconds:.2f} s, shorter than {shortest}')
    if seconds > longest:
        fails.append(f'{seconds:.2f} s, longer than {longest}')
    if extra:
        fails.append(f'{extra + 1} hits in one grain')
    loud = float(env.max()) if len(env) else floor
    headroom = loud - floor
    if headroom < 30:
        fails.append(f'its floor only {headroom:.0f} dB under it: noisy')
    elif headroom < 45:
        notes.append(f'floor {headroom:.0f} dB under it')
    value = 0.0 if fails else min(1.0, 0.6 + headroom / 150)
    return {'score': round(value, 3), 'fails': fails, 'notes': notes}


def fade(piece, rate):
    a, b = int(FADE_IN * rate), int(FADE_OUT * rate)
    piece[:a] *= np.linspace(0, 1, a)[:, None]
    piece[-b:] *= np.linspace(1, 0, b)[:, None]
    return piece


def level(piece, rate, target):
    """Its loudest LOUDEST s at `target` dBFS, its peak never past MAX_PEAK: the result, and its peak in dBFS."""
    width = max(1, int(LOUDEST * rate))
    power = np.convolve(piece.mean(axis=1) ** 2, np.ones(width) / width, mode='valid')
    loud = 10 * np.log10(power.max() + 1e-12)
    gain = 10 ** ((target - loud) / 20)
    peak = float(np.abs(piece).max() * gain)
    if peak > 10 ** (MAX_PEAK / 20):
        gain *= 10 ** (MAX_PEAK / 20) / peak
    piece = piece * gain
    return piece.astype(np.float32), round(20 * float(np.log10(np.abs(piece).max() + 1e-12)), 2)


if __name__ == '__main__':
    main()
