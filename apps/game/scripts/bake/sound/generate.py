"""
Takes from a prompt: Stable Audio 3 (MIT code; its small-sfx weights under the Stability AI Community License,
which gives us what it makes) generates the takes model.py asks for, as float WAVs. model.py's GPU step, run in
the model's own environment (.output/sound/model/.venv); never in the game, which ships only the grains cut from
its takes (the sound store).

  .output/sound/model/.venv/bin/python generate.py requests.json <model> <steps> <negative prompt>

requests.json: [{prompt, seconds, seed, path}, ...]. Seeded, so a request made again makes the same take on this
machine. The audio is kept as the model decodes it: the library's own generate() clamps it to ±1, which clips
every loud take (blasts, shots, chops), so its latents are decoded here instead and levelled later (cut.py).
"""
import json, sys, time
from pathlib import Path


def main():
    import soundfile, torch
    from stable_audio_3 import StableAudioModel
    requests, name, steps, negative = json.load(open(sys.argv[1])), sys.argv[2], int(sys.argv[3]), sys.argv[4]
    began = time.time()
    model = StableAudioModel.from_pretrained(name)
    rate = model.model.sample_rate
    decoder = model.model.pretransform
    print(f'{name} loaded in {time.time() - began:.1f} s; {len(requests)} takes', flush=True)
    for r in requests:
        began = time.time()
        latents = model.generate(prompt=r['prompt'], negative_prompt=negative, duration=r['seconds'], seed=r['seed'],
                                 steps=steps, return_latents=True)
        with torch.no_grad():
            audio = decoder.decode(latents.to(next(decoder.parameters()).dtype))
        audio = audio[0, :, :int(r['seconds'] * rate)].to(torch.float32).cpu().numpy().T
        path = Path(r['path'])
        path.parent.mkdir(parents=True, exist_ok=True)
        soundfile.write(str(path), audio, rate, subtype='FLOAT')
        path.with_suffix('.json').write_text(json.dumps({'prompt': r['prompt'], 'seconds': r['seconds'], 'seed': r['seed'],
                                                         'model': name, 'steps': steps, 'negative': negative}) + '\n')
        print(f'{path.parent.name}/{path.name}: {time.time() - began:.2f} s, peak {abs(audio).max():.2f}', flush=True)


if __name__ == '__main__':
    main()
