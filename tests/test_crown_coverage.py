"""Verify the public offline crown filter with synthetic and packaged views.

The Vulkan shaders sample alpha at 0.5. Check the filtered footprint,
not just the number of stored texels above that cutoff.
"""
import sys
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
from crown_coverage import correct, samples


class Coverage(unittest.TestCase):
    def test_sparse_sector(self):
        data = bytearray(349524)
        # A modded cutout with one thin trunk, a neighbouring opaque
        # sector and two empty views. Shrinking the trunk loses all pixels.
        for size in (256, 64, 32):
            offset = (256**2 - size**2) * 4 // 3
            for y in range(size // 2):
                for x in range(size // 2):
                    if x >= size // 4 or x == size // 8:
                        data[4 * (offset + y * size + x) + 3] = 255 if size == 256 or x >= size // 4 else 120
        original = data[:]
        correct(data)
        self.assertTrue(data != original)
        self.assertEqual(data[:4 * (256**2 + 128**2)], original[:4 * (256**2 + 128**2)])
        for i, (old, new) in enumerate(zip(original, data)):
            if new != old:
                self.assertEqual(i % 4, 3)
                self.assertEqual(old, 120)
                self.assertTrue(old < new <= 160)
        with self.assertRaises(ValueError):
            correct(data[:-4])

    def test_shipped_mips(self):
        for i in range(4):
            source = (ROOT / f"assets/trees/crown{i}.rgba").read_bytes()
            copy = bytearray(source)
            correct(copy)
            self.assertTrue(copy == source, f"Repeated correction on crown{i}")
            for view in range(4):
                def area(size):
                    offset = (256**2 - size**2) * 4 // 3
                    alpha = source[4 * offset + 3:4 * (offset + size**2):4]
                    histogram = samples(alpha, size, view, 512 // size)
                    return sum(histogram[128:]) / sum(histogram)
                base = area(256)
                for size in (64, 32):
                    with self.subTest(atlas=i, view=view, size=size):
                        self.assertTrue(.85 * base < area(size) < 1.2 * base)


if __name__ == "__main__":
    unittest.main()
