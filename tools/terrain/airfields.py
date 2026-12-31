"""Editable airfields for the public World 2 compiler and Creator.

design.airports owns the existing runway axes in east/south kilometres.
airfields.json adds optional pavement, service areas and simple fixtures.
Author positions use that same origin. All other dimensions are metres.
"""
import json
import math
import re

import numpy as np


_RUNWAY = dict(width_m=30, shoulder_m=3, blend_m=16, grade=0, drain=.9, snow_hold=1,
               surface='K', edge='A', markings=True, marking_style='threshold',
               marking_width_m=.35, marking_colour=0xfff7e0,
               lights_m=60, light_intensity=1, light_height_m=.45, light_colour=0xffedce,
               clearance_m=50, approach_m=2000, approach_deg=3)
_GROUPS = ('taxiways', 'aprons', 'parking', 'buildings')
_LIMITS = dict(width_m=(.4,40), shoulder_m=(0,10), blend_m=(1,40), grade=(-.03,.03),
               drain=(0,1), snow_hold=(0,1), marking_width_m=(.05,2), lights_m=(0,500),
               light_height_m=(.1,8), light_intensity=(0,1), clearance_m=(0,500),
               approach_m=(0,10000), approach_deg=(.5,15), heading_deg=(-360,360),
               radius_m=(.5,100))
_BOX = dict(width_m=(.25,46), depth_m=(.25,46), height_m=(.25,32))


def _unique(pairs):
    result = {}
    for key, value in pairs:
        if key in result:
            raise ValueError(f'airfields.json repeats {key}')
        result[key] = value
    return result


def _keys(obj, allowed, where):
    if not isinstance(obj, dict):
        raise ValueError(f'{where}: expected an object')
    unknown = set(obj).difference(allowed)
    if unknown:
        raise ValueError(f'{where}: unknown field {min(unknown)}')


def _number(value, lo, hi, key):
    if type(value) not in (int,float) or not lo <= value <= hi:
        raise ValueError(f'{key}: expected {lo} to {hi}')


def _check(obj, where, bounds=_LIMITS):
    for key, value in obj.items():
        if key in bounds:
            _number(value, *bounds[key], f'{where} {key}')
        if key.endswith('colour') and (type(value) is not int or not 0 <= value <= 0xffffff):
            raise ValueError(f'{where}: use unsigned RGB24 for {key}')
        if key in ('surface','edge') and (not isinstance(value,str) or not re.fullmatch('[A-Z]',value)):
            raise ValueError(f'{where}: invalid soil column for {key}')
    if type(obj.get('markings',True)) is not bool:
        raise ValueError(f'{where}: markings must be true or false')


def _axis(design, field):
    """Unit vector along increasing station and its right-hand normal."""
    name = field['airport']
    hits = [a for a in design.get('airports',[]) if a[0] == name]
    if len(hits) != 1 or len(hits[0]) != 5:
        raise ValueError(f'{name}: expected one matching design.airports runway')
    _, east, south, length, degrees = hits[0]
    _number(length, .001, design['half_extent']*.003, f'{name} length in km')
    _number(degrees, -360, 360, f'{name} angle in degrees clockwise from east')
    for coord in (east,south):
        _number(coord, 0, design['half_extent']/500, f'{name} centre in km')
    a = math.radians(degrees)
    along = np.array([math.cos(a), math.sin(a)])
    return np.array([east,south])*1000, along, np.array([-along[1],along[0]]), length*500


