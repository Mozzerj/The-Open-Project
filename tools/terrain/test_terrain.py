"""Offline regression tests for survey authors. Exercise the public writer,
optional GDAL import and terrain operations without requiring a game build.
"""
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

import numpy as np

import author
import grid
import roads


class TerrainTests(unittest.TestCase):
    def test_contour(self):
        # A route across a convex hill should bend around its crest.
        line = np.array([[200., 500.], [1800., 500.]])
        def hill(xy):
            return 90*np.exp(-np.sum((xy-[1000,510])**2, axis=-1)/140**2)
        def clear(xy):
            return np.zeros(xy.shape[:-1])
        straight = roads.corridor(line, 240, .06, clear, clear)
        bent = roads.corridor(line, 240, .06, hill, clear)
        np.testing.assert_allclose(straight[:,1], 500)
        np.testing.assert_allclose(bent[[0,-1]], line)
        self.assertLess(hill(bent).max(), .4*hill(straight).max())

    def test_spill(self):
        h = np.zeros((7, 7))
        h[1:-1, 1:-1] = 9
        h[2:-2, 2:-2] = 1
        h[1, 3] = 3
        self.assertEqual(author.fill(h)[3, 3], 3)

    def test_sediment(self):
        h = np.zeros((41, 41), dtype='f')
        h[20, 20] = 100
        author.erode(h, 16)
        self.assertLess(h.max(), 100)
        self.assertAlmostEqual(float(h.sum()), 100, places=3)

    def test_grid(self):
        with tempfile.TemporaryDirectory() as t:
            path = Path(t)/'out.map'
            grid.write(path, np.arange(9).reshape(3, 3), 1024)
            self.assertEqual(path.read_text().splitlines()[-3], "0.00 1.00 2.00")
            with self.assertRaises(ValueError):
                grid.write(path, np.full((3, 3), np.nan), 1024)

    @unittest.skipUnless(shutil.which('gdal_translate') and shutil.which('gdalwarp'), 'optional GDAL')
    def test_import(self):
        with tempfile.TemporaryDirectory() as t:
            src = Path(t)/'trial.asc'
            dst = src.with_suffix('.tif')
            src.write_text('ncols 3\nnrows 3\nxllcenter 298976\nyllcenter 6998976\n'
                           'cellsize 1024\nNODATA_value -9999\n1 2 3\n4 5 6\n7 8 9\n')
            subprocess.run(['gdal_translate', '-q', '-a_srs', 'EPSG:3067', src, dst], check=True)
            result = grid.import_dem(dst, 'EPSG:3067', (300000, 7000000), 1024, 3)
            np.testing.assert_array_equal(result.ravel(), np.arange(1, 10))
            with self.assertRaises(ValueError):
                grid.import_dem(dst, 'EPSG:3067', (300000, 7000000), 4096, 3)


if __name__ == '__main__':
    unittest.main()
