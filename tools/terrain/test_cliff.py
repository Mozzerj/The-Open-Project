"""Public recipe regressions for connected slopes, deterministic relief and seams."""
import json
from pathlib import Path
import tempfile
import unittest
import numpy as np
import cliff


class CliffTest(unittest.TestCase):
    def setUp(self):
        self.cfg=json.loads((Path(__file__).resolve().parents[2]/'docs/authoring/fjell/cliff.json').read_text())
        self.cfg.update(version=1,length_m=28,toe_m=[14,34])
        self.cfg['throw_m']=0
        self.z,self.x=np.mgrid[0:96:2,0:96:2]

    def bake(self,grade):
        records=[]
        with tempfile.TemporaryDirectory() as d:
            path=Path(d)/'cliff.json'
            path.write_text(json.dumps(self.cfg))
            cliff.bake(path,lambda *r:records.append(r),self.x,self.z,self.x*grade,
                       np.zeros_like(self.x,dtype=float),np.ones_like(self.x))
        return records

    def test_gate(self):
        self.assertFalse(self.bake(1))
        grade=np.full_like(self.x,8)
        grade[21]=0
        self.assertFalse(self.bake(grade))
        self.cfg['toe_m']=[14,36]
        with self.assertRaises(ValueError):
            self.bake(8)

    def test_curved(self):
        self.cfg.update(version=2,length_m=52)
        record,=self.bake(3)
        kind,run,_,_,length,n,rows,_,_,*data=record
        self.assertEqual((kind,length),('escarpment',52))
        depth=np.array(data).reshape(rows+1,1+n*length//2)
        self.assertFalse(depth[[0,-1]].any() or depth[:,[0,-1]].any())
        self.assertFalse(self.bake(.4))
        self.cfg.update(run_m=32)
        with self.assertRaises(ValueError):
            self.bake(3)

    def test_joint_profile(self):
        self.cfg.update(version=2,length_m=52)
        first=self.bake(3)
        self.assertEqual(first,self.bake(3))
        self.cfg['joints']['wear']=1
        self.assertNotEqual(first,self.bake(3))
        self.cfg['joints']['split_m']=[4,1]
        with self.assertRaises(ValueError):
            self.bake(3)

    def test_chart(self):
        record,=self.bake(8)
        self.assertEqual([record],self.bake(8))
        _,_,_,length,n,rows,_,_,*data=record
        d=np.array(data).reshape(rows+1,1+n*length//2)
        self.assertFalse(d[[0,-1]].any() or d[:,[0,-1]].any())
        self.assertGreater(np.ptp(d),500)
        depth=2000*np.linspace(0,1,rows+1)[:,None]-d
        self.assertTrue((depth>=0).all() and (depth<=2000).all())
        self.assertLess(np.diff(depth,axis=0).min(),0)