def _polygon(points, where, noun='apron'):
    """Reject ambiguous self-crossings before using the same outline for soil and height."""
    x,z = points.T
    if abs(x @ np.roll(z,1) - z @ np.roll(x,1)) < .01:
        raise ValueError(f'{where}: {noun} needs positive area')
    if len(np.unique(points,axis=0)) != len(points):
        raise ValueError(f'{where}: repeated {noun} corner')

    def side(a,b,p):
        x,z = np.moveaxis(b-a,-1,0)
        u,v = np.moveaxis(p-a,-1,0)
        return x*v-z*u

    end = np.roll(points,-1,axis=0)
    lo,hi = np.minimum(points,end),np.maximum(points,end)
    for i in range(len(points)-2):
        # Only non-adjacent edges with overlapping bounds can cross.
        span = slice(i+2,len(points)-int(i==0))
        hit = ((hi[span]>=lo[i]) & (lo[span]<=hi[i])).all(axis=1)
        if hit.any():
            a,b,c,d = points[i],end[i],points[span][hit],end[span][hit]
            if np.any((side(a,b,c)*side(a,b,d)<=0) & (side(c,d,a)*side(c,d,b)<=0)):
                raise ValueError(f'{where}: crossing {noun} edges')


def read(folder, design):
    """Validate the optional file once, keeping absent airfields on the old path."""
    path = folder / 'airfields.json'
    if not path.is_file():
        return []
    data = json.loads(path.read_text(encoding='utf8'), object_pairs_hook=_unique)
    _keys(data, ('version','fields'), 'airfields.json')
    if type(data.get('version')) is not int or data['version'] != 1 or not isinstance(data.get('fields'),list):
        raise ValueError('Expected airfields.json version 1 and a fields array')
    side = 2*design['half_extent']
    names, bays = set(), set()
    for field in data['fields']:
        _keys(field, ('airport','runway',*_GROUPS), 'airfields.json')
        name = field.get('airport')
        if not isinstance(name,str) or not name or name in names:
            raise ValueError(f'Missing or duplicate airport {name}')
        names.add(name)
        runway = field.get('runway',{})
        _keys(runway, _RUNWAY, name)
        runway = field['runway'] = {**_RUNWAY, **runway}
        _check(runway, name)
        if runway['marking_style'] not in ('centre','threshold') or 0 < runway['lights_m'] < 10:
            raise ValueError(f'{name}: use centre or threshold markings and light spacing 0 or 10–500 m')
        centre, axis, normal, half = _axis(design, field)
        reach = abs(axis)*half + abs(normal)*(runway['width_m']/2+runway['shoulder_m'])
        if np.any(centre-reach < 0) or np.any(centre+reach > side):
            raise ValueError(f'{name}: runway or shoulders outside the survey')

        profiles = {
            'taxiways': dict(width_m=12, shoulder_m=2, blend_m=12, surface=runway['surface'],
                             edge=runway['edge'], markings=True, drain=runway['drain'], snow_hold=runway['snow_hold']),
            'aprons': dict(surface=runway['surface'], blend_m=32),
            'parking': dict(heading_deg=0, radius_m=12),
            'buildings': dict(width_m=None, depth_m=None, height_m=None, colour=0x7b8276)
        }
        identifiers = set()
        for group, defaults in profiles.items():
            items = field.setdefault(group,[])
            if not isinstance(items,list):
                raise ValueError(f'{name}: expected an array for {group}')
            polygon = group == 'aprons'
            point = group in ('parking','buildings')
            geometry = 'point' if point else 'points'
            for i, item in enumerate(items):
                _keys(item, ('id',geometry,*defaults), f'{name} {group}')
                key = item.get('id')
                if (not isinstance(key,str) or not re.fullmatch(r'[A-Za-z0-9_.-]{1,96}',key)
                        or key in identifiers or group == 'parking' and key in bays):
                    raise ValueError(f'{name}: missing, invalid or duplicate {group} ID {key}')
                identifiers.add(key)
                if group == 'parking':
                    bays.add(key)
                record = items[i] = {**defaults, **item}
                where = f'{name} {key}'
                _check(record, where, _BOX if group == 'buildings' else _LIMITS)
                points = [record.get(geometry)] if point else record.get(geometry)
                if not isinstance(points,list) or len(points) < (3 if polygon else 1 if point else 2):
                    raise ValueError(f'{where}: missing {geometry}')
                for p in points:
                    if not isinstance(p,list) or len(p)!=2:
                        raise ValueError(f'{where}: expected [east, south] in km')
                    for coord in p:
                        _number(coord, 0, side/1000, f'{where} coordinate in km')
                xy = np.array(points)*1000
                if point:
                    radius = record.get('radius_m')
                    pad = radius or np.array([record['width_m'], record['depth_m']])*.5
                    if np.any(xy-pad < 0) or np.any(xy+pad > side):
                        raise ValueError(f'{where}: footprint outside the survey')
                elif polygon:
                    if points[0] == points[-1]:
                        record['points'] = points[:-1]
                        xy = xy[:-1]
                    _polygon(xy,where)
                else:
                    pad = record['width_m']/2 + record['shoulder_m']
                    if np.any(xy-pad < 0) or np.any(xy+pad > side):
                        raise ValueError(f'{where}: taxiway shoulders outside the survey')
                    if np.any(np.linalg.norm(np.diff(xy, axis=0),axis=1) < .1):
                        raise ValueError(f'{where}: taxiway points too close')
    return data['fields']


