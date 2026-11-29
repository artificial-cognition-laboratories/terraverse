"""
Takes from a prompt: NVIDIA's Kimodo (Apache-2.0 code, NVIDIA Open Model License weights, which claim nothing in
what it makes) generates the takes kimodo.py asks for, written as .soma.json that cycles.py and clip.py read like any
other mocap. kimodo.py's GPU step, run in Kimodo's own environment (.output/motion/env); never in the game, which
ships only the clips cut from its takes (the motion store).

Its text encoder is LLM2Vec on Llama 3 8B Instruct (the weights from LLAMA below), 16 GB in bfloat16. Loaded 4-bit
here, so it and the motion model fit together on an 11 GB card.

  .output/motion/env/bin/python generate.py requests.json

requests.json: [{name, prompt, duration (s), seed, samples, dir, path?}, ...]. Each request's takes go to its dir as
<n>.soma.json, seeded, so a request made again makes the same takes on this machine. `path` ({speed: m/s, ramp: s})
holds the hips to a straight line ahead at that speed, reached over the ramp from standing: on its own, Kimodo won't
keep a run up for long (mocap is caught in a room).
"""
import json, sys, time
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[4]
MODEL = 'Kimodo-SOMA-RP-v1.2'
STEPS = 100  # denoising steps, as Kimodo's own CLI
# TEMP (2026-11-28): Meta's own repo is gated and our access is pending; this mirror holds the same weights,
# redistributed under Meta's licence. Back to meta-llama/Meta-Llama-3-8B-Instruct once access lands.
LLAMA = 'NousResearch/Meta-Llama-3-8B-Instruct'


def main():
    from kimodo.constraints import load_constraints_lst
    from kimodo.tools import seed_everything
    requests = json.load(open(sys.argv[1]))
    print(f'loading {MODEL}, its text encoder 4-bit', flush=True)
    model = load()
    joints = list(model.output_skeleton.bone_order_names)  # its output, converted to the 77 joints
    import torch
    failed = []
    for r in requests:
        began = time.time()
        frames = int(r['duration'] * model.fps)
        held = load_constraints_lst([line(r['path'], frames, model.fps)], model.skeleton) if 'path' in r else []
        out = None
        for attempt in (1, 2):  # (out of memory: what's cached let go, and once more)
            try:
                seed_everything(r['seed'])
                # the prompt as a string: given a list, Kimodo makes one take of each and ignores num_samples
                out = model(r['prompt'], frames, constraint_lst=held, num_samples=r['samples'], num_denoising_steps=STEPS,
                            post_processing=True, return_numpy=True)
                break
            except torch.cuda.OutOfMemoryError:
                torch.cuda.empty_cache()
                print(f'{r["name"]}: out of GPU memory (try {attempt})', flush=True)
        if out is None:
            failed.append(r['name'])
            continue
        here = Path(r['dir'])
        here.mkdir(parents=True, exist_ok=True)
        for i, frames in enumerate(out['posed_joints']):
            take = {'move': r['name'], 'prompt': r['prompt'], 'seed': r['seed'], 'model': MODEL, 'fps': float(model.fps),
                    'joints': joints, 'frames': [[[round(float(c), 4) for c in j] for j in f] for f in frames],
                    'contacts': [[bool(c) for c in f] for f in out['foot_contacts'][i]]}
            json.dump(take, open(here / f'{i}.soma.json', 'w'))
        print(f'{r["name"]}: {r["samples"]} takes in {time.time() - began:.0f} s', flush=True)
    if failed:
        sys.exit(f'not made (the GPU had no room): {", ".join(failed)}')


def line(path, frames, fps):
    """A root2d constraint: the hips' (x, z) each frame, straight ahead (+z), speeding up evenly over the ramp."""
    speed, ramp = path['speed'], path['ramp']
    def along(t):
        return speed * t * t / (2 * ramp) if t < ramp else speed * (t - ramp / 2)
    return {'type': 'root2d', 'frame_indices': list(range(frames)),
            'smooth_root_2d': [[0.0, along(f / fps)] for f in range(frames)]}


def load():
    import torch
    from peft import PeftModel
    from transformers import AutoTokenizer, BitsAndBytesConfig
    from kimodo import load_model
    from kimodo.model.llm2vec.llm2vec import LLM2Vec
    from kimodo.model.llm2vec.llm2vec_wrapper import LLM2VecEncoder
    from kimodo.model.llm2vec.models.bidirectional_llama import LlamaBiModel
    from kimodo.model.load_model import TEXT_ENCODER_PRESETS

    # As LLM2Vec.from_pretrained builds it (bidirectional Llama, MNTP's adapter merged in, the supervised one on
    # top), but 4-bit, and the adapters put on by peft: transformers' own adapter loading fails on a 4-bit model.
    preset = TEXT_ENCODER_PRESETS['llm2vec']['kwargs']
    mntp, supervised = fetch(preset['base_model_name_or_path']), fetch(preset['peft_model_name_or_path'])
    tokenizer = AutoTokenizer.from_pretrained(mntp)
    tokenizer.pad_token, tokenizer.padding_side = tokenizer.eos_token, 'left'
    llama = LlamaBiModel.from_pretrained(
        LLAMA, quantization_config=BitsAndBytesConfig(load_in_4bit=True, bnb_4bit_compute_dtype=torch.float16),
        dtype=torch.float16, device_map='cuda:0')
    llama.config._name_or_path = 'meta-llama/Meta-Llama-3-8B-Instruct'  # what LLM2Vec reads to format Llama 3's prompt
    llama = PeftModel.from_pretrained(llama, mntp).merge_and_unload()
    llama = PeftModel.from_pretrained(llama, supervised)
    encoder = LLM2VecEncoder.__new__(LLM2VecEncoder)
    encoder.llm_dim = preset['llm_dim']
    encoder.model = LLM2Vec(model=llama, tokenizer=tokenizer)
    encoder._device = 'cuda:0'
    return load_model(MODEL, device='cuda:0', text_encoder=encoder)


def fetch(repo):
    """One of LLM2Vec's adapters (and the MNTP one's tokenizer), copied locally."""
    from huggingface_hub import snapshot_download
    here = ROOT / '.output/motion/text' / repo.split('/')[-1]
    snapshot_download(repo, local_dir=here)
    return str(here)


if __name__ == '__main__':
    main()
