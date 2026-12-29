"""Exercise the public regional recipe on tiny surveys in every orientation."""
import json
from pathlib import Path
import unittest
import numpy as np
import mountains


class Mountains(unittest.TestCase):
    def setUp(self):
        folder=Path(__file__).resolve().parents[2]/'docs/authoring/fjell'
        self.cfg=json.loads((folder/'cliff.json').read_text())
        self.cfg['automatic']={'sustain_m':12}
        self.material=json.loads((folder/'strata.json').read_text())
        self.z,self.x=np.mgrid[:3,:3].astype('f')*16
        self.safe=np.ones_like(self.x,bool)

    def bake(self,bed):
        result=[]
        mountains.walls(lambda *args:result.append(args),self.cfg,bed,self.safe,16,(32,32),(64,64))
        return result

    def test_turns(self):
        for turn,h in enumerate((self.x,self.z,-self.x,-self.z)):
            result=self.bake(500+2*h)
            self.assertEqual(result,self.bake(500+2*h))
            (face,)=result
            self.assertEqual(face[:3],('bed_face',turn,8))
            self.assertEqual(face[5],28)

    def test_no_cut(self):
        self.assertFalse(self.bake(self.x))
        self.safe[1,1]=False
        self.assertFalse(self.bake(2*self.x))
        self.cfg['automatic']['sustain_m']=13
        with self.assertRaises(ValueError):
            self.bake(self.x)

    def test_cover(self):
        self.safe[0,0]=False
        cover=mountains.cover(self.material,2*self.x,0,.8,self.safe,16)
        self.assertEqual(cover.shape,(3,3,4))
        self.assertEqual(list(cover[0,0]),[33,33,33,78])
        self.assertGreater(cover[1,1,0],33)
        self.assertEqual(cover[1,1,3],33)
