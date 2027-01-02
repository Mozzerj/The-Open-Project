"""Offline regression tests for survey authors. Exercise the public writer,
optional GDAL import and terrain operations without requiring a game build.
"""
import io
import json
import layers
import shutil
import subprocess
import tempfile
import unittest
from unittest.mock import patch
from pathlib import Path

import numpy as np

import author
import grid
import roads


class TerrainTests(unittest.TestCase):
    def test_inland_fetch_is_optional(self):
        from materials import environment
        bed=np.full((17,17),500.,dtype='f')
        water=np.full_like(bed,-1000.)
        water[3:14,3:14]=501.
        settings=dict(fetch_m=[8,16],reach_m=30,rise_m=2,drain_grade=.5)
        old=environment(bed,water,8,settings)
        self.assertEqual(old[2].max(),0)
        new=environment(bed,water,8,dict(settings,lake_fetch=True))
        self.assertEqual(new[2][8,8],1)
        self.assertEqual(new[2][0,0],0)
        for i in [0,1,3]:
            np.testing.assert_array_equal(old[i],new[i])
        with self.assertRaises(ValueError):
            environment(bed,water,8,dict(settings,lake_fetch='false'))

    def test_directional_fetch_compass(self):
        from materials import lake_fetch, write_water
        # A narrow inlet facing north, plus islands and two different levels.
        water=np.full((183,31),-200.,dtype='f')
        water[4:175,5:16]=421
        water[3:22,16:24]=12
        water[45:93,6:10]=-200
        water[97:116,15]=-200
        water[99:118,16:23]=421
        field=lake_fetch(water,4)
        def decoded(x,z):
            return tuple(int(field[z,x,i//2])>>(3*(i%2)) & 7 for i in range(8))
        self.assertEqual(decoded(10,172)[::2],(1,1,1,7))
        self.assertFalse(field[water<=0].any())
        self.assertFalse(lake_fetch(np.zeros((5,5)),4).any())
        # Independent ray walk through the same grid. Water cannot travel
        # diagonally through a pair of dry corners, or into a higher lake.
        for z,x in zip(*np.where(water>0)):
            level=water[z,x]
            expected=[]
            for dx,dz in ((1,0),(1,1),(0,1),(-1,1),(-1,0),(-1,-1),(0,-1),(1,-1)):
                a,b=x,z
                while water[b+dz,a+dx]==level and (water[b+dz,a]==level or water[b,a+dx]==level):
                    a+=dx
                    b+=dz
                distance=4*np.hypot(a+dx-x,b+dz-z)
                expected.append(min(7,round(7*np.sqrt(distance/676))))
            self.assertEqual(decoded(x,z),tuple(expected))
        old=io.BytesIO()
        write_water(old,water[:5],4)
        self.assertEqual(old.getvalue(),b'water_span 16 3 8 1200\nwater_span 5 4 11 42100\nwater_span 16 4 8 1200\n')
        new=io.BytesIO()
        write_water(new,water,4,True)
        for line in new.getvalue().splitlines():
            tag,x,z,length,level,payload=line.split()
            n,j,i=int(length),int(z),int(x)
            self.assertEqual(payload,b'fetch:'+(field[j,i:i+n]+33).tobytes())
        with self.assertRaisesRegex(ValueError,'directional_fetch'):
            write_water(io.BytesIO(),water,4,'false')

    def test_habitat_lod_keeps_missed_ridge(self):
        from terrain_error import survey_levels
        h=np.zeros((65,65),dtype='f')
        h[0,1]=14  # midpoint-only inspection misses this on the northern edge
        b=io.BytesIO()
        survey_levels(b,h,8)
        rows=[line.split() for line in b.getvalue().decode().splitlines()]
        self.assertEqual(len(rows),5)
        self.assertEqual(rows[0][:4],['bed_lod','0','0','256'])
        self.assertGreaterEqual(float(rows[0][4]),14)
        self.assertGreaterEqual(float(rows[-1][4]),14)
        with self.assertRaises(ValueError):
            survey_levels(b,h,7)

    def test_cut_and_fill_budget(self):
        source={'tracks':[[[.05,.5],[.95,.5]]]}
        bed=np.zeros((129,129))
        bed[:,54:70]=45
        water=np.full_like(bed,-200)
        style=dict(grade=.08,search_m=0,bend_m=0,vertical_m=18)
        self.assertTrue(list(roads.fit(source,{'tracks':style},bed,water,8)))
        for limit in (4, -1, None, True, float('nan')):
            style['max_earthwork_m']=limit
            with self.assertRaisesRegex(ValueError,'cut or fill' if limit==4 else 'max_earthwork_m'):
                list(roads.fit(source,{'tracks':style},bed,water,8))

    def test_layers(self):
        with tempfile.TemporaryDirectory() as tmp:
            directory = Path(tmp)
            design = dict(half_extent=512,step=16,tracks=[])
            (directory/'design.json').write_text(json.dumps(design))
            (directory/'routes.json').write_text(json.dumps(dict(tracks=dict(
                search_m=80,bend_m=40,width_m=4,vertical_m=12,grade=.1))))
            path = directory/'layers.json'
            guide = dict(id='A',kind='road',manual=True,preset='tracks',
                         parameters=dict(width_m=3),points=[[.2,.2],[.4,.4],[.5,.1]])
            region = dict(id='B',kind='erosion',value=2,feather_m=64,
                          points=[[.1,.1],[.9,.1],[.9,.9],[.1,.9]])
            path.write_text(json.dumps(dict(version=1,features=[guide,region])))
            source, config = layers.routes(directory)
            self.assertEqual(config['tracks']['width_m'],4)
            self.assertEqual(config['@A']['width_m'],3)
            bed = np.zeros((65,65))
            _,result = next(roads.fit(source,config,bed,bed-300,16))
            self.assertTrue(np.any(np.all(result[:,:2]==[-112,-112],axis=1)))
            gain = layers.field(directory,design,bed.shape,'erosion',0)
            self.assertEqual(gain[0,0],0)
            self.assertLess(0,gain[7,7])
            self.assertLess(gain[7,7],gain[18,18])
            for bad in [guide,dict(region,id='C',value=7),dict(region,id='D',points=[])]:
                path.write_text(json.dumps(dict(version=1,features=[guide,bad])))
                with self.assertRaises(ValueError):
                    layers.read(directory,design)

    def test_margins(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            (root/'design.json').write_text(json.dumps(dict(half_extent=512,step=16,tracks=[])))
            bed = np.zeros((65,65))
            roads.Image.fromarray(np.ones(bed.shape,dtype=np.uint8)).save(root/'shore.png')
            style = dict(search_m=80,bend_m=40,width_m=4,vertical_m=12,grade=.1,
                         shoulder_m=1,crossfall=.01,blend_m=4,ditch_m=0,drain=.5,
                         surface='J',edge='K',bank='A',trunk_clearance_m=2,
                         young_clearance_m=.5,regrowth=.6,strip_m=3,snow_hold=.2)
            def export(**kwargs):
                (root/'routes.json').write_text(json.dumps(dict(tracks=dict(style,**kwargs))))
                out = io.BytesIO()
                roads.write(out,root,bed,bed-300,16)
                return out.getvalue()
            self.assertIn(b'route_margin 2 0.5 0.6 3 0.2',export())
            edge=dict(snow_edge_m=1.8,snow_wave_m=12,slush=.7)
            self.assertIn(b'route_margin 2 0.5 0.6 3 0.2 1.8 12 0.7',export(**edge))
            for invalid in [dict(snow_edge_m=.4),dict(edge,slush=1.1),
                            dict(edge,snow_wave_m=0),dict(edge,snow_edge_m=2.1)]:
                with self.assertRaises(ValueError):
                    export(**invalid)
            wear = dict(rut_m=.08,wheel_spacing_m=1.8,wheel_width_m=.45,bank_m=.4,encroachment=.2)
            worn=dict(wear,bank_wave_m=12,tread_m=.012,rut_variation=.51)
            self.assertIn(b'0.51 0.43\n',export(**worn,rut_lip_ratio=.43))
            for bad in [dict(worn,rut_lip_ratio=.61),dict(worn,rut_lip_ratio=-.1),dict(wear,rut_lip_ratio=.2)]:
                with self.assertRaises(ValueError):
                    export(**bad)
            lanes=dict(wear,snow_hold=1,rut_snow_hold=.12)
            self.assertIn(b'route_margin 2 0.5 0.6 3 1 ruts 0.12',export(**lanes))
            for invalid in [dict(lanes,snow_hold=.3),dict(lanes,rut_snow_hold=1.1),
                            dict(lanes,**edge),dict(snow_hold=1,rut_snow_hold=.1)]:
                with self.assertRaises(ValueError):
                    export(**invalid)
            self.assertIn(b'route_wear 0.08 1.8 0.45 0.4 0.2\n',export(**wear))
            self.assertIn(b'route_wear 0.08 1.8 0.45 0.4 0.2 12\n',export(**wear,bank_wave_m=12))
            self.assertIn(b'0.2 12 0.012\n',export(**wear,bank_wave_m=12,tread_m=.012))
            self.assertIn(b'0.012 0.7\n',export(**wear,bank_wave_m=12,tread_m=.012,rut_variation=.7))
            with self.assertRaises(ValueError):
                export(rut_variation=.8)
            # A trough at the join must drain less than its shoulders.
            # Both spans must encode exactly the same endpoint.
            profile=np.array([[-16.,0.,1.],[0.,0.,0.],[16.,0.,1.]])
            with patch.object(roads,'fit',return_value=[('tracks',profile)]):
                survey=export(**wear,bank_wave_m=12,tread_m=.01,rut_variation=.8)
            spans=[row.split() for row in survey.splitlines() if row.startswith(b'route_span ')]
            self.assertEqual(spans[0][-1],spans[1][-2])
            self.assertLess(float(spans[0][-1]),float(spans[0][-2]))
            self.assertLess(float(spans[1][-2]),float(spans[1][-1]))
            for invalid in [dict(rut_variation=.5),dict(bank_wave_m=12,tread_m=.01,rut_variation=1.1),dict(bank_wave_m=0),dict(tread_m=.01),dict(bank_wave_m=12,tread_m=.04)]:
                with self.assertRaises(ValueError):
                    export(**wear,**invalid)
            for change in [dict(young_clearance_m=3),dict(snow_hold=-1),dict(strip_m=9),dict(regrowth=2)]:
                with self.assertRaises(ValueError):
                    export(**change)

    def test_contour(self):
        # A route across a convex hill should bend around its crest.
        line = np.array([[200., 500.], [1800., 500.]])
        def hill(xy):
            return 90*np.exp(-np.sum((xy-[1000,510])**2, axis=-1)/140**2)
        def clear(xy):
            return np.zeros(xy.shape[:-1])
        straight = roads.corridor(line, 240, .06, clear, clear)
        fine = roads.corridor(line, 96, .06, hill, clear, 24, 6)
        np.testing.assert_allclose(fine[[0,-1]], line[[0,-1]])
        self.assertGreater(len(fine),len(straight))
        with self.assertRaises(ValueError):
            roads.corridor(line, 240, .06, hill, clear, 24, 2)
        bent = roads.corridor(line, 240, .06, hill, clear)
        np.testing.assert_allclose(straight[:,1], 500)
        np.testing.assert_allclose(bent[[0,-1]], line)
        self.assertLess(hill(bent).max(), .4*hill(straight).max())

    def test_spill(self):
        h = np.zeros((7, 7))
        h[1:-1, 1:-1] = 9
        h[2:-2, 2:-2] = 1
        h[1, 3] = 3
        self.assertEqual(author.fill(h)[3, 3], 3)

    def test_sediment(self):
        h = np.zeros((41, 41), dtype='f')
        h[20, 20] = 100
        author.erode(h, 16)
        self.assertLess(h.max(), 100)
        self.assertAlmostEqual(float(h.sum()), 100, places=3)

    def test_grid(self):
        with tempfile.TemporaryDirectory() as t:
            path = Path(t)/'out.map'
            grid.write(path, np.arange(9).reshape(3, 3), 1024)
            self.assertEqual(path.read_text().splitlines()[-3], "0.00 1.00 2.00")
            with self.assertRaises(ValueError):
                grid.write(path, np.full((3, 3), np.nan), 1024)

    @unittest.skipUnless(shutil.which('gdal_translate') and shutil.which('gdalwarp'), 'optional GDAL')
    def test_import(self):
        with tempfile.TemporaryDirectory() as t:
            src = Path(t)/'trial.asc'
            dst = src.with_suffix('.tif')
            src.write_text('ncols 3\nnrows 3\nxllcenter 298976\nyllcenter 6998976\n'
                           'cellsize 1024\nNODATA_value -9999\n1 2 3\n4 5 6\n7 8 9\n')
            subprocess.run(['gdal_translate', '-q', '-a_srs', 'EPSG:3067', src, dst], check=True)
            result = grid.import_dem(dst, 'EPSG:3067', (300000, 7000000), 1024, 3)
            np.testing.assert_array_equal(result.ravel(), np.arange(1, 10))
            with self.assertRaises(ValueError):
                grid.import_dem(dst, 'EPSG:3067', (300000, 7000000), 4096, 3)


if __name__ == '__main__':
    unittest.main()
