"""The map compiler combines a baked survey and editable ground rules.
NumPy maps floating point surveys and SciPy measures distances to water.
build_world supplies the package reader and stages the final resources.
"""
import argparse
import json
from pathlib import Path
import shutil
import airfields
import layers
from build_world import survey_inputs

import numpy as np
from PIL import Image
from scipy import ndimage


def classify(rules, bed, water, spacing, grade=None):
    wet = water > -200
    if grade is None:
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


def environment(bed, water, spacing, settings):
    """Distance, moisture potential and open water fraction at two scales."""
    wet = water > -200
    bank, nearest = ndimage.distance_transform_edt(~wet, return_indices=True)
    bank *= spacing
    rise = np.maximum(0, bed-water[tuple(nearest)])
    grade = np.hypot(*np.gradient(bed, spacing))
    drainage = np.clip(grade/settings['drain_grade'], 0, 1)
    moisture = np.exp(-rise/settings['rise_m']-bank/settings['reach_m'])*(1-drainage)
    # Landlocked maps can include their high lakes in wind fetch.
    # Preserve existing coastal maps that reserve it for the sea.
    if type(settings.get('lake_fetch', False)) is not bool:
        raise ValueError('lake_fetch must be a boolean')
    open_water = (wet if settings.get('lake_fetch') else water == 0).astype('f')
    exposure = sum(ndimage.uniform_filter(open_water, 2*round(m/spacing)+1) for m in settings['fetch_m'])
    exposure = np.clip(exposure*2/len(settings['fetch_m']), 0, 1)
    return bank, moisture, exposure, grade


def habitats(target, folder, cells, fields, water, half, presets, sites=()):
    """Bake regional labels from soil, authored clearings and runway footprints."""
    rules = json.loads((folder/'habitats.json').read_text(encoding='utf8'))
    design = json.loads((folder/'design.json').read_text(encoding='utf8'))
    labels = cells.copy()
    for src, dst in rules['soil'].items():
        labels[cells == ord(src)] = ord(dst)
    axis = np.linspace(0, 2*half/1000, len(cells), dtype='f')
    for x,z,width,depth,yaw,key in rules['plots']+[
            [u,v,length+rules['overrun_km'],rules['strip_km'],angle,rules['runway']]
            for _,u,v,length,angle in design.get('airports', [])]:
        a, b = np.cos(np.radians(yaw)), np.sin(np.radians(yaw))
        dx, dz = axis[None,:]-x, axis[:,None]-z
        match = (np.abs(a*dx+b*dz)<width/2) & (np.abs(a*dz-b*dx)<depth/2)
        labels[match & (water<=-200)] = ord(key)
    for key,amount in rules.get('snow_hold',{}).items():
        if len(key)!=1 or key not in presets or not .05<=amount<=2:
            raise ValueError(f'Invalid snow retention for habitat {key}')
        target.write(f'snow_hold {key} {amount}\n'.encode('ascii'))
    layers.paint(folder,design,labels,water,{'habitat','exclude'},presets)
    if sites:
        if rules['runway'] not in presets:
            raise ValueError("Select a defined clear habitat for airfields")
        airfields.clear(sites,design,labels,water,rules['runway'])
    target.write(f'habitat_grid {len(labels)}\n'.encode('ascii'))
    for row in labels:
        target.write(row.tobytes()+b'\n')
    if 'environment' in rules:
        bank, moisture, exposure, grade = fields
        fields = np.stack([bank/2, moisture*90, exposure*90], axis=-1)
        target.write(f'environment_grid {len(labels)}\n'.encode('ascii'))
        for row in np.rint(fields.clip(0, 90)).astype('uint8')+33:
            target.write(row.tobytes()+b'\n')