def _distance(x, z, points, closed):
    """Signed distance to a polygon, or unsigned distance to a route axis."""
    best = np.inf
    inside = False
    for (a,b),(c,d) in zip(points, np.roll(points,-1,axis=0) if closed else points[1:]):
        dx,dz = c-a,d-b
        if dx == dz == 0:
            continue
        t = np.clip(((x-a)*dx+(z-b)*dz)/(dx*dx+dz*dz),0,1)
        best = np.minimum(best, (x-a-dx*t)**2 + (z-b-dz*t)**2)
        if closed and dz:
            inside ^= ((z>b)!=(z>d)) & (x < a+dx*(z-b)/dz)
    return np.where(inside,-1,1)*np.sqrt(best)


def _box(record):
    centre = np.array(record['point'])*1000
    size = np.array([record['width_m'],record['depth_m']])
    return centre + np.array([[-.5,-.5],[.5,-.5],[.5,.5],[-.5,.5]])*size


def _sites(design, field):
    """Centreline and apron geometry shared by grading, materials and fixtures."""
    centre, axis, _, half = _axis(design,field)
    yield field['runway'], np.array([centre-axis*half, centre+axis*half]), False
    for taxi in field['taxiways']:
        yield taxi, np.array(taxi['points'])*1000, False
    for apron in field['aprons']:
        yield apron, np.array(apron['points'])*1000, True


def _patch(shape, step, xy, reach):
    start = np.maximum(0, np.floor((xy.min(axis=0)-reach)/step).astype(int))
    stop = np.minimum(shape[::-1], np.ceil((xy.max(axis=0)+reach)/step).astype(int)+1)
    x,z = (np.arange(a,b)*step for a,b in zip(start,stop))
    area = np.s_[start[1]:stop[1], start[0]:stop[0]]
    return area,x[None,:],z[:,None]


def _sample(bed, points, step):
    from scipy.ndimage import map_coordinates
    xy = np.asarray(points).reshape(-1,2)
    return map_coordinates(bed,xy[:,::-1].T/step,order=1,mode='nearest')


def grade(fields, design, bed, water):
    """After the normal watershed bake, fit a common plane on a private copy.

    One diagonal of guard nodes protects bilinear interpolation at corners.
    Never bridge a wet node or change coastal water levels.
    """
    step = design['step']
    for field in fields:
        centre, axis, _, _ = _axis(design,field)
        level = _sample(bed,centre,step)[0]
        for record,xy,closed in _sites(design,field):
            radius = 0 if closed else record['width_m']/2+record['shoulder_m']
            margin = radius+step*math.sqrt(2)
            fade = record['blend_m']
            area,x,z = _patch(bed.shape,step,xy,margin+fade)
            distance = _distance(x,z,xy,closed)
            dry = water[area] <= -200
            if np.any(~dry & (distance <= margin)):
                name = record.get('id','runway')
                raise ValueError(f"{field['airport']}: water beneath {name} or its interpolation margin")
            t = np.clip((distance-margin)/fade,0,1)
            target = level + field['runway']['grade']*((x-centre[0])*axis[0]+(z-centre[1])*axis[1])
            part = bed[area]
            # The exported survey stores centimetres. Avoid rewriting untouched
            # float32 nodes just because their decimal representations differ.
            new = np.rint((part + (target-part)*(1-t*t*(3-2*t)))*100)
            changed = dry & (t<1) & (new != np.rint(part*100))
            part[changed] = new[changed]/100
    for field in fields:
        _clearance(fields,field,design,bed,water)


