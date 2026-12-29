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

    def test_morphology(self):
        baseline=self.bake()
        m=dict(aspect_deg=90,contrast=0,shoulder=0,coherence=0,apron=0)
        self.spec['morphology']=m
        np.testing.assert_array_equal(baseline,self.bake())
        m['apron']=.5
        b=self.bake()
        self.assertTrue(np.all(b>=baseline))
        self.assertGreater(b.mean(),baseline.mean())
        for patch in [dict(extra=1),dict(contrast=.36),dict(shoulder=-1),dict(coherence=True),
                      dict(apron=1.01),dict(aspect_deg=float('nan'))]:
            with self.assertRaises(ValueError):
                ridges.validate(dict(self.spec,morphology=dict(m,**patch)),2)

    def test_aspect_is_independent_of_guide_direction(self):
        self.spec.update(reach=0,toe=0,morphology=dict(
            aspect_deg=90,contrast=.2,shoulder=0,coherence=0,apron=0))
        line=self.spec['lines'][0]
        line.update(points=[[.25,1,400],[1.75,1,400]])
        b=self.bake()
        self.assertGreater(b[135,125],b[115,125])
        line['points'].reverse()
        np.testing.assert_allclose(self.bake(),b,atol=.001)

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

    def test_structure(self):
        before=self.bake()
        options=dict(asymmetry=0,irregularity=0,foundation_m=0,blend_m=0,floor_grade=0)
        self.spec['structure']=options
        np.testing.assert_array_equal(self.bake(),before)
        options.update(foundation_m=100,blend_m=32)
        broad=self.bake()
        self.assertTrue(np.all(broad>=before))
        self.assertEqual(broad.max(),before.max())
        options.update(asymmetry=.35,irregularity=.8)
        np.testing.assert_array_equal(self.bake(),self.bake())
        self.assertGreater(abs(self.bake()-broad).max(),5)
        for key,value in [('asymmetry',2),('irregularity',-1),('foundation_m',15),
                          ('blend_m',101),('floor_grade',float('nan')),('unknown',1)]:
            self.spec['structure']=dict(options,**{key:value})
            with self.assertRaises(ValueError):
                self.bake()

    def test_warped_bounds(self):
        # Include a fold and a distant outlier in each axis. The bounds
        # must retain every sample of a full-grid reference calculation.
        from unittest.mock import patch
        z,x=np.mgrid[:129,:129].astype('f')*.016
        x+=.23*np.sin(15*x+z)
        z+=.3*np.sin(18*z-x)
        x[10,1]=z[1,10]=1.1
        self.spec['structure']=dict(asymmetry=.4,irregularity=.75,
                                    foundation_m=110,blend_m=32,floor_grade=.5)
        actual=np.zeros_like(x)
        expected=np.zeros_like(x)
        ridges.apply(actual,x,z,self.spec,1,16)
        with patch.object(ridges,'_bounds',return_value=lambda *args:slice(None)):
            ridges.apply(expected,x,z,self.spec,1,16)
        np.testing.assert_array_equal(actual,expected)

    def test_floor_mask_preserves_sharp_summit(self):
        # This fresh seed produced a 93 m one-cell peak when the grade
        # mask cancelled opposing slopes. Check local relief in metres.
        import json
        from pathlib import Path
        from scipy.ndimage import median_filter
        import geology
        folder=Path(__file__).parent/'fixtures'/'mountains'/'natural'
        d=json.loads((folder/'A.json').read_text())
        d['seed']=237069
        bed=geology.terrain(folder,d)[0]
        self.assertLess(float(np.max(bed-median_filter(bed,3))),30)
