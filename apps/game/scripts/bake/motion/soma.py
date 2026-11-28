"""
Kimodo's takes (generate.py writes them: NVIDIA's text-to-motion model, its outputs ours) as cycles.py reads a BVH:
each frame, where each joint is, named as 100STYLE's are. A .soma.json: the SOMA skeleton's 77 joints, in metres,
Y up, 30 frames a second, as Kimodo's posed_joints; read here with nothing but the standard library, so cycles.py
and clip.py stay runnable without Kimodo's environment.
"""
import json

# Each of 100STYLE's joints, as a SOMA joint (where it starts), as fbx.py has Mixamo's.
BONES = {
    'Hips': 'Hips', 'Chest': 'Spine1', 'Chest4': 'Chest', 'Neck': 'Neck1', 'Head': 'Head', 'Head_end': 'HeadEnd',
    'RightShoulder': 'RightArm', 'RightElbow': 'RightForeArm', 'RightWrist': 'RightHand',
    'LeftShoulder': 'LeftArm', 'LeftElbow': 'LeftForeArm', 'LeftWrist': 'LeftHand',
    'RightHip': 'RightLeg', 'RightKnee': 'RightShin', 'RightAnkle': 'RightFoot', 'RightToe': 'RightToeBase',
    'LeftHip': 'LeftLeg', 'LeftKnee': 'LeftShin', 'LeftAnkle': 'LeftFoot', 'LeftToe': 'LeftToeBase',
}


def read(path):
    """(names, P, fps): our joint names, and each frame's positions in that order."""
    take = json.load(open(path))
    at = {name: k for k, name in enumerate(take['joints'])}
    missing = [b for b in BONES.values() if b not in at]
    if missing:
        raise ValueError(f'{path}: no SOMA joint {", ".join(missing)}')
    if len(take['frames'][0]) != len(at):
        raise ValueError(f'{path}: {len(at)} joints named, {len(take["frames"][0])} a frame')
    names = list(BONES)
    P = [[frame[at[BONES[n]]] for n in names] for frame in take['frames']]
    return names, P, float(take['fps'])