def paint(fields, design, cells, water, columns):
    """Route spans supply exact pavement widths. The soil grid supplies aprons."""
    for field in fields:
        for record,xy,closed in _sites(design,field):
            for key in ('surface','edge'):
                if key in record and record[key] not in columns:
                    raise ValueError(f"{field['airport']}: undefined {key} column {record[key]}")
            if closed:
                area,x,z = _patch(cells.shape,design['step'],xy,0)
                mask = _distance(x,z,xy,True) <= 0
                if not mask.any():
                    raise ValueError(f"{record['id']}: apron smaller than a soil cell, enlarge or refine the grid")
                cells[area][mask & (water[area]<=-200)] = ord(record['surface'])


def clear(fields, design, labels, water, runway_label):
    """Use the author's existing clear habitat on all ground occupied by fixtures."""
    step = design['step']
    for field in fields:
        areas = [(xy,closed,0 if closed else rec['width_m']/2+rec['shoulder_m'])
                 for rec,xy,closed in _sites(design,field)]
        areas.extend((_box(box),True,0) for box in field['buildings'])
        for xy,closed,radius in areas:
            reach = radius+step*math.sqrt(2)
            area,x,z = _patch(labels.shape,step,xy,reach)
            mask = _distance(x,z,xy,closed) <= reach
            labels[area][mask & (water[area]<=-200)] = ord(runway_label)


def _segments(path, max_step):
    """Resample each leg independently to preserve bends and branch junctions."""
    for a,b in zip(path,path[1:]):
        count = math.ceil(np.linalg.norm(a-b)/max_step)
        for i in range(count):
            yield a+(b-a)*(i/count)
    yield path[-1]


def write(target, fields, design, bed, water, section_offset, corridors=None, route_spans=0):
    """Pack flat cross-sections into the same spatial index used by road traffic.

    Surface, shoulder column and drainage are read by the ground sampler.
    Only linear markings and sparse fixtures add presentation records.
    """
    styles = {}
    origin = design['half_extent']
    for field in fields:
        for style,xy,closed in _sites(design,field):
            if closed:
                continue
            section = (style['width_m'],style['shoulder_m'],0,style['blend_m'],0,style['drain'],
                       style['surface'],style['edge'],style['edge'])
            # Maintained surfaces use the same seasonal treatment as roads.
            # The habitat continues to control snow outside the shoulders.
            key = section, style['snow_hold']
            if key not in styles:
                index = section_offset + len(styles)
                if index >= 64:
                    raise ValueError('At most 64 route sections. Share compatible airfield surfaces.')
                styles[key] = index
                target.write(('route_section '+' '.join(map(str,section))+'\n').encode('ascii'))
                if style['snow_hold']!=1:
                    target.write(f"route_margin 1 .5 0 0 {style['snow_hold']}\n".encode('ascii'))
            points = np.array(list(_segments(xy,96)))
            route_spans += len(points)-1
            if route_spans > 150000:
                raise ValueError('Exceeds 150000 route spans across roads and airfields')
            heights = _sample(bed,points,design['step'])
            if not np.all(np.abs(heights)<=10000):
                raise ValueError(f"{field['airport']}: invalid airfield elevation")
            stations = np.column_stack((points-origin,heights))
            for a,b in zip(stations,stations[1:]):
                values = ' '.join(f'{v:.3f}' for v in (*a,*b))
                target.write(f'route_span {styles[key]} {values}\n'.encode('ascii'))
            if corridors is not None:
                radius = style['width_m']/2 + style['shoulder_m']
                corridors.extend((x,z,radius) for x,z in _segments(xy-origin,12))
    count = _fixtures(target,fields,design)
    return section_offset+len(styles),route_spans,count


