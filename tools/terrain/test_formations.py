"""Verify public rock recipes, source protection and deterministic placement.
Uses the standard materials writer's formation pass on small editable surveys."""
import io
import json
from pathlib import Path
import shutil
import tempfile
import unittest
import numpy as np
import formations


class FormationTests(unittest.TestCase):
    def setUp(self):
        tmp=tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.folder=Path(tmp.name)
        base=Path(__file__).resolve().parents[2]/'docs/authoring/fjell'
        self.design=json.loads((base/'design.json').read_text())
        self.design.update(half_extent=1024,step=16)
        shutil.copyfile(Path(__file__).parent/'fixtures/formations.json',self.folder/'formations.json')
        self.cfg=formations.recipe(self.folder,self.design)
        self.bed=np.zeros((129,129),dtype='f')
        self.water=self.bed-999
        np.save(self.folder/'Rock.npy',self.bed.astype('u1'))

    def bake(self,*kinds,roads=()):
        features=[dict(id=str(i),kind=k,radius_m=128,points=[[1.024,1.024]]) for i,k in enumerate(kinds)]
        (self.folder/'layers.json').write_text(json.dumps(dict(version=1,features=features)))
        result=io.BytesIO()
        formations.write(result,self.folder,self.folder,self.design,self.bed,self.water,roads)
        return [line for line in result.getvalue().splitlines() if line.startswith(b'rock_block')]

    def test_brush_and_exclusions(self):
        self.assertFalse(self.bake())
        self.assertTrue(self.bake('cliff'))
        self.assertEqual(self.bake('cliff'),self.bake('cliff'))
        self.assertFalse(self.bake('no_cliff','cliff'))
        self.assertFalse(self.bake('cliff','protect'))
        self.assertFalse(self.bake('cliff',roads=[(0,0,150)]))
        self.water[:]=5
        self.assertFalse(self.bake('cliff'))

    def test_geology(self):
        # The reference map disables legacy scatter. Exercise it explicitly.
        (self.folder/'formations.json').write_text(json.dumps({**self.cfg,'coverage':1}))
        self.bed[:,60:]+=128
        exposed,*_=formations.faces(self.bed,0,16,self.cfg)
        self.assertTrue(exposed.any())
        self.assertFalse(formations.faces(self.bed,10,16,self.cfg)[0].any())
        self.assertTrue(self.bake())

    def test_invalid(self):
        for key,value in [('coverage',2),('spacing_m',3),('projection_m',-1)]:
            (self.folder/'formations.json').write_text(json.dumps({**self.cfg,key:value}))
            with self.assertRaises(ValueError):
                formations.recipe(self.folder,self.design)
        self.cfg['boulder']['ring'].reverse()
        (self.folder/'formations.json').write_text(json.dumps(self.cfg))
        with self.assertRaises(ValueError):
            formations.recipe(self.folder,self.design)
