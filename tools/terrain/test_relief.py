"""Synthetic World 2B compiler checks. Exercise diagonal faces, author
protection, local cache reuse and real triangle error without a full bake."""
import io
import json
from pathlib import Path
import tempfile
import unittest
import numpy as np
import mountains
import relief
import terrain_error


class Refinement(unittest.TestCase):
    def setUp(self):
        path=Path(__file__).resolve().parents[2]/'docs/authoring/fjell'
        self.cfg=json.loads((path/'strata.json').read_text())
        self.profile=json.loads((path/'cliff.json').read_text())
        self.z,self.x=np.mgrid[:9,:9].astype('f')*16
        self.safe=np.ones_like(self.x,bool)
        self.end=np.array([128,128])

    def test_diagonal_chains(self):
        # Neither component reaches the 62 degree limit by itself.
        h=self.x*1.6+self.z*1.4
        target=io.BytesIO()
        self.profile['automatic']['sustain_m']=96
        mountains.connected(target,self.profile,h,self.safe,self.end,self.end,{},.07)
        self.assertEqual(target.getvalue().count(b'bed_strip '),16)
        self.safe[4,:]=False
        target=io.BytesIO()
        mountains.connected(target,self.profile,h,self.safe,self.end,self.end,{},.07)
        self.assertFalse(target.getvalue())

    def test_cache_and_edits(self):
        with tempfile.TemporaryDirectory() as directory:
            cache=Path(directory)
            def build(h):
                output=io.BytesIO()
                pages=relief.bake(output,cache,self.cfg,h,self.safe*.7,0,self.safe,
                                  np.full((*h.shape,4),78,'u1'),self.end,self.end)
                return output.getvalue(),pages
            first,pages=build(self.x*1.6)
            self.assertEqual(len(pages),16)
            stamp=(cache/'0-0.bin').stat().st_mtime_ns
            self.assertEqual(build(self.x*1.6)[0],first)
            self.assertEqual(stamp,(cache/'0-0.bin').stat().st_mtime_ns)
            edited,pages=build(self.x*.87)
            self.assertNotEqual(edited,first)
            self.assertEqual(pages[0,0].shape,(8,8))
            self.assertFalse(build(self.x*0)[0])

    def test_error_at_missed_crest(self):
        h=np.zeros((65,65),'f')
        h[1,3]=12
        e,lo,hi=terrain_error.measure(h,4)
        self.assertEqual((e.item(),lo.item(),hi.item()),(12,0,12))
        h=np.add.outer(np.arange(65),np.arange(65))
        self.assertFalse(terrain_error.measure(h,4)[0].any())

    def test_invalid_refinement(self):
        for key in ('passes','transport','quantum_m','cut_m'):
            cfg=dict(self.cfg,refinement=dict(self.cfg['refinement'],**{key:0}))
            with self.assertRaises(ValueError):
                relief.validate(cfg,dict(step=16,half_extent=1024))
