"""Check the public village compiler used by Creator and package builds.
Small synthetic survey arrays isolate stationing, grading, exclusions and identities.
"""
from io import BytesIO
import json
from pathlib import Path
import tempfile
import unittest

import numpy as np
import airfields
import settlements


class SettlementTests(unittest.TestCase):
    def setUp(self):
        tmp=tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.folder=Path(tmp.name)
        self.sites=[]
        self.design=dict(step=4,half_extent=256)
        self.bed=np.zeros((129,129),'f')
        self.water=np.full_like(self.bed,-300)
        self.profiles={'lane':dict(id='lane',points=[[.05,.25,0,0],[.45,.25,0,0]],
                                   width_m=6,shoulder_m=1,blend_m=5,surface='G')}
        self.region=dict(id='example',points=[[.01,.01],[.50,.01],[.50,.50],[.01,.50]],
                         frontages=[dict(id='lane',road='lane',side='right',start_m=100,
                                         end_m=200,spacing_m=50,choices=['yard'])])
        self.home=dict(width_m=10,depth_m=8,height_m=3)
        self.prop=dict(width_m=30,depth_m=30,fence_m=1.2,
                       buildings=[dict(id='main',preset='home',offset=[0,3])])
        self.data=dict(version=1,buildings=dict(home=self.home),properties=dict(yard=self.prop),
                       settlements=[self.region])

    def compile(self,sections=1,spans=1,fixtures=0):
        (self.folder/'settlements.json').write_text(json.dumps(self.data),encoding='utf8')
        out=BytesIO()
        result=settlements.write(out,self.folder,self.design,self.bed,
            self.water,self.profiles,self.sites,sections,spans,'G',None,fixtures)
        self.rows=out.getvalue().decode().splitlines()
        return result[0]

    def test_optional_finishes(self):
        baseline=self.compile()
        raw=self.rows
        finish=dict(texture='terrain.plaster',repeat_m=1.5,tint=15724221,
                    detail='terrain.wet_rock',roughness=.9)
        self.data['finishes']={'lime':finish}
        self.compile()
        self.assertEqual(self.rows,raw)
        self.home.update(wall_finish='lime',roof_finish='lime')
        self.assertEqual(self.compile(),baseline)
        self.assertEqual([r for r in self.rows if r.startswith('site_finish')],
                         ['site_finish 0 8 1.50000 15724221 0.90000'])
        self.assertEqual([r.removesuffix(' 1 0 1') if r.startswith('site_home') else r
                          for r in self.rows if not r.startswith('site_finish')],raw)
        self.data['finishes']={'new':finish}
        with self.assertRaisesRegex(ValueError,'wall_finish'):
            self.compile()
        self.home.update(wall_finish='new',roof_finish='new')
        self.compile()
        for key,value in [('texture','terrain.mask'),('detail','plaster'),('repeat_m',0),
                          ('tint',True),('tint',0x1000000),('roughness',1.01)]:
            self.data['finishes']['new']={**finish,key:value}
            with self.assertRaises(ValueError):
                self.compile()

    def test_profile_drive_and_determinism(self):
        a=self.compile()
        self.assertEqual([p['id'] for p in a['plots']],['lane_0','lane_1','lane_2'])
        self.assertEqual(a['plots'][0]['drive'][0],[.15,.25])
        self.assertEqual(a['plots'][0]['buildings'][0]['level_m'],0)
        rows=self.rows
        for tag,n in [('route_section',1),('route_span',3),('site_yard',3),('site_home',3),('site_fence',27)]:
            self.assertEqual(sum(r.startswith(tag+' ') for r in rows),n)
        self.assertIn('site_home example.lane_0.main ', '\n'.join(rows))
        self.assertEqual(self.compile(),a)
        self.assertEqual(self.rows,rows)

    def test_pin_omit_rotation_and_stable_unaffected_slot(self):
        before=self.compile()
        self.region.update(lots=[dict(id='lane_0',road='lane',point=[.15,.2],preset='yard',turn=2)],omit=['lane_1'])
        self.data['properties']['yard']['buildings'][0]['turn']=1
        r=self.compile()['plots']
        self.assertEqual(len(r),2)
        self.assertTrue(r[0]['manual'])
        self.assertEqual(r[0]['buildings'][0]['turn'],3)
        self.assertEqual(r[0]['buildings'][0]['width_m'],8)
        self.assertEqual(r[1]['point'],before['plots'][2]['point'])
        self.assertEqual(r[1]['id'],'lane_2')

    def test_approach_slope_respects_roofs_and_fence_terrain(self):
        # Threshold at 60 m. At 145 m the 3 degree limit is 4.45 m.
        self.design['airports']=[['strip',.04,.28,.04,0]]
        self.sites=[dict(airport='strip',runway=airfields._RUNWAY,taxiways=[],aprons=[],buildings=[])]
        self.assertIn('main obstructs the approach',self.compile()['skipped'][0]['reason'])
        self.home['height_m']=2.6
        self.assertEqual(len(self.compile()['plots']),3)
        self.bed[70,34]=3.5
        self.assertIn('fence obstructs the approach',self.compile()['skipped'][0]['reason'])

    def test_water_and_steep_rejections_without_moving_neighbours(self):
        self.water[68,36]=0
        self.bed[71,50]=7
        r=self.compile()
        self.assertEqual([p['id'] for p in r['plots']],['lane_2'])
        self.assertIn('wet',r['skipped'][0]['reason'])
        self.assertIn('relief',r['skipped'][1]['reason'])

    def test_manual_failures_are_not_silently_dropped(self):
        self.region['lots']=[dict(id='manual',road='lane',point=[.15,.25],preset='yard')]
        with self.assertRaisesRegex(ValueError,'example.manual: road corridor'):
            self.compile()
        self.region['lots'][0].update(point=[.15,.2])
        with self.assertRaisesRegex(ValueError,'face the entrance'):
            self.compile()
        self.region['lots'][0].update(turn=2)
        self.region['lots'].append(dict(self.region['lots'][0],id='duplicate'))
        with self.assertRaisesRegex(ValueError,'conflicts with'):
            self.compile()

    def test_concave_outline_and_missing_road(self):
        self.region['points']=[[.01,.01],[.50,.01],[.50,.50],[.156,.50],[.156,.27],
                               [.15,.27],[.15,.50],[.01,.50]]
        r=self.compile()
        self.assertEqual(r['skipped'],[dict(id='lane_0',reason='outside settlement boundary')])
        self.region['frontages'][0]['road']='unknown'
        with self.assertRaisesRegex(ValueError,'unknown'):
            self.compile()

    def test_limits_and_malformed_presets(self):
        for kw in [dict(sections=64),dict(spans=150000),dict(fixtures=16383)]:
            with self.assertRaises(ValueError):
                self.compile(**kw)
        for update in [dict(colour=-5),dict(door_m=1.2),dict(windows=1),dict(wall_m=float('nan')),
                       dict(width_m=31),dict(another=7)]:
            self.data['buildings']['home']={**self.home,**update}
            with self.assertRaises(ValueError):
                self.compile()
        self.data['buildings']['home']=self.home
        self.prop['buildings'].append(dict(self.prop['buildings'][0],id='annex'))
        with self.assertRaisesRegex(ValueError,'between buildings'):
            self.compile()

    def test_grade_and_watershed_immutability(self):
        self.bed[:]=4
        self.prop['max_relief_m']=5
        self.prop['grade']=.1
        original=self.bed.copy()
        self.assertIn('driveway grade',self.compile()['skipped'][0]['reason'])
        self.assertTrue(np.array_equal(self.bed,original))
