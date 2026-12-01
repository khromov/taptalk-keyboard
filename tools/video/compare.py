#!/usr/bin/env python3
"""Compare two takes frame by frame: are they the same pixels?

  compare.py DIR_A DIR_B        exit status 0 if every frame_*.png is identical in both, 1 otherwise

Prints the frame count of each, how many frames differ, and for the first few that do: how many pixels and where.
"""
import glob
import os
import sys

import numpy as np
from PIL import Image


def frames(d):
    return sorted(os.path.basename(p) for p in glob.glob(os.path.join(d, "frame_*.png")))


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    a, b = sys.argv[1:]
    fa, fb = frames(a), frames(b)
    print(f"{a}: {len(fa)} frames\n{b}: {len(fb)} frames")
    same = differ = 0
    for name in sorted(set(fa) & set(fb)):
        x = np.asarray(Image.open(os.path.join(a, name)).convert("RGB"))
        y = np.asarray(Image.open(os.path.join(b, name)).convert("RGB"))
        if x.shape == y.shape and np.array_equal(x, y):
            same += 1
            continue
        differ += 1
        if differ <= 5:
            if x.shape != y.shape:
                print(f"  {name}: sizes {x.shape} and {y.shape}")
            else:
                d = np.any(x != y, axis=2)
                ys, xs = np.nonzero(d)
                print(f"  {name}: {d.sum()} pixels differ, within x {xs.min()}..{xs.max()}, y {ys.min()}..{ys.max()}")
    only = len(set(fa) ^ set(fb))
    print(f"identical: {same}, different: {differ}, in one only: {only}")
    sys.exit(0 if differ == 0 and only == 0 and fa else 1)


if __name__ == "__main__":
    main()