def check_obstacle(field,design,level,corners,height,label):
    """Check both threshold slopes for airfield buildings and nearby settlements."""
    centre,axis,normal,half=_axis(design,field)
    r=field['runway']
    width=max(r['width_m']/2+r['shoulder_m'],r['clearance_m'])
    across=(corners-centre)@normal
    if across.min()>width or across.max() < -width:
        return
    along=(corners-centre)@axis
    near=max(along.min(),-along.max())-half
    if near<=0:
        raise ValueError(f"{field['airport']}: {label} obstructs runway clearance")
    sign=1 if along.min()>0 else -1
    if near<=r['approach_m'] and height>level+sign*half*r['grade']+near*math.tan(math.radians(r['approach_deg'])):
        raise ValueError(f"{field['airport']}: {label} obstructs the approach")


def _clearance(fields, field, design, bed, water):
    """Verify finished survey gradients, dry stands and the in-map approach.

    The approach covers the declared corridor, not just the centreline.
    This is an offline check of survey heights and authored static boxes.
    """
    centre, axis, normal, half = _axis(design,field)
    step = design['step']
    level = _sample(bed,centre,step)[0]
    name, r = field['airport'],field['runway']
    radius = r['width_m']/2+r['shoulder_m']
    side = design['half_extent']*2
    along = np.linspace(-half,half,math.ceil(2*half/min(8,step))+1)
    cross = np.array([-radius,0,radius])
    runway = centre+along[:,None,None]*axis+cross[None,:,None]*normal
    actual = _sample(bed,runway,step).reshape(-1,3)
    if np.any(abs(actual-(level+along[:,None]*r['grade']))>.015):
        raise ValueError(f'{name}: runway grade changed, check intersecting airfields')
    slope = math.tan(math.radians(r['approach_deg']))
    width = max(radius,r['clearance_m'])
    if r['approach_m']:
        cross = np.linspace(-width,width,math.ceil(2*width/min(step,8))+1)
        distances = np.linspace(0,r['approach_m'],math.ceil(r['approach_m']/min(step,8))+1)[1:]
        for sign in (-1,1):
            # Bound temporary grids even for a one-metre survey.
            for start in range(0,len(distances),64):
                t = distances[start:start+64]
                positions = centre + axis*sign*(half+t[:,None,None])+normal*cross[None,:,None]
                valid = ((positions >= 0)&(positions <= side)).all(axis=2)
                ground = _sample(bed,positions,step).reshape(valid.shape)
                limit = level+sign*half*r['grade']+t[:,None]*slope
                if np.any(valid & (ground > limit+.015)):
                    raise ValueError(f'{name}: terrain obstructs the approach, check clearance and grade')

    for owner in fields:
        for box in owner['buildings']:
            corners = _box(box)
            footprint = np.vstack((corners,corners.mean(axis=0)))
            height = max(_sample(bed,footprint,step))+box['height_m']
            check_obstacle(field,design,level,corners,height,box['id'])

    occupied = []
    for bay in field['parking']:
        p = np.array(bay['point'])*1000
        radius = bay['radius_m']
        if not any(_distance(*p,np.array(a['points'])*1000,True)<=-radius for a in field['aprons']):
            raise ValueError(f"{name}: parking {bay['id']} must fit entirely inside an apron")
        if any(np.linalg.norm(p-q)<radius+r2 for q,r2 in occupied):
            raise ValueError(f"{name}: overlapping parking clearance at {bay['id']}")
        for rec,path,closed in _sites(design,field):
            if not closed and _distance(*p,path,False) < radius+rec['width_m']/2+rec['shoulder_m']:
                raise ValueError(f"{name}: parking {bay['id']} obstructs an aircraft route")
        for box in field['buildings']:
            if _distance(*p,_box(box),True)<radius:
                raise ValueError(f"{name}: {box['id']} overlaps parking {bay['id']}")
        occupied.append((p,radius))
    for box in field['buildings']:
        corners = _box(box)
        area,x,z = _patch(bed.shape,step,corners,step*math.sqrt(2))
        if np.any((water[area]>-200) & (_distance(x,z,corners,True)<=step*math.sqrt(2))):
            raise ValueError(f"{name}: water under {box['id']}")
        for taxi in field['taxiways']:
            route = np.array(taxi['points'])*1000
            # A line/box crossing can occur between the authored taxiway nodes.
            width = taxi['width_m']/2+taxi['shoulder_m']
            expanded = np.array([corners.min(axis=0)-width,corners.max(axis=0)+width])
            for a,b in zip(route,route[1:]):
                delta = b-a
                fixed = delta==0
                if np.any(fixed & ((a<expanded[0]) | (a>expanded[1]))):
                    continue
                t = (expanded[:,~fixed]-a[~fixed])/delta[~fixed]
                if max(0,t.min(axis=0).max()) <= min(1,t.max(axis=0).min()):
                    raise ValueError(f"{name}: {box['id']} obstructs {taxi['id']}")


