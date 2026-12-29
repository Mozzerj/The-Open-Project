"""Authoring regressions for ridge guides and spurs used by World 2 bakes."""
import copy
import unittest
import numpy as np
import ridges


class RidgeTests(unittest.TestCase):
    def setUp(self):
        self.spec = dict(spacing_m=150, reach=1, drop=.6, secondary=.4, toe=.6,
                         lines=[dict(grade=1, points=[[.25,1,420],[1,1,690],[1.75,1,250]])])

    def bake(self, seed=3):
        z,x=np.mgrid[:251,:251].astype('f')*.008
        bed=np.zeros_like(z)
        ridges.validate(self.spec,2)
        ridges.apply(bed,x,z,self.spec,seed,8)
        return bed

    def test_crest_and_floor(self):
        self.spec.update(reach=0,toe=0)
        b=self.bake()
        self.assertAlmostEqual(float(b[125,125]),690,places=3)
        self.assertEqual(b[0,125],0)
        self.assertTrue(np.all(b>=0))
        self.spec['toe']=.65
        soft=self.bake()
        self.assertGreater(soft[50,125],b[50,125])
        self.assertEqual(soft[125,125],b[125,125])

    def test_seed_and_support(self):
        b=self.bake()
        np.testing.assert_array_equal(b,self.bake())
        self.assertGreater(np.max(abs(b-self.bake(7))),5)
        self.spec['reach']=0
        self.assertTrue(np.all(b>=self.bake()))
        np.testing.assert_array_equal(self.bake(),self.bake(7))

    def test_sweep_against_dense_samples(self):
        self.spec.update(reach=0,toe=0)
        b=self.bake()
        pts=np.array(self.spec['lines'][0]['points'])*[1000,1000,1]
        samples=np.concatenate([np.linspace(a,c,4001) for a,c in zip(pts,pts[1:])])
        x,z,h=samples.T
        for i,j in [(126,100),(144,157),(166,113),(42,108),(113,196)]:
            self.assertAlmostEqual(float(b[j,i]),max(0,np.max(h-np.hypot(x-i*8,z-j*8))),delta=.01)

    def test_bad_recipe(self):
        for patch in [dict(drop=0),dict(toe=2),dict(reach=float('nan')),dict(secondary=-1),
                      dict(spacing_m=0),dict(lines=[]),dict(unknown=1)]:
            with self.assertRaises(ValueError):
                ridges.validate(dict(self.spec,**patch),2)
        for point in [[.25,1,420],[.25,1,700],[3,1,0],[0,1,-1],[1,1]]:
            spec=copy.deepcopy(self.spec)
            spec['lines'][0]['points'][1]=point
            with self.assertRaises(ValueError):
                ridges.validate(spec,2)

    def test_bench(self):
        line=self.spec['lines'][0]
        self.spec.update(reach=0,toe=0)
        line.update(half_width_m=80,points=[[.25,1,320],[1.75,1,320]])
        bed=self.bake()
        np.testing.assert_allclose(bed[115:136,125],320,atol=.001)
        self.assertAlmostEqual(float(bed[140,125]),280,places=3)
        line['half_width_m']=-1
        with self.assertRaises(ValueError):
            self.bake()
