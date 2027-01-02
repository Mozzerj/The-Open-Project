"""Regression checks for Creator's geological layers, inland flood and public
world build. Small generated surveys use the same compiler as bundled maps."""
import json
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch
import numpy as np
import author
import build_world
import geology
import layers


class MountainTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.root = Path(self.temp.name)
        self.source = self.root/'mod'
        self.source.mkdir()
        template = Path(__file__).resolve().parents[2]/'assets/maps/fjell'
        self.d = json.loads((template/'design.json').read_text())
        self.d.update(half_extent=1024,focus=[0,0],step=16,airports=[])
        g = self.d['geology']
        g.update(base_m=12345,warp_km=0,ranges=[],uplift=[],peaks=[],passes=[],lakes=[],
                 bands=[],detail=[],valleys=[],fracture_m=0)
        self.write('package',{'id':'ridge','version':'1','definitions':{
            'survey':{'kind':'resource','path':'ridge.map'}}})
        self.write('design',self.d)
        self.write('ground',json.loads((template/'ground.json').read_text()))

    def write(self,name,data):
        (self.source/(name+'.json')).write_text(json.dumps(data))

    def test_airport(self):
        # An independently named surface follows the platform's angled axis.
        self.d['airports']=[['Ridge',1.024,1.024,.6,30]]
        self.write('design',self.d)
        section=dict(runways=True,width_m=24,shoulder_m=2,surface='J',edge='G',
                     bank='A',search_m=0,bend_m=0,vertical_m=12,grade=.01,
                     crossfall=0,ditch_m=0,blend_m=8,drain=1)
        self.write('routes',{'paving':section})
        route=layers.routes(self.source)[0]['paving'][0]
        np.testing.assert_allclose(np.mean(route,axis=0),[1.024,1.024])
        np.testing.assert_allclose(np.diff(route,axis=0),[[.3*np.sqrt(3),.3]])
        self.write('layers',dict(version=1,features=[
            dict(id='bump',kind='sculpt',points=[[1,1]],radius_m=80,value=8)]))
        # Generate at a supported game elevation and check the public output.
        self.d['geology']['base_m']=520
        self.write('design',self.d)
        build_world.compile_world(self.source,self.root/'out',self.root/'cache')
        result=(self.root/'out'/'ridge.map').read_bytes()
        self.assertIn(b'route_span 0 ',result)
        bed=np.load(self.root/'cache'/'watershed'/'Bed.npy')
        self.assertEqual(np.ptp(bed[63:66,63:66]),0)
        section['bend_m']=24
        self.write('routes',{'paving':section})
        with self.assertRaisesRegex(ValueError,'straight'):
            layers.routes(self.source)

    def test_airport_rejects_obstruction_and_water(self):
        self.d['airports']=[['Ridge',1.024,1.024,.6,0]]
        bed=np.full((129,129),520,dtype='f')
        water=np.full_like(bed,-200)
        water[65,64]=521
        with self.assertRaisesRegex(ValueError,'Flooded'):
            author.check_runways(self.d,bed,.016,water)
        water.fill(-200)
        bed[64,95]+=25
        with self.assertRaisesRegex(ValueError,'Obstructed'):
            author.check_runways(self.d,bed,.016,water)

    def test_brush(self):
        stroke=dict(kind='sculpt',id='cut',points=[[1.024,1.024]],radius_m=96,value=-43)
        self.write('layers',dict(version=1,features=[stroke,dict(stroke,id='paint',kind='rock',preset='shale'),
                                                    dict(stroke,id='reserve',kind='protect')]))
        bed,rock,protected=geology.terrain(self.source,self.d)
        self.assertEqual(bed[64,64],12302)
        self.assertTrue(12302<bed[64,66]<12345)
        self.assertEqual(rock[64,64],2)
        self.assertTrue(protected[64,64])
        self.assertFalse(protected[0,0])
        self.assertEqual(bed[0,0],12345)
        for bad in (dict(stroke,radius_m=0),dict(stroke,value=float('nan')),
                    dict(stroke,kind='rock',preset='unknown')):
            self.write('layers',dict(version=1,features=[bad]))
            with self.assertRaises(ValueError):
                layers.read(self.source,self.d)

    def test_channel(self):
        c = dict(points=[[.4,1.024,64],[1.65,1.024,192]],bank_m=64,depth_m=6,level_m=620)
        self.d['geology']['channels']=[c]
        geology.validate(self.d)
        bed=np.full((129,129),628,dtype='f')
        protect=np.zeros_like(bed,bool)
        protect[68,103]=True
        geology.carve_channels(bed,self.d,protect)
        self.assertEqual(bed[64,64],614)
        self.assertEqual(bed[68,103],628)
        self.assertEqual(bed[0,0],628)
        water=geology.drainage(bed,self.d,author.fill)[0]
        self.assertTrue(np.all(water[64,25:104]==620))
        self.assertGreater(np.sum(water[:,100]>0),2*np.sum(water[:,25]>0))
        # Authoring a tributary at the same level must reuse the flood.
        self.d['geology']['channels'].append(dict(c,points=[[1.024,1.024,64],[1.024,.4,64]]))
        geology.carve_channels(bed,self.d,protect)
        self.assertEqual(geology.drainage(bed,self.d,author.fill)[0][32,64],620)
        for bad in (dict(depth_m=620),dict(bank_m=1),dict(points=[[1,1,16],[1,1,16]]),
                    dict(level_m=float('nan')),dict(points=[[1,1,64]])):
            self.d['geology']['channels']=[dict(c,**bad)]
            with self.assertRaises(ValueError):
                geology.validate(self.d)

    def test_drainage(self):
        self.d['geology']['lakes']=[dict(centre=[1.024,1.024],level_m=620)]
        bed=np.full((129,129),720,dtype='f')
        bed[32:97,32:97]=600
        bed[10,10]=500
        water,basins,flow,depth=geology.drainage(bed,self.d,author.fill)
        self.assertEqual(water[64,64],620)
        self.assertEqual(water[10,10],-200)
        self.assertTrue(np.all(basins>0))
        self.assertEqual(depth[16,16],100)
        self.assertEqual(bed[64,64],600)
        self.assertEqual(flow[[0,-1],:].sum()+flow[1:-1,[0,-1]].sum(),flow.size)
        bed[:60,50]=500
        with self.assertRaisesRegex(ValueError,'spills'):
            geology.drainage(bed,self.d,author.fill)

    def test_lake_shores(self):
        # A crater across a dry divide sits below the same contour. Only
        # the connected lake receives ledges. Leave an authored strip alone.
        z,x=np.ogrid[-64:65,-64:65]
        bed=np.round(620+2*(np.hypot(z,x)-24),2).astype('f')
        bed[10,10]=618
        rock=np.zeros_like(bed,dtype='uint8')
        protected=np.zeros_like(bed,dtype=bool)
        protected[60:65]=True
        lake=dict(centre=[1.024,1.024],level_m=620)
        self.d['geology']['lakes']=[lake]
        def shape():
            geology.validate(self.d)
            candidate=bed.copy()
            geology.shape_shores(candidate,self.d,rock,protected)
            return candidate
        np.testing.assert_array_equal(shape(),bed)
        lake.update(shore_width_m=64,shore_relief_m=12,shore_shelf=.7)
        candidate=shape()
        changed=candidate!=bed
        self.assertTrue(changed.any())
        self.assertFalse(changed[protected].any())
        self.assertFalse(changed[np.abs(np.hypot(z,x)-24)>5].any())
        self.assertFalse(changed[10,10])
        lake['centre']=[1.1,1.1]
        np.testing.assert_array_equal(candidate,shape())
        lake['shore_relief_m']=0
        shelf=shape()
        self.assertTrue(np.any(shelf!=bed))
        self.assertTrue(np.all(abs(shelf-620)<=abs(bed-620)))
        for field,value in [('shore_width_m',0),('shore_width_m',8),
                            ('shore_relief_m',33),('shore_shelf',-1),
                            ('shore_shelf',True),('shore_width_m',float('nan'))]:
            self.d['geology']['lakes']=[dict(lake,**{field:value})]
            with self.assertRaisesRegex(ValueError,'shore'):
                shape()

    def test_ridge_package(self):
        # Moving a crest invalidates the watershed. Renaming the package
        # and rebuilding it from scratch must leave the survey untouched.
        out,cache=self.root/'output',self.root/'cache'
        line=dict(grade=1,points=[[.4,1,250],[1,1,480],[1.6,1,150]])
        self.d['geology']['ridges']=dict(spacing_m=150,reach=1,drop=.6,
                                       secondary=.4,toe=.8,lines=[line])
        self.write('design',self.d)
        build_world.compile_world(self.source,out,cache)
        original=(out/'ridge.map').read_bytes()
        line['points'][1][2]=390
        self.write('design',self.d)
        build_world.compile_world(self.source,out,cache)
        edited=(out/'ridge.map').read_bytes()
        self.assertNotEqual(original,edited)
        self.write('package',dict(id='other',version='1',definitions={
            'survey':dict(kind='resource',path='other.map')}))
        build_world.compile_world(self.source,out,self.root/'new')
        self.assertEqual(edited,(out/'other.map').read_bytes())

    def test_public_build(self):
        out,cache=self.root/'output',self.root/'cache'
        def compile_map():
            build_world.compile_world(self.source,out,cache)
            return (out/'ridge.map').read_bytes()
        first=compile_map()
        self.assertIn(b'12345.00',first)
        self.assertEqual(compile_map(),first)
        self.assertEqual(sorted(p.name for p in out.iterdir()),['package.json','ridge.map'])
        self.write('layers',dict(version=1,features=[
            dict(id='edit',kind='sculpt',points=[[1,1],[1.2,1.25]],radius_m=64,value=10)]))
        self.assertNotEqual(compile_map(),first)
        self.assertEqual(np.load(cache/'watershed/Bed.npy').max(),12355)

    def test_split_package(self):
        # Use only the editable definitions. The survey is generated, while
        # the package compiler must copy the script on every build.
        (self.source/'package.json').unlink()
        self.write('source',dict(id='ridge',version='1'))
        def define(group, key, **record):
            folder=self.source/group/key
            folder.mkdir(parents=True,exist_ok=True)
            (folder/'definition.json').write_text(json.dumps(dict(id=key,**record)))
        define('resources','survey',kind='resource',path='ridge.map')
        define('resources','logic',kind='resource',path='scripts/start.js')
        define('vegetation','woods',kind='vegetation',**{'habitat.a':'ridge.forest'})
        define('habitats','forest',kind='habitat')
        self.write('habitats',dict(soil={'G':'A'},plots=[],snow_hold={'A':1.25}))
        script=self.source/'scripts/start.js'
        script.parent.mkdir()
        script.write_bytes(b'// first')
        out,cache=self.root/'output',self.root/'cache'
        build_world.compile_world(self.source,out,cache)
        survey=(out/'ridge.map').read_bytes()
        self.assertIn(b'snow_hold A 1.25',survey)
        self.assertEqual((out/'scripts/start.js').read_bytes(),script.read_bytes())
        manifest=json.loads((out/'package.json').read_text(encoding='utf8'))
        self.assertEqual(manifest['definitions']['survey'],dict(kind='resource',path='ridge.map'))
        self.assertFalse((out/'source.json').exists())
        base,key=build_world.source_keys(self.source)[2:]
        script.write_bytes(b'// revised')
        with patch.object(build_world.subprocess,'run',side_effect=AssertionError('Unexpected rebake')):
            build_world.compile_world(self.source,out,cache)
        self.assertEqual((out/'scripts/start.js').read_bytes(),script.read_bytes())
        self.assertEqual((out/'ridge.map').read_bytes(),survey)
        # A deleted habitat must force revalidation of snow_hold without
        # invalidating the geological survey.
        define('vegetation','woods',kind='vegetation',**{'habitat.b':'ridge.forest'})
        after_base,after_key=build_world.source_keys(self.source)[2:]
        self.assertEqual(base,after_base)
        self.assertNotEqual(key,after_key)


if __name__=='__main__':
    unittest.main()
