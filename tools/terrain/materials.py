"""World authors turn a baked survey and editable ground rules into a mod.
Pillow reads bed and water rasters. SciPy measures distance to the nearest
water sample. Only the manifest and World 2 file are shipped to players.
"""
import argparse
import json
from pathlib import Path
import shutil

import numpy as np
from PIL import Image
from scipy import ndimage


def classify(rules, bed, water, spacing):
    wet = water > -200
    grade = np.hypot(*np.gradient(bed, spacing))
    distance, nearest = ndimage.distance_transform_edt(~wet, return_indices=True)
    values = dict(grade=grade, height=bed, bank_m=distance*spacing,
                  rise_m=bed-water[tuple(nearest)])
    cells = np.full(bed.shape, ord(rules['default']), dtype='uint8')
    for rule in rules['rules']:
        selected = np.ones(bed.shape, dtype=bool)
        for key, limit in rule.items():
            if key == 'use':
                continue
            if key == 'submerged':
                selected &= wet == limit
                continue
            op, metric = key.split('_', 1)
            selected &= {'min':np.greater_equal, 'max':np.less_equal}[op](values[metric], limit)
        cells[selected] = ord(rule['use'])
    return cells


def export(folder, survey, out):
    rules = json.loads((folder/'ground.json').read_text(encoding='utf8'))
    with (survey/'survey.map').open(encoding='ascii') as source:
        if source.readline().strip() != 'World 2':
            raise ValueError('Expected a World 2 bake')
        half = int(source.readline().split()[1])
    bed, water = [np.asarray(Image.open(survey/file), dtype='f')/100-200
                  for file in ('Bed.png', 'Water.png')]
    if bed.shape != water.shape or bed.shape != (len(bed), len(bed)) or not 2 <= len(bed) <= 2049:
        raise ValueError('Expected matching square bed and water rasters')
    cells = classify(rules, bed, water, 2*half/(len(bed)-1))
    for code, count in zip(*np.unique(cells, return_counts=True)):
        print(chr(code), rules['columns'][chr(code)][0], count)
    out.mkdir(parents=True, exist_ok=True)
    name = json.loads((folder/'package.json').read_text(encoding='utf8'))['definitions']['survey']['path']
    if Path(name).name != name or not name.endswith('.map'):
        raise ValueError('Expected a local .map filename')
    with (out/name).open('wb') as target:
        with (survey/'survey.map').open('rb') as source:
            shutil.copyfileobj(source, target)
        target.write(b'\n')
        for key, params in rules['columns'].items():
            target.write(('soil_column '+key+' '+' '.join(map(str, params))+'\n').encode('ascii'))
        target.write(f'soil_grid {len(bed)}\n'.encode('ascii'))
        for row in cells:
            target.write(row.tobytes()+b'\n')
        if (folder/'routes.json').is_file():
            import roads
            roads.write(target, folder, bed, water, 2*half/(len(bed)-1))
    shutil.copyfile(folder/'package.json', out/'package.json')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    for key in ('design', 'survey', 'out'):
        parser.add_argument(key, type=Path)
    args = parser.parse_args()
    export(args.design, args.survey, args.out)