def lake_fetch(water, spacing):
    """One upstream sweep per direction. Encode pairs of 3-bit amplitudes
    per byte, starting east then clockwise in the X,Z survey.
    The shader receives all eight directions in one exact float integer.
    """
    rows, cols = water.shape
    field = np.zeros((rows, cols, 4), dtype='uint8')
    box = ndimage.find_objects(water>0, max_label=1)[0]
    if box is None:
        return field
    # Distance includes the last wet cell up to the first dry sample. Stop
    # at a change of lake level and never jump diagonally across dry land.
    for i,(dx,dz) in enumerate(((1,0),(1,1),(0,1),(-1,1),(-1,0),(-1,-1),(0,-1),(1,-1))):
        heights, codes = water[box], field[box][:,:,i//2]
        if not dz:
            heights, codes = heights.T, codes.T
            dx, dz = 0, dx
        if dz>0:
            heights, codes = heights[::-1], codes[::-1]
        n = heights.shape[1]
        prior = np.zeros(n+2,dtype=water.dtype)
        here = np.zeros_like(prior)
        steps = np.zeros(n+2,dtype='int32')
        up = slice(1+dx, n+1+dx)
        metres = np.arange(len(heights)+1)*spacing*np.hypot(dx,dz)
        lookup = np.rint(7*np.sqrt(np.minimum(metres/676.,1))).astype('uint8') << (3*(i%2))
        for row, out in zip(heights,codes):
            here[1:-1] = row
            linked = prior[up] == row
            if dx:
                linked &= (prior[1:-1] == row) | (here[up] == row)
            steps[1:-1] = (row>0)*(1 + steps[up]*linked)
            out |= lookup[steps[1:-1]]
            prior, here = here, prior
    return field


def write_water(target, water, spacing, directional=False):
    if type(directional) is not bool:
        raise ValueError('directional_fetch must be a boolean')
    fetch = lake_fetch(water, spacing) if directional else None
    for z, heights in enumerate(water):
        row = np.rint(np.maximum(0, heights.astype(float))*100)
        cuts = np.r_[0, np.flatnonzero(np.diff(row))+1, len(row)]
        for start,end in zip(cuts,cuts[1:]):
            if row[start]:
                line = f'water_span {start} {z} {end-start} {int(row[start])}'.encode('ascii')
                if fetch is not None:
                    line += b' fetch:' + (fetch[z,start:end]+33).tobytes()
                target.write(line + b'\n')


def export(folder, survey, out):
    rules = json.loads((folder/'ground.json').read_text(encoding='utf8'))
    with (survey/'survey.map').open(encoding='ascii') as source:
        if source.readline().strip() != 'World 2':
            raise ValueError('Expected a World 2 bake')
        half = int(source.readline().split()[1])
    bed, water = [np.load(survey/file, allow_pickle=False, mmap_mode='r')
                  for file in ('Bed.npy', 'Water.npy')]
    if bed.shape != water.shape or bed.shape != (len(bed), len(bed)) or not 2 <= len(bed) <= 2049:
        raise ValueError('Expected matching square bed and water rasters')
    spacing = 2*half/(len(bed)-1)
    design = json.loads((folder/'design.json').read_text(encoding='utf8'))
    sites = airfields.read(folder,design)
    original = bed
    if sites:
        # Work on a private copy. The watershed remains reusable after edits.
        bed = bed.copy()
        airfields.grade(sites,design,bed,water)
    grade = np.hypot(*np.gradient(bed,spacing))
    cells = classify(rules,bed,water,spacing,grade)
    if 'geology' in design:
        rock = np.load(survey/'Rock.npy',allow_pickle=False,mmap_mode='r')
        presets = list(design['geology']['rocks'].values())
        if any(p['soil'] not in rules['columns'] for p in presets):
            raise ValueError('Rock references missing soil column')
        exposed = (water<=-200) & (grade >= rules['outcrop_grade'])
        cells[exposed] = np.array([ord(p['soil']) for p in presets],dtype='uint8')[rock[exposed]]
        if (folder/'erosion.json').exists():
            loose = np.load(survey/'Loose.npy',allow_pickle=False,mmap_mode='r')
            for layer in rules.get('sediment',[]):
                if layer['soil'] not in rules['columns'] or not layer['min_m']>0:
                    raise ValueError('Check sediment thickness and soil column')
                match = (water<=-200) & (loose>=layer['min_m'])
                match &= grade>=layer.get('min_grade',0)
                match &= grade<=layer.get('max_grade',np.inf)
                cells[match] = ord(layer['soil'])
    del grade
    # Apply the author's coastal rules before mapping soil to vegetation.
    fields = None
    if (folder/'habitats.json').is_file():
        settings = json.loads((folder/'habitats.json').read_text(encoding='utf8')).get('environment')
        if settings:
            fields = environment(bed, water, 2*half/(len(bed)-1), settings)
            bank, moisture, exposure, grade = fields
            if settings.get('runoff_gain',0):
                drainage = np.asarray(Image.open(survey/'Runoff.png'),dtype='f')/255
                # Water accumulates in sheltered hollows. Steep faces shed it.
                moisture[:] = np.clip(moisture+settings['runoff_gain']*drainage*
                                      np.clip(1-grade/settings['drain_grade'],0,1),0,1)
                for rule in settings.get('deposits',[]):
                    region = (drainage>=rule['flow']) & (grade<=rule['grade']) & (water<=-200)
                    cells[region & (cells==ord(rule['from']))] = ord(rule['soil'])
            for rule in settings.get('shores', []):
                region = (water <= -200) & (bank <= rule['width_m']) & (bed <= rule['height_m'])
                region &= (exposure >= rule.get('min_open', 0)) & (exposure <= rule.get('max_open', 1))
                region &= (grade >= rule.get('min_grade', 0)) & (grade <= rule.get('max_grade', 100))
                cells[region] = ord(rule['soil'])
    if (folder/'layers.json').is_file():
        layers.paint(folder,design,cells,water,{'material'},rules['columns'])
    if sites:
        airfields.paint(sites,design,cells,water,rules['columns'])
    for code, count in zip(*np.unique(cells, return_counts=True)):
        print(chr(code), rules['columns'][chr(code)][0], count)
    out.mkdir(parents=True, exist_ok=True)
    manifest, name, labels = survey_inputs(folder)
    with (out/name).open('wb') as target:
        with (survey/'survey.map').open('rb') as source:
            if (folder/'strata.json').exists() and 'refinement' in json.loads((folder/'strata.json').read_text(encoding='utf8')):
                if source.readline().strip()!=b'World 2':
                    raise ValueError('Binary terrain needs a World 2 survey')
                target.write(b'World 2B\n')
            else:
                target.write(source.readline())
            if sites:
                # Patch the same survey read by collision, LOD and Creator.
                # Copy untouched text verbatim, avoiding a second full-grid bake.
                for _ in range(4):
                    target.write(source.readline())
                for old,new in zip(original,bed):
                    line = source.readline()
                    changed = np.flatnonzero(old!=new)
                    if changed.size:
                        values = line.split()
                        for i in changed:
                            values[i] = b'%.2f' % new[i]
                        line = b' '.join(values)+b'\n'
                    target.write(line)
            shutil.copyfileobj(source, target)
        target.write(b'\n')
        for key, params in rules['columns'].items():
            target.write(('soil_column '+key+' '+' '.join(map(str, params))+'\n').encode('ascii'))
        target.write(f'soil_grid {len(bed)}\n'.encode('ascii'))
        for row in cells:
            target.write(row.tobytes()+b'\n')
        if (folder/'habitats.json').is_file():
            habitats(target, folder, cells, fields, water, half, labels, sites)
        write_water(target, water, spacing, fields is not None and settings.get('directional_fetch',False))
        if (folder/'layers.json').is_file():
            layers.eroded_tiles(target,folder,bed,water)
        corridors = [] if any((folder/name).is_file() for name in ('formations.json','strata.json')) else None
        profiles = {}
        sections = spans = 0
        if (folder/'routes.json').is_file():
            import roads
            sections,spans = roads.write(target, folder, bed, water, spacing, corridors,
                                         profiles, {f['airport'] for f in sites})
        elif layers.read(folder,design,{'road'}):
            raise ValueError('Roads need a routes.json file with the selected presets')
        fixtures=0
        if sites:
            sections,spans,fixtures=airfields.write(target,sites,design,bed,water,sections,corridors,spans)
        report=dict(routes=list(profiles.values()))
        if (folder/'settlements.json').is_file():
            import settlements
            report['settlements']=settlements.write(target,folder,design,bed,water,profiles,
                sites,sections,spans,rules['columns'],corridors,fixtures)
        if type(rules.get('survey_lod', False)) is not bool:
            raise ValueError('survey_lod must be a boolean')
        local = {} if rules.get('survey_lod') else None
        if corridors is not None:
            import formations
            formations.write(target,folder,survey,design,bed,water,corridors,local)
        if local is not None:
            if not (folder/'habitats.json').is_file():
                raise ValueError('survey_lod requires a habitat grid')
            import terrain_error
            terrain_error.survey_levels(target, bed, spacing, local)
    # Only the staging cache consumes engineering data. It is never a mod input.
    (out/'profiles').write_text(json.dumps(report,
            separators=(',',':'),allow_nan=False),encoding='utf8')
    (out/'package.json').write_text(json.dumps(manifest), encoding='utf8')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    for key in ('design', 'survey', 'out'):
        parser.add_argument(key, type=Path)
    args = parser.parse_args()
    export(args.design, args.survey, args.out)