def _fixtures(target, fields, design):
    """Static survey records only. Beacons use tint, without individual light passes."""
    count = 0
    origin = design['half_extent']

    def emit(kind, *values):
        nonlocal count
        count += 1
        if count > 16384:
            raise ValueError('Exceeds 16384 map fixtures. Increase light spacing or simplify markings.')
        text = ' '.join(f'{x:.4f}' if isinstance(x,(float,np.floating)) else str(x) for x in values)
        target.write(f'{kind} {text}\n'.encode('ascii'))

    def mark(a,b,width,colour):
        path = _segments((a,b),96)
        start = next(path)
        for end in path:
            if np.linalg.norm(end-start) >= .1:
                emit('marking',*(start-origin),*(end-origin),width,colour)
            start = end

    for field in fields:
        centre,axis,normal,half = _axis(design,field)
        r = field['runway']
        width = r['marking_width_m']
        if r['markings']:
            # Evenly fit a whole number of centre dashes between thresholds.
            count_pairs = max(1,round(2*half/60))
            pitch = 2*half/count_pairs
            for i in range(count_pairs):
                mid = centre+axis*((i+.5)*pitch-half)
                mark(mid-axis*pitch*.25,mid+axis*pitch*.25,width,r['marking_colour'])
            if r['marking_style']=='threshold':
                span = normal*(r['width_m']*.42)
                for sign in (-1,1):
                    mid = centre+axis*sign*(half-min(half*.2,5))
                    mark(mid-span,mid+span,min(2*width,half*.25),r['marking_colour'])
        if r['lights_m'] and r['light_intensity']:
            intervals = max(1,math.ceil(half*2/r['lights_m']))
            colour = sum(round(((r['light_colour']>>i)&255)*r['light_intensity'])<<i for i in (0,8,16))
            taxis = [(np.array(t['points'])*1000,t['width_m']/2+t['shoulder_m']) for t in field['taxiways']]
            for sign in (-1,1):
                edge = centre+normal*sign*(r['width_m']/2+r['shoulder_m'])
                for i in range(intervals+1):
                    p = edge+axis*half*(2*i/intervals-1)
                    if not any(_distance(*p,xy,False)<=radius for xy,radius in taxis):
                        emit('beacon',*(p-origin),r['light_height_m'],colour)
        for taxi in field['taxiways']:
            if taxi['markings']:
                path = np.array(taxi['points'])*1000
                for a,b in zip(path,path[1:]):
                    mark(a,b,width,0xffca42)
        for bay in field['parking']:
            p = np.array(bay['point'])*1000
            emit('parking',bay['id'],*(p-origin),bay['heading_deg'],bay['radius_m'])
            if r['markings']:
                angle = math.radians(bay['heading_deg'])
                tip = np.array([math.sin(angle),-math.cos(angle)])*bay['radius_m']*.6
                wing = np.array([-tip[1],tip[0]])*.65
                mark(p-tip,p+tip,width,0xffca42)
                mark(p+tip-wing,p+tip+wing,width,0xffca42)
        for box in field['buildings']:
            p = np.array(box['point'])*1000
            emit('site_box',*(p-origin),box['width_m'],box['depth_m'],box['height_m'],box['colour'])
    return count
