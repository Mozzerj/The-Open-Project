"""Public map compiler regressions for historical erosion. NumPy measures
ice and sediment conservation and checks brush boundaries on synthetic ground."""
import json
from pathlib import Path
import tempfile
import unittest
import numpy as np
from scipy import ndimage as nd
import author
import erosion
import layers


class ErosionTests(unittest.TestCase):
    def setUp(self):
        self.folder = Path(__file__).resolve().parents[2]/'docs/authoring/fjell'
        self.design = json.loads((self.folder/'design.json').read_text())
        self.cfg = erosion.settings(self.folder,self.design)

    def test_ice_moves_downhill_without_wrapping(self):
        h = np.full((32,32),500,dtype='f')
        h[0,15] = 1500
        cfg = dict(self.cfg['ice'],steps=1,initial_m=120,accumulation_m=0,melt_m=0,
                   inherited_surface_m=0,snowline_m=1000,transition_m=500)
        ice,speed = erosion.ice_flow(h,cfg)
        self.assertEqual(ice.sum(),120)
        self.assertTrue(np.all(ice>=0))
        self.assertGreater(ice[1,15],0)
        self.assertEqual(ice[-1,15],0)
        self.assertGreater(speed.max(),0)

    def test_rock_and_ice(self):
        h = np.linspace(1100,1900,33,dtype='f')[None,:].repeat(33,axis=0)
        mask = np.ones_like(h,dtype=bool)
        mask[10] = False
        cut,till,ice = erosion.glacier(h,.5,mask,64,self.cfg['ice'])
        hard,_,_ = erosion.glacier(h,.1,mask,64,self.cfg['ice'])
        self.assertGreater(cut.sum(),hard.sum())
        self.assertGreater(till.sum(),0)
        self.assertLess(till.sum(),cut.sum())
        self.assertFalse(cut[10].any() or till[10].any())
        self.assertTrue(np.all(ice>=0))

    def test_lateral_quarrying(self):
        # Symmetrical trough. The centre and the protected bank must not
        # move when the new control changes. Downstream can still move till.
        h = np.broadcast_to(1020+abs(np.arange(-20,21,dtype='f')[None,:])*25.6,(41,41))
        mask = np.ones_like(h,dtype=bool)
        mask[:,:20] = False
        recipe = dict(self.cfg['ice'],steps=48,snowline_m=1040,transition_m=410,
                      initial_m=86,inherited_surface_m=0,width_m=180,flow=.88)
        def cut(quarry=None,flow=.88):
            cfg = dict(recipe,flow=flow)
            if quarry is not None:
                cfg['quarry_m']=quarry
            return erosion.glacier(h,.8,mask,32,cfg)[0]
        before=cut()
        np.testing.assert_array_equal(before,cut(0))
        np.testing.assert_array_equal(cut(flow=0),cut(20,flow=0))
        bank=cut(20)-before
        self.assertGreater(bank[20,24],1)
        self.assertAlmostEqual(bank[20,20],0,places=4)
        self.assertFalse(bank[:,:20].any())
        self.assertLessEqual(bank.max(),16)

    def test_stream_budget(self):
        h = np.full((33,33),500,'f')
        h[:,10:] += np.arange(23)*14
        mask = np.ones_like(h,dtype=bool)
        cut,deposit = erosion.rivers(h,h*0,.6,mask,64,self.cfg['water'],author.fill)
        self.assertGreater(cut.sum(),0)
        self.assertGreater(deposit.sum(),0)
        self.assertLessEqual(deposit.sum(),cut.sum())
        dry = dict(self.cfg['water'],rain=0,melt=0)
        self.assertFalse(any(a.any() for a in erosion.rivers(h,h*0,.6,mask,64,dry,author.fill)))

    def test_talus(self):
        h = np.full((21,21),1300,'f')
        h[10,10] += 50
        mask = np.ones_like(h,dtype=bool)
        mask[9,10] = False
        loose = np.zeros_like(h)
        before = h.sum(dtype=float)
        erosion.scree(h,loose,np.full_like(h,.6),mask,mask,16,self.cfg['weathering'])
        self.assertAlmostEqual(h.sum(dtype=float),before,places=3)
        self.assertLess(h[10,10],1350)
        self.assertEqual(h[9,10],1300)
        self.assertTrue(np.all(loose>=0))

    def test_protected_interpolation(self):
        protected = np.zeros((65,65),bool)
        protected[25:31,30:42] = True
        gain = np.ones_like(protected,dtype='f')
        layers.protect(gain,protected,16,64,guard=2)
        fine = nd.zoom(gain,513/65,order=1)
        self.assertFalse(fine[196:245,236:333].any())
        self.assertEqual(gain[1,1],1)
        self.assertGreater(gain[25,44],0)
        self.assertLess(gain[25,44],1)

    def test_disable_and_validate(self):
        with tempfile.TemporaryDirectory() as tmp:
            folder = Path(tmp)
            self.assertIsNone(erosion.settings(folder,self.design))
            p = folder/'erosion.json'
            for invalid in [dict(self.cfg['ice'],steps=1000),dict(self.cfg['ice'],flow=-1),
                            dict(self.cfg['ice'],quarry_m=-1),dict(self.cfg['ice'],quarry_m=True),
                            dict(self.cfg['ice'],width_m=float('nan'))]:
                p.write_text(json.dumps(dict(self.cfg,ice=invalid)))
                with self.assertRaises(ValueError):
                    erosion.settings(folder,self.design)
            p.write_text(json.dumps(dict(self.cfg,ice=None,water=None,weathering=None)))
            cfg = erosion.settings(folder,self.design)
            h = np.full((33,33),1400,'f')
            bed,deposit = erosion.evolve(folder,self.design,h,np.zeros_like(h,'B'),
                                         np.zeros_like(h,bool),cfg,author.fill)
            np.testing.assert_array_equal(h,bed)
            self.assertFalse(deposit.any())


if __name__=='__main__':
    unittest.main()
