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

    def test_differential_schema(self):
        cfg=dict(span_m=160,flank_m=78,gully_m=76)
        networks.validate(dict(self.cfg,differential=cfg),32)
        for invalid in (None,{},dict(cfg,span_m=31),dict(cfg,gully_m=-1),
                        dict(cfg,flank_m=True),dict(cfg,span_m=float('inf'))):
            with self.assertRaises(ValueError):
                networks.validate(dict(self.cfg,differential=invalid),32)

    def test_differential_relief(self):
        # Analytical ridge and trough have identical slope magnitudes.
        z,x=np.mgrid[-32:33,-32:33].astype('f')*32
        rock=np.zeros_like(x,dtype='i')
        def cuts(h,wear=1,flank=78,gully=76):
            return networks.differential(h,rock,{'a':dict(erodibility=wear)},32,
                                         dict(span_m=160,flank_m=flank,gully_m=gully))
        ridge=2000+.4*z-abs(x)
        self.assertLess(cuts(ridge)[32,32],cuts(ridge)[32,26])
        self.assertGreater(cuts(4000-ridge,flank=0)[32,32],10)
        np.testing.assert_array_equal(cuts(ridge,wear=0),0)
        np.testing.assert_allclose(cuts(ridge,wear=.25),cuts(ridge)*.5)
        np.testing.assert_allclose(cuts(ridge.T),cuts(ridge).T,atol=.001)
        np.testing.assert_allclose(cuts(2000+x+z,flank=0)[10:-10,10:-10],0,atol=.001)

    def test_differential_off_and_protection(self):
        original=self.shape()
        self.cfg['differential']=dict(span_m=160,flank_m=0,gully_m=0)
        np.testing.assert_array_equal(self.shape(),original)
        self.cfg.update(rock_m=0,channel_m=0)
        self.cfg['differential'].update(flank_m=78,gully_m=76)
        self.safe[94:141,94:141]=True
        result=self.shape()
        self.assertGreater((self.bed-result).max(),5)
        np.testing.assert_array_equal(result[self.safe],np.round(self.bed[self.safe],2))
        _,_,_,depth=geology.drainage(result,self.design,author.fill)
        self.assertLessEqual(depth.max(),.011)

    def test_facet_contract(self):
        f=dict(span_m=198,depth_m=88,cross_deg=68,min_grade=.58,detail=.46,tip_grade=1.35)
        networks.validate(dict(self.cfg,facets=f),32)
        for patch in (dict(span_m=120),dict(depth_m=100),dict(cross_deg=180),
                      dict(detail=True),dict(detail=1.01),dict(min_grade=-1),
                      dict(tip_grade=0),dict(span_m=float('nan')),dict(seed=1)):
            with self.assertRaises(ValueError):
                networks.validate(dict(self.cfg,facets=dict(f,**patch)),32)

    def test_facet_routing_and_masks(self):
        self.bed[70:100,83:122]-=120
        control=self.shape()
        f=dict(span_m=198,depth_m=0,cross_deg=68,min_grade=.58,detail=.46,tip_grade=1.35)
        self.cfg['facets']=f
        np.testing.assert_array_equal(self.shape(),control)
        f['depth_m']=88
        h=self.shape()
        self.assertGreater((control-h).max(),5)
        np.testing.assert_array_equal(self.shape(),h)
        for stride in (32,8):
            self.design['geology']['drainage_step_m']=stride
            _,_,_,before=geology.drainage(self.bed,self.design,author.fill)
            _,_,_,after=geology.drainage(self.shape(),self.design,author.fill)
            self.assertLessEqual((after-before).max(),.011)
        self.safe[80:151,70:120]=True
        np.testing.assert_array_equal(self.shape()[self.safe],np.round(self.bed[self.safe],2))
        (self.folder/'layers.json').write_text(json.dumps(dict(version=1,features=[
            dict(id='quiet',kind='erosion',points=[[0,0],[2.048,0],[2.048,2.048],[0,2.048]],value=0)])))
        np.testing.assert_array_equal(self.shape(),np.round(self.bed,2))

    def test_scarps_keep_local_fall(self):
        self.cfg['facets']=dict(span_m=198,depth_m=88,cross_deg=68,min_grade=.58,
                                detail=.46,tip_grade=1.35)
        z,x=np.mgrid[:257,:257].astype('f')
        bed=400+z*12
        bed[:30]=400
        h=bed.copy()
        clearance=np.full((65,65),2,dtype='f')
        networks.scarps(h,self.cfg,8,None,clearance,4)
        np.testing.assert_array_equal(h[:30],bed[:30])
        self.assertGreater((bed-h).max(),2)
        self.assertLessEqual((bed-h)[::4,::4].max(),1.45)
        self.assertTrue((np.diff(h[31:],axis=0)>0).all())
        rotated=bed.copy()
        self.cfg['facets']['cross_deg']=40
        networks.scarps(rotated,self.cfg,8,None,clearance,4)
        self.assertFalse(np.array_equal(rotated,h))
