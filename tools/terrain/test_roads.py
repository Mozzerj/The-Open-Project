"""Exercise public route presets and Creator diagnostics without a full island.
Use a small synthetic bed, the production fitter and World 2 text exporter.
"""
from io import BytesIO
import json
from pathlib import Path
import tempfile
import unittest

import numpy as np

import roads


class Engineering(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.folder = Path(temp.name)
        self.bed = np.zeros((129,129),dtype='f')
        template = Path(__file__).resolve().parents[2]/'assets/templates/WorldStart'
        self.styles = json.loads((template/'routes.json').read_bytes())
        self.write('ground',json.loads((template/'ground.json').read_bytes()))
        self.write('design',dict(half_extent=512,step=8,geology={}))
        self.main = dict(id='main',kind='road',preset='access',
                         points=[[.1,.5],[.5,.5],[.9,.5]])
        self.routes = [self.main]

    def write(self,name,data):
        (self.folder/(name+'.json')).write_text(json.dumps(data))

    def compile(self):
        self.write('layers',dict(version=1,features=self.routes))
        self.write('routes',self.styles)
        with BytesIO() as out:
            profiles = {}
            counts = roads.write(out,self.folder,self.bed,self.bed*0-200,8,profiles=profiles)
            self.sections,self.spans = counts
            self.rows = out.getvalue().decode().splitlines()
        return profiles

    def test_shared_style_and_bounded_contract(self):
        # Identical overrides must not consume the runtime's 64 sections.
        self.routes = [dict(self.main,id=str(i),parameters=dict(width_m=4),
                        points=[[.1,.001*i],[.2,.001*i]]) for i in range(70)]
        self.assertEqual(len(self.compile()),70)
        self.assertEqual(self.sections,2)
        for key,value in [('width_m',40.1),('crossfall',.16),('ditch_m',3),('blend_m',0),
                          ('max_cut_m',True),('surface','Q'),('turn_cost',-1),('earthwork_cost',11)]:
            self.routes[0]['parameters'] = {key:value}
            with self.subTest(key=key), self.assertRaises(ValueError):
                self.compile()

    def test_pins_and_joins(self):
        self.main.update(junction_radius_m=18,parameters=dict(turn_cost=2,earthwork_cost=.6))
        self.routes.append(dict(self.main,id='branch',points=[[.5,.5],[.5,.7]]))
        profiles = self.compile()
        self.assertEqual([.5,.5,0.,0.],profiles['branch']['points'][0])
        self.assertEqual(1,profiles['main']['points'].count([.5,.5,0.,0.]))
        self.assertAlmostEqual(profiles['main']['length_m'],800)
        self.assertGreaterEqual(sum(' taper ' in row for row in self.rows),3)
        self.routes.pop()
        self.main.update(pins=[1],points=[[.1,.5],[.52,.55],[.9,.5]])
        self.assertIn([.52,.55,0.,0.],self.compile()['main']['points'])
        self.assertFalse(any(' taper ' in row for row in self.rows))
        for pins in ([1,1],[0],[2],[True]):
            self.main['pins'] = pins
            with self.assertRaisesRegex(ValueError,'main'):
                self.compile()

    def test_grade_and_independent_excavation_limits(self):
        self.main.update(manual=True)
        self.bed[:] = np.arange(len(self.bed))*8*.20
        with self.assertRaisesRegex(ValueError,'main needs 20.00% grade'):
            self.compile()
        for sign,limit in ((1,'max_cut_m'),(-1,'max_fill_m')):
            self.bed[:] = 0
            self.bed[:,54:70] = sign*25
            self.main['parameters'] = {limit:1}
            with self.assertRaisesRegex(ValueError,limit):
                self.compile()
            self.main['parameters'] = {limit:30}
            p = self.compile()['main']
            self.assertLessEqual(p['peak_grade'],.0902)
            self.assertGreater(p[limit],1)

    def test_short_join_spans_respect_exported_grade(self):
        # A 647 mm interval can only rise 42 mm under a 6.6% limit.
        s = np.array([0.,17.,23.098,34.,34.647,75.])
        h = np.array([0.,1.,2.,3.,4.,3.])
        y = h.copy()
        roads.project_grade(s,h,y,.066,'branch',[.1,.2],s<=17)
        stored = np.round(y,3)
        self.assertEqual(stored[1],0)
        self.assertEqual(stored[-1],3)
        self.assertLessEqual(np.max(np.abs(np.diff(stored))/np.diff(s)),.066+1e-9)
        with self.assertRaisesRegex(ValueError,'junction radius'):
            roads.project_grade(s,h,y,.066,'branch',[.1,.2],s<=34)

    def test_individual_runway_replaces_only_its_blanket_surface(self):
        design = dict(half_extent=512,step=8,geology={},airports=[
            ['East',.75,.6,.3,0],['West',.25,.4,.3,0]])
        self.write('design',design)
        self.styles['access'].update(search_m=0,bend_m=0,crossfall=0,runways=True)
        self.write('routes',self.styles)
        result = BytesIO()
        sections,spans = roads.write(result,self.folder,self.bed,self.bed*0-200,8,individual={'West'})
        self.assertEqual((sections,spans),(1,25))
        self.assertIn(b'route_span 0 88.000 88.000',result.getvalue())

    def test_split_earthwork_at_zero(self):
        report = {}
        bed = np.array([[2.,-2.],[2.,-2.]])
        corridor=dict(width_m=6,shoulder_m=1,blend_m=3,surface='G')
        roads.profile(report,'r',dict(grade=.1,**corridor),np.array([[0,0],[20,0]]),
                      bed,bed-300,20,np.zeros(2))
        for key,value in corridor.items():
            self.assertEqual(report['r'][key],value)
        self.assertEqual(report['r']['cut_m3'],60.)
        self.assertEqual(report['r']['fill_m3'],60.)
