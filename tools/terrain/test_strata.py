"""Small synthetic mountains for the public local bed compiler.
Check differential wear, protected samples, mesh limits and source paths."""
from pathlib import Path
import io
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

    def test_slope_profiles(self):
        for group,key,value in [('retention','rise_m',[.2,.1]),('stone','ranges_m',[8,30,20]),
                                ('outcrops','fade_m',1000)]:
            with self.subTest(group=group):
                cfg={**self.cfg,group:{**self.cfg[group],key:value}}
                with self.assertRaises(ValueError):
                    strata.validate(cfg,self.design)

    def test_wind_shelter_and_rock_shedding(self):
        import mountains
        # A ridge upwind of the sample catches more snow on its lee,
        # a bare steep face at the same distance sheds its cover.
        snow={'prevailing_deg':0,'shelter':.5,'snow_breakup':.6}
        def sample(pitch):
            bed=np.zeros((96//pitch+1,3),dtype='f')
            bed[16//pitch]=20
            rock=np.zeros_like(bed)
            rock[:,1]=1
            hold=np.ones_like(bed)
            mountains.shelter(hold,bed,rock,rock,snow,snow,pitch,8)
            self.assertEqual(hold[0,0],1)
            self.assertGreater(hold[32//pitch,0],1)
            self.assertLess(hold[32//pitch,1],1)
            return hold[32//pitch]
        np.testing.assert_allclose(sample(2),sample(8))
        self.cfg.pop('refinement')
        for invalid in ({'shelter':.4},{'shelter':.4,'snow_breakup':1.1}):
            cfg={**self.cfg,'retention':{**self.cfg['retention'],**invalid}}
            with self.assertRaises(ValueError):
                strata.validate(cfg,self.design)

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

    def test_scanned_material(self):
        scan=self.cfg['scan']
        with tempfile.TemporaryDirectory() as d:
            root=Path(d)
            for key in ('height','albedo','ao','normal','roughness'):
                bad={**self.cfg,'scan':{**scan,key:'../unsupported.jpg'}}
                (root/'strata.json').write_text(json.dumps(bad))
                with self.assertRaises(ValueError):
                    strata.inputs(root)
        for key,value in [('samples',[4,32]),('end_m',20),('side',1000),('snow_edge',2)]:
            bad={**self.cfg,'scan':{**scan,key:value}}
            with self.assertRaises(ValueError):
                strata.validate(bad,self.design)
        packed=strata.pack_scan(self.folder,scan)
        self.assertEqual(len(packed),sum(2*max(16,(scan['side']>>i)**2)
                                         for i in range(scan['side'].bit_length())))
        self.assertNotEqual(packed[:128],packed[scan['side']**2:scan['side']**2+128])

    def test_resource_paths(self):
        with tempfile.TemporaryDirectory() as d:
            root=Path(d)
            for unsafe in ['../outside.json','C:\\other.json','sub/file.json']:
                self.cfg['boulder']={'mesh':unsafe}
                (root/'strata.json').write_text(json.dumps(self.cfg))
                with self.assertRaises(ValueError):
                    strata.inputs(root)

    def test_mesh(self):
        result=[]
        strata.skin(Path(__file__).parent/'fixtures/boulder.json',lambda *row:result.append(row))
        self.assertEqual(len(result),2)
        self.assertGreater(result[0][3],result[1][3])
        bad={'vertices':[[0,0,0],[1,0,0],[0,0,1]],'indices':[0,1,3]}
        with tempfile.TemporaryDirectory() as d:
            source=Path(d)/'bad.json'
            source.write_text(json.dumps({'levels':[bad,bad]}))
            with self.assertRaises(ValueError):
                strata.skin(source,lambda *row:None)

    def test_diagonal_transport(self):
        base=np.full((7,7),10,dtype='f')
        base[2,2]=0
        loose=np.zeros_like(base)
        loose[3,3]=1
        weight=np.ones_like(base)
        weight[[0,-1],:]=weight[:,[0,-1]]=0
        result=strata.scree(base,loose.copy(),weight,self.cfg)
        self.assertAlmostEqual(float(result[2,2]),1)
        self.assertAlmostEqual(float(result.sum()),1)
        weight[2,2]=0
        self.assertTrue(np.array_equal(loose,strata.scree(base,loose.copy(),weight,self.cfg)))

    def test_habitat_and_local_bounds(self):
        from terrain_error import survey_levels
        h=np.zeros((65,65),dtype='f')
        h[0,1]=14
        out=io.BytesIO()
        survey_levels(out,h,8,{(0,0,256):(9,-11,2),(0,0,64):(3,-5,19)})
        rows=out.getvalue().decode().splitlines()
        levels={tuple(map(int,r[1:4])):tuple(map(float,r[4:])) for r in map(str.split,rows)}
        self.assertEqual(len(rows),len(levels))
        self.assertEqual(len(levels),6)
        self.assertEqual(levels[0,0,64],(3,-5,19))
        for w in (256,512):
            error,lo,hi=levels[0,0,w]
            self.assertGreaterEqual(error,14)
            self.assertEqual((lo,hi),(-11,19))
        self.assertEqual(levels[256,0,256],(.01,-1,1))

    def test_full_page_error(self):
        # A missing edge sample evades the old diagonal midpoint test.
        h=np.zeros((129,129),dtype='f')
        h[0,1]=7
        rows=[]
        strata.page_errors(lambda *args:rows.append(args),(0,0),h,h!=0)
        self.assertEqual([row[3] for row in rows],[64,128,256])
        self.assertTrue(all(row[4]>=7 and row[6]>=7 for row in rows))

    def test_optional_fractures(self):
        self.cfg['fractures']['fine_m']=1
        with self.assertRaises(ValueError):
            strata.validate(self.cfg,self.design)
        del self.cfg['fractures']
        with self.assertRaises(ValueError):
            strata.validate(self.cfg,self.design)
        del self.cfg['outcrops']
        del self.cfg['retention']
        del self.cfg['regional_bed']
        strata.validate(self.cfg,self.design)
        self.assertTrue(np.isfinite(self.cut(0)[0]).all())
