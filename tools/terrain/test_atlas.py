"""Exercise the Creator atlas exporter on a small, north-first World 2 cache.
Use build_world's source stamps to check that labels never invalidate terrain.
"""
import json
from pathlib import Path
import tempfile
import unittest

import numpy as np

import atlas
import build_world


class AtlasTests(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.source = Path(temp.name)/'alpine'
        self.cache = self.source.parent/'bake'
        self.source.mkdir()
        (self.cache/'watershed').mkdir(parents=True)
        self.write('package', {'id':'alpine','version':'1','definitions':{
            'survey':{'kind':'resource','path':'survey.map'}}})
        self.write('design', {'geology': {}, 'half_extent':1024, 'step':64})
        self.write('ground', {})
        _,_,base,key = build_world.source_keys(self.source)
        (self.cache/'watershed'/'digest').write_text(base)
        (self.cache/'digest').write_text(key)
        z,x = np.mgrid[:33,:33]
        h = (z*15+x*7+45).astype('f')
        w = np.full_like(h,-200)
        w[3:10,14:21] = 360
        np.save(self.cache/'watershed'/'Bed.npy',h)
        np.save(self.cache/'watershed'/'Water.npy',w)

    def write(self, key, obj):
        (self.source/(key+'.json')).write_text(json.dumps(obj))

    def test_north_and_stale_cache(self):
        before = build_world.source_keys(self.source)
        self.write('atlas', {'version':1, 'title':'Skarv', 'labels':[
            {'kind':'peak','name':'East','at':[1.5,1.5]}]})
        self.assertEqual(build_world.source_keys(self.source),before)
        sheet = atlas.sheet(self.source,self.cache,1000)
        r,g,b = sheet.getpixel((528,289))
        self.assertGreater(b,r)
        self.assertGreater(g,r)
        self.assertEqual(sheet.width,1000)
        self.write('design', {'geology':{}, 'half_extent':1024, 'step':64, 'seed':5})
        with self.assertRaisesRegex(ValueError,'stale cache'):
            atlas.sheet(self.source,self.cache,1000)

    def test_invalid_annotations(self):
        for entry in ({'interval_m':0},{'interval_m':float('nan')},
                      {'labels':[{'name':'Out','kind':'pass','at':[1,2.1]}]},
                      {'labels':[{'name':'Unknown','kind':'bad','at':[1,1]}]}):
            self.write('atlas',dict(version=1,**entry))
            with self.assertRaises(ValueError):
                atlas.settings(self.source,2048,200)

    def test_fitted_route_coordinates(self):
        path = self.cache/'survey.map'
        path.write_bytes(b'World 2B\nroute_section 8 4\nroute_span 2 -1024 0 120 0 1024 121 .1 .2\n')
        self.assertEqual(list(atlas.routes(path,2048,513)),[(0,256,256,512)])

    def test_level_floor_has_no_contour_or_strip_seam(self):
        bed = np.full((9,9),250,dtype='f')
        image = atlas.relief_image(bed,bed*0-200,128,257,250,250,50)
        self.assertEqual(len(image.getcolors()),1)
