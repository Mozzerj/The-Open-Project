"""Exercise the public review metrics on exact planes and invalid surveys.
These compiler tests need NumPy and SciPy. No GDAL or reference grid required.
"""
import unittest
import numpy as np
import terrain_profiles as profiles


class TerrainProfileTests(unittest.TestCase):
    def test_known_slope(self):
        h=np.indices((513,513),dtype=float)[1]*16.
        (window,)=profiles.windows(h,8)
        np.testing.assert_array_equal(window[0],32+64*np.arange(128))
        stats=profiles.metrics(window)
        self.assertAlmostEqual(stats[1],np.degrees(np.arctan(2.)))
        self.assertEqual(stats[3],100)
        self.assertAlmostEqual(stats[4],0,places=5)
        np.testing.assert_allclose(stats,profiles.metrics(9000+window.T),atol=1e-5)

    def test_neighbouring_windows(self):
        h=np.indices((257,257),dtype=float)[0]*32
        windows=list(profiles.windows(h,32))
        self.assertEqual(len(windows),4)
        self.assertEqual([window[0,0] for window in windows],[16,16,4112,4112])
        self.assertTrue(np.isnan(profiles.metrics(np.zeros((128,128)))[4]))

    def test_reject_invalid_surveys(self):
        for step,n in [(32,128),(8,512),(3,513)]:
            with self.assertRaises(ValueError):
                next(profiles.windows(np.zeros((n,n)),step))
        with self.assertRaises(ValueError):
            profiles.metrics(np.full((128,128),np.nan))
