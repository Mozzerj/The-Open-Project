"""World 2 network regressions. Use the public recipes and the real priority
flood so a visually plausible cut cannot silently disconnect a catchment."""
import json
from pathlib import Path
import tempfile
import unittest

import numpy as np

import author
import geology
import networks


class NetworkTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.folder = Path(self.temp.name)
        source = Path(__file__).parent/'fixtures'/'mountains'/'networks'/'E.json'
        self.design = json.loads(source.read_text())
        self.cfg = self.design['geology']['networks']
        self.design.update(step=8, half_extent=1024)
        z,x = np.mgrid[:257,:257].astype('f')*8
        self.bed = 400+(2048-z)*.45+abs(x-1024)*.69
        self.rock = np.zeros_like(x, dtype='uint8')
        self.safe = np.zeros_like(x, dtype=bool)

    def shape(self):
        edges=[]
        water,_,flow,depth=geology.drainage(self.bed,self.design,author.fill,edges)
        return networks.shape(self.folder,self.design,self.bed,self.rock,
                              self.safe,water,flow,depth,edges)

    def test_validation(self):
        networks.validate(self.cfg,32)
        for patch in [dict(area_km2=0),dict(period_m=10),dict(dip_deg=91),
                      dict(joint_spacing_m=[32]),dict(width_m=-2),dict(rock_m=float('nan')),
                      dict(slip_m=True),dict(unused=10),dict(floor_grade=0)]:
            with self.assertRaises(ValueError):
                networks.validate(dict(self.cfg,**patch),32)

    def test_cuts_and_masks(self):
        self.safe[95:138,84:168]=True
        self.cfg['rock_m']=0
        h=self.shape()
        self.assertGreater((self.bed-h).max(),5)
        np.testing.assert_array_equal(h[self.safe],np.round(self.bed[self.safe],2))
        self.cfg['channel_m']=0
        np.testing.assert_array_equal(self.shape(),np.round(self.bed,2))
        self.cfg['rock_m']=60
        self.assertGreater((self.bed-self.shape()).max(),1)
        (self.folder/'layers.json').write_text(json.dumps(dict(version=1,features=[
            dict(id='quiet',kind='erosion',points=[[0,0],[2.048,0],[2.048,2.048],[0,2.048]],value=0)])))
        np.testing.assert_array_equal(self.shape(),np.round(self.bed,2))

    def test_lake(self):
        self.design['geology']['lakes']=[dict(centre=[1.024,1.024],level_m=300)]
        self.bed[80:160,80:160]=200
        np.testing.assert_array_equal(self.shape()[80:160,80:160],self.bed[80:160,80:160])

    def test_reroute(self):
        self.cfg['channel_m']=250
        self.cfg['rock_m']=105
        self.bed[72:96,82:114]-=150
        _,_,_,before=geology.drainage(self.bed,self.design,author.fill)
        final=self.shape()
        _,labels,flow,depth=geology.drainage(final,self.design,author.fill)
        self.assertLessEqual((depth-before).max(),.011)
        self.assertTrue((labels>0).all())
        self.assertEqual(flow[[0,-1]].sum()+flow[1:-1,[0,-1]].sum(),flow.size)
        np.testing.assert_array_equal(final,self.shape())

    def test_unchannelled_plane(self):
        self.cfg['rock_m']=0
        self.bed[:]=400+np.arange(257)[:,None]*4
        np.testing.assert_array_equal(self.shape()[60:-60],self.bed[60:-60])
