"""Exercise public map recipes against a small survey, without touching shipped maps."""
from io import BytesIO
import json
from pathlib import Path
import tempfile
import unittest

import numpy as np

import airfields


class AirfieldTests(unittest.TestCase):
    def setUp(self):
        temporary = tempfile.TemporaryDirectory()
        self.addCleanup(temporary.cleanup)
        self.folder = Path(temporary.name)
        self.design = dict(step=8, half_extent=1024, airports=[['Field',1,1,.6,0]])
        self.bed = np.full((257,257),85,dtype='f')
        self.water = np.full_like(self.bed,-200)
        self.apron = dict(id='south',points=[[.94,1.08],[1.06,1.08],[1.06,1.14],[.94,1.14]])
        self.taxi = dict(id='link',points=[[1,1],[1,1.08]])
        self.bay = dict(id='left',point=[.97,1.11],heading_deg=45)
        self.box = dict(id='hangar',point=[1.04,1.17],width_m=24,depth_m=14,height_m=9)

    def read(self, **changes):
        field = dict(airport='Field')
        field.update(changes)
        (self.folder/'airfields.json').write_text(json.dumps(dict(version=1, fields=[field])))
        return airfields.read(self.folder,self.design)

    def test_absence_and_default_pavement(self):
        self.assertEqual(airfields.read(self.folder,self.design),[])
        field, = self.read()
        self.assertEqual(field['runway']['width_m'],30)
        self.assertEqual(field['runway']['surface'],'K')
        self.assertEqual(field['runway']['edge'],'A')
        self.assertEqual(field['parking'],[])

    def test_validation(self):
        for changes, reason in (
            (dict(airport='Other'), 'matching'),
            (dict(runway=dict(markings=1)), 'markings'),
            (dict(runway=dict(width_m=41)), 'width_m'),
            (dict(runway=dict(grade=.2)), 'grade'),
            (dict(runway=dict(lights_m=5)), 'spacing'),
            (dict(runway=dict(light_colour=-1)), 'RGB24'),
            (dict(runway=dict(heading=90)), 'unknown field'),
            (dict(aprons=[dict(id='stand',points=[[1,1],[1,1.1],[1,1.2]])]), 'area'),
            (dict(aprons=[dict(id='stand',points=[[1,1],[1.2,1.2],[1,1.2],[1.1,1]])]), 'crossing'),
            (dict(taxiways=[dict(id='a',points=[[1,1],[1,1]])]), 'too close'),
            (dict(taxiways=[dict(id='a',points=[[.001,1],[1,1]])]), 'shoulders'),
            (dict(buildings=[dict(id='a',point=[.99,.99],width_m=10,depth_m=25)]), 'height_m'),
            (dict(parking=[dict(id='bay',point=[1,.001])]), 'outside'),
            (dict(parking=[dict(id='bay',point=[1,1])]*2), 'duplicate'),
            (dict(parking=[dict(id='bay',point=[float("nan"),1])]), 'coordinate'),
        ):
            with self.subTest(changes=changes), self.assertRaisesRegex(ValueError,reason):
                self.read(**changes)

    def test_shared_grade_soil_and_export(self):
        fields = self.read(aprons=[self.apron],taxiways=[self.taxi],
                           buildings=[self.box],parking=[self.bay])
        self.bed[136:140,116:130] = 84
        self.bed[145,126] = 89
        airfields.grade(fields,self.design,self.bed,self.water)
        self.assertEqual(self.bed[137,124],85)
        self.assertLess(self.bed[145,126],89)
        self.assertGreater(self.bed[145,126],85)
        labels = np.full_like(self.bed,ord('A'),dtype='uint8')
        cells = labels.copy()
        airfields.clear(fields,self.design,labels,self.water,'F')
        airfields.paint(fields,self.design,cells,self.water,{'A','K'})
        self.assertEqual(cells[137,124],ord('K'))
        self.assertEqual(labels[137,124],ord('F'))
        self.assertEqual(labels[125,125],ord('F'))
        self.assertEqual(labels[146,130],ord('F'))
        self.assertEqual(labels[10,10],ord('A'))
        f = BytesIO()
        sections,spans,fixtures = airfields.write(f,fields,self.design,self.bed,self.water,4,route_spans=10)
        self.assertEqual(sections,6)
        rows = [line.split() for line in f.getvalue().decode().splitlines()]
        self.assertEqual(fixtures,sum(row[0] in ("site_box","parking","marking","beacon") for row in rows))
        self.assertEqual(spans,10+sum(row[0]=='route_span' for row in rows))
        self.assertEqual(rows[1][:5],['route_span','4','-324.000','-24.000','85.000'])
        self.assertEqual([r[1] for r in rows if r[0]=='parking'],['left'])
        self.assertEqual(sum(r[0]=='site_box' for r in rows),1)
        self.assertTrue(any(r[0]=='beacon' for r in rows))
        for r in rows:
            if r[0]=='marking':
                x,z,u,v = map(float,r[1:5])
                self.assertLessEqual(np.hypot(x-u,z-v),128)
        with self.assertRaisesRegex(ValueError,'64 route sections'):
            airfields.write(BytesIO(),fields,self.design,self.bed,self.water,63)
        with self.assertRaisesRegex(ValueError,'150000'):
            airfields.write(BytesIO(),fields,self.design,self.bed,self.water,0,route_spans=149999)
        with self.assertRaisesRegex(ValueError,'column K'):
            airfields.paint(fields,self.design,cells,self.water,{'A'})

    def test_rotated_grade_and_optional_details(self):
        self.design['airports'][0][4] = 90
        fields = self.read(runway=dict(grade=.01,approach_m=0,lights_m=0,markings=False,snow_hold=0))
        airfields.grade(fields,self.design,self.bed,self.water)
        self.assertAlmostEqual(float(self.bed[150,125]),87)
        self.assertAlmostEqual(float(self.bed[100,125]),83)
        f = BytesIO()
        airfields.write(f,fields,self.design,self.bed,self.water,0)
        self.assertIn(b'route_margin 1 .5 0 0 0',f.getvalue())
        self.assertNotIn(b'beacon',f.getvalue())
        self.assertNotIn(b'marking',f.getvalue())

    def test_flat_bed_is_unchanged(self):
        # A decimal in float32 need not round-trip through np.round bit-for-bit.
        self.bed.fill(np.nextafter(np.float32(85.02), np.float32(0)))
        old = self.bed.copy()
        self.apron['points'].append(self.apron['points'][0])
        fields = self.read(aprons=[self.apron])
        airfields.grade(fields,self.design,self.bed,self.water)
        np.testing.assert_array_equal(old,self.bed)

    def test_wet_or_obstructed(self):
        for change, reason in (
            (dict(parking=[self.bay]), 'inside an apron'),
            (dict(buildings=[dict(self.box,point=[1.1,1.02])]), 'runway clearance'),
            (dict(buildings=[dict(self.box,point=[1.41,1.04])]), 'approach'),
            (dict(taxiways=[self.taxi],buildings=[dict(self.box,point=[1,1.06])]), 'obstructs link'),
            (dict(aprons=[self.apron],parking=[self.bay,dict(self.bay,id='other')]), 'overlapping'),
            (dict(aprons=[self.apron],parking=[self.bay],buildings=[dict(self.box,point=[.97,1.11])]), 'overlaps parking')
        ):
            with self.subTest(change=change), self.assertRaisesRegex(ValueError,reason):
                airfields.grade(self.read(**change),self.design,self.bed.copy(),self.water)
        self.bed[129,175] = 110
        with self.assertRaisesRegex(ValueError,'terrain obstructs'):
            airfields.grade(self.read(),self.design,self.bed,self.water)
        self.water[135,120] = 12
        with self.assertRaisesRegex(ValueError,'water beneath'):
            airfields.grade(self.read(aprons=[self.apron]),self.design,self.bed,self.water)


if __name__ == '__main__':
    unittest.main()
