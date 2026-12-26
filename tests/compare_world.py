"""Compare forest.cpp PPM routes for renderer reviews using the standard library.

Pass reference and candidate capture prefixes. Report differing pixel counts,
mean absolute channel error and peak change. Default to exact comparisons.
"""
import argparse
from pathlib import Path


def read(prefix, label):
    data = Path(f"{prefix}{label}.ppm").read_bytes()
    header, dimensions, maximum, pixels = data.split(b"\n", 3)
    if (header, dimensions, maximum) != (b"P6", b"1280 720", b"255") or len(pixels) != 1280*720*3:
        raise ValueError(f"Invalid capture {prefix}{label}")
    return pixels


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("reference")
    parser.add_argument("candidate")
    parser.add_argument("--tolerance", type=int, default=0, help="maximum permitted channel difference")
    parser.add_argument("--report-surround", action="store_true",
                        help="report PiP surroundings separately and gate only the magnified area for that shot")
    args = parser.parse_args()
    failed = False
    for name in "flight ground scope prone vehicle travel verge pip return 0 1 2".split():
        old, new = read(args.reference, name), read(args.candidate, name)
        peak = changed = total = 0
        if old != new:
            delta = bytes(abs(a-b) for a, b in zip(old, new))
            peak, total = max(delta), sum(delta)
            changed = sum(bool(a or b or c) for a, b, c in zip(delta[0::3], delta[1::3], delta[2::3]))
        print(name, "pixels", changed, "mean", round(total/len(old), 6), "peak", peak)
        if name == "pip" and args.report_surround and old != new:
            # Match the renderer's radius and pixel centres, including the rim on the lens side.
            lens_peak = 0
            for y in range(720):
                for x in range(1280):
                    if (x-639.5)**2 + (y-359.5)**2 <= 288**2:
                        i = 3*(y*1280+x)
                        lens_peak = max(lens_peak, *delta[i:i+3])
            print("pip lens peak", lens_peak, "review surroundings manually")
            peak = lens_peak
        failed |= peak > args.tolerance
    return int(failed)


if __name__ == "__main__":
    raise SystemExit(main())
