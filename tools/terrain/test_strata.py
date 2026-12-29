"""Small synthetic mountains for the public local bed compiler.
Check differential wear, protected samples, mesh limits and source paths."""
from pathlib import Path
import json
import tempfile
import unittest
import numpy as np
import strata


class LocalBeds(unittest.TestCase):
    def setUp(self):
        self.folder=Path(__file__).resolve().parents[2]/'docs/authoring/fjell'
        self.cfg=json.loads((self.folder/'strata.json').read_text())
        self.design=json.loads((self.folder/'design.json').read_text())
        self.z,self.x=np.mgrid[:128:2,:128:2].astype('f')
        self.h=1000+self.x
        self.weight=np.ones_like(self.x)
        self.weight[:4]=self.weight[-4:]=0
        self.weight[:,:4]=self.weight[:,-4:]=0

    def cut(self,paint):
        return strata.carve(self.cfg,self.x,self.z,self.h,.5,paint,self.weight)

    def test_layers(self):
        strata.validate(self.cfg,self.design)
        hard=self.cut(1)[0]
        soft=self.cut(-1)[0]
        self.assertLess(soft.mean(),hard.mean()-3)
        self.assertTrue(np.all(soft[self.weight==0]==0))
        cut,talus,_=self.cut(0)
        self.assertGreater(talus.max(),0)
        self.assertTrue(np.array_equal(cut,self.cut(0)[0]))
        self.cfg['bands']=[[.8,1],[.5,0]]
        with self.assertRaises(ValueError):
            strata.validate(self.cfg,self.design)

    def test_resource_paths(self):
        with tempfile.TemporaryDirectory() as d:
            root=Path(d)
            for unsafe in ['../outside.json','C:\\other.json','sub/file.json']:
                self.cfg['boulder']['mesh']=unsafe
                (root/'strata.json').write_text(json.dumps(self.cfg))
                with self.assertRaises(ValueError):
                    strata.inputs(root)

    def test_mesh(self):
        result=[]
        strata.skin(self.folder/self.cfg['boulder']['mesh'],lambda *row:result.append(row))
        self.assertEqual(len(result),2)
        self.assertGreater(result[0][3],result[1][3])
        bad={'vertices':[[0,0,0],[1,0,0],[0,0,1]],'indices':[0,1,3]}
        with tempfile.TemporaryDirectory() as d:
            source=Path(d)/'bad.json'
            source.write_text(json.dumps({'levels':[bad,bad]}))
            with self.assertRaises(ValueError):
                strata.skin(source,lambda *row:None)
