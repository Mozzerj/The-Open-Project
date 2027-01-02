"""Fit cutout coverage in a four-view tree atlas before packaging.

Creators can run this on any 256-square RGBA8 crown mip chain. Only
alpha in sparse, under-covered views changes. The render and shadow
passes can then share one cutoff without extra texture reads.
"""
import argparse
from pathlib import Path


def samples(alpha, size, view, steps):
    """Histogram of bilinear alpha across one view, including edge samples."""
    histogram = [0] * 256
    stride = size // 4
    # Sample subtexel centres on the same repeating grid as the sampler.
    weights = range(1, 2 * steps, 2)
    den = 2 * steps
    for y in range(size):
        for x in range(view * stride, (view + 1) * stride):
            j = (y + 1) % size
            k = min(x + 1, (view + 1) * stride - 1)  # Never borrow a neighbouring view.
            a, b = alpha[y * size + x], alpha[y * size + k]
            c, d = alpha[j * size + x], alpha[j * size + k]
            if a == b == c == d:
                histogram[a] += steps * steps
                continue
            for v in weights:
                left, right = a * den + v * (c - a), b * den + v * (d - b)
                for u in weights:
                    value = (left * den + u * (right - left) + den * den // 2) // (den * den)
                    histogram[value] += 1
    return histogram


def correct(data):
    if len(data) != 349524:
        raise ValueError("Expected nine RGBA8 levels from 256 to 1")
    base = data[3:256 * 256 * 4:4]
    for view in range(4):
        ref = samples(base, 256, view, 2)
        target = sum(ref[128:]) / sum(ref)
        if not 0 < target < .06:
            continue
        # Keep high resolution artwork and already adequate views intact.
        for size in (64, 32):
            offset = (256 ** 2 - size ** 2) * 4 // 3
            alpha = data[offset * 4 + 3:(offset + size * size) * 4:4]
            hist = samples(alpha, size, view, 512 // size)
            count = sum(hist[128:])
            goal = target * sum(hist)
            if count >= goal * .95:
                continue
            # Limit gain to a third, never add coverage to empty texels.
            cutoff = min(range(128, 95, -1), key=lambda i: abs(sum(hist[i:]) - goal))
            if cutoff == 128:
                continue
            for y in range(size):
                start = offset + y * size + view * (size // 4)
                for texel in range(start, start + size // 4):
                    i = texel * 4 + 3
                    data[i] = min(255, round(data[i] * 128 / cutoff))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    data = bytearray(args.source.read_bytes())
    correct(data)
    with args.output.open("xb") as out:
        out.write(data)
