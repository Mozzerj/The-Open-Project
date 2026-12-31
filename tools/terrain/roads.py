"""Materials export fits survey corridors before writing World 2 centre lines.
NumPy searches lateral options with slope costs. SciPy smooths bends and
samples the same bed and water rasters the ground classifier uses.
"""
from collections import Counter
import json
import layers
from PIL import Image
import numpy as np
from scipy.ndimage import gaussian_filter1d, map_coordinates


def chain(points):
    return np.r_[0., np.cumsum(np.linalg.norm(np.diff(points, axis=0), axis=1))]


def resample(points, step):
    s = chain(points)
    t = np.linspace(0, s[-1], max(2, int(np.ceil(s[-1]/step))+1))
    return np.stack([np.interp(t, s, col) for col in points.T], axis=1)


def corridor(line, radius, grade, heights, forbidden, station=44, lateral=16, turn_cost=0, earthwork_cost=0):
    # Bound the quadratic cost per station, including creator overrides.
    if not (12 <= station <= 128 and 2 <= lateral <= 64 and 0 <= radius < lateral*33):
        raise ValueError("Invalid corridor spacing or more than 65 candidates")
    # Dynamic programming across successive cross sections. Straight travel
    # wins on level ground. Backtrack once instead of steering at each hill.
    if radius == 0:
        return line
    base = resample(line, station)
    if len(base) < 4:
        return base
    tangent = np.gradient(gaussian_filter1d(base, 2, axis=0), axis=0)
    normal = tangent[:, ::-1]*[-1, 1]/np.maximum(.001, np.linalg.norm(tangent, axis=1)[:, None])
    offsets = np.arange(-(radius//lateral), radius//lateral+1)*lateral
    mid = len(offsets)//2
    pts = base[:, None]+normal[:, None]*offsets[None, :, None]
    h = heights(pts)
    penalty = 5000*forbidden(pts) + .18*(offsets/max(radius, 1))**2
    score = np.full(len(offsets), np.inf)
    score[mid] = 0
    parents = []
    for i in range(1, len(base)):
        length = np.linalg.norm(pts[i-1,:,None]-pts[i], axis=-1)
        slope = abs(h[i-1,:,None]-h[i])/np.maximum(1, length)
        cost = (length/station + ((offsets[:,None]-offsets)/(station*42/44))**2 +
                .22*(slope/grade)**2 + 25*np.maximum(0, slope/grade-1)**2)
        if turn_cost and parents:
            # Compare each candidate with the best incoming segment at the
            # previous station. Keep the same quadratic search and parent table.
            incoming = pts[i-1]-pts[i-2,parents[-1]]
            dot = ((pts[i]-pts[i-1,:,None])*incoming[:,None]).sum(axis=2)
            cosine = dot/np.maximum(.001,length*np.linalg.norm(incoming,axis=1)[:,None])
            cost += turn_cost*(1-np.clip(cosine,-1,1))
        if earthwork_cost:
            # A ridge or stream can fall between two otherwise cheap stations.
            midpoint = .5*(pts[i-1,:,None]+pts[i])
            deviation = heights(midpoint)-.5*(h[i-1,:,None]+h[i])
            cost += earthwork_cost*abs(deviation)+5000*forbidden(midpoint)
        total = score[:,None]+cost
        parents.append(total.argmin(axis=0))
        score = total.min(axis=0)+penalty[i]
    path = [mid]
    for parent in parents[::-1]:
        path.append(parent[path[-1]])
    return pts[np.arange(len(base)), path[::-1]]


def junctions(guides):
    """Only explicit shared coordinates form a junction. Never weld a near miss."""
    uses = Counter(tuple(point) for item in guides.values() for point in item['points'])
    radii = {}
    for item in guides.values():
        radius = item.get('junction_radius_m',0)
        if radius:
            for p in map(tuple,item['points']):
                if uses[p]>1:
                    radii[p] = max(radii.get(p,0),radius)
    return radii


def project_grade(s, h, y, grade, label, point, pad=None):
    # Intersect the grade reachable from the last station with the grade
    # needed to reach the locked end. Never silently relax a preset.
    required = abs(float(h[-1])-float(h[0]))/s[-1]
    if required>grade+1e-9:
        raise ValueError(f'{label} needs {required:.2%} grade to reach {point} km '
                         f'(limit {grade:.2%}). Lengthen the approach or move a pin.')
    y[0],y[-1] = h[0],h[-1]
    rise = grade*s
    if pad is not None:
        # Pad boundaries can leave sub-metre spans. Budget whole millimetres
        # of rise between rounded stations so export cannot break their grade.
        allowance = np.floor(np.diff(rise)*1000)
        allowance[pad[:-1] & pad[1:]] = 0
        rise = np.r_[0.,np.cumsum(allowance)]/1000
        y[:] = np.round(y,3)
        if abs(y[-1]-y[0])>rise[-1]+1e-8:
            raise ValueError(f'{label} cannot meet grade at {point} km. '
                             'Reduce the junction radius or lengthen the approach.')
    for i in range(1,len(s)-1):
        delta,rem = rise[i]-rise[i-1],rise[-1]-rise[i]
        y[i] = min(max(y[i],y[i-1]-delta,y[-1]-rem),y[i-1]+delta,y[-1]+rem)


def fit(source, config, bed, water, step, guides=None, record=None):
    def sample(grid, xy):
        return map_coordinates(grid, np.moveaxis(xy[..., ::-1], -1, 0)/step, order=1, mode='nearest')
    surface = np.maximum(bed, water)
    def height(xy):
        return sample(surface, xy)
    wet = (water > -200).astype(float)
    def obstacle(xy):
        return sample(wet, xy)
    guides = guides or {}
    radii = junctions(guides)
    counts = Counter(tuple(p) for kind in config for line in source[kind] for p in line)
    for kind, style in config.items():
        for key in ('max_earthwork_m','max_cut_m','max_fill_m'):
            if key in style and (type(style[key]) not in (int,float) or
                                 not np.isfinite(style[key]) or style[key]<0):
                raise ValueError(f'{kind} needs a finite nonnegative {key}')
        peak = length = 0
        for index,line in enumerate(source[kind]):
            item = guides.get((kind,index),{})
            label = item.get('id',f'{kind} {index+1}')
            pins = set(item.get('pins',[]))
            if len(line)<2 or any(p==q for p,q in zip(line,line[1:])):
                raise ValueError(f'{label} needs distinct consecutive road points')
            knots = [0]+[i for i,p in enumerate(line[1:-1],1)
                         if i in pins or counts[tuple(p)]>1]+[len(line)-1]
            for start, end in zip(knots, knots[1:]):
                guide = np.array(line[start:end+1])*1000
                if min(np.diff(chain(guide))) <= 0 or not 0 < style['grade'] <= 1:
                    raise ValueError('Expected distinct route points and positive grade')
                grade = style['grade']
                route = corridor(guide, style['search_m'], grade, height, obstacle,
                                 style.get("station_m",44), style.get("lateral_m",16),
                                 style.get("turn_cost",0),style.get("earthwork_cost",0))
                # Smooth horizontal curvature independently of the vertical grade.
                # Keep common junctions pinned and reject shortcuts across water.
                for path in (route, guide):
                    points = resample(path, 8)
                    if not style['bend_m']:
                        xy = np.concatenate([resample(segment,12)[:-1] for segment in (path[i:i+2] for i in range(len(path)-1))]+[path[-1:]])
                        break
                    smooth = gaussian_filter1d(points, style['bend_m']/8, axis=0, mode='nearest')
                    s = chain(points)
                    blend = np.minimum(1, np.minimum(s,s[-1]-s)/style['bend_m'])
                    curve = points+(smooth-points)*blend[:,None]
                    # Keep through-road tangents continuous at shared junctions.
                    # The branch still terminates at the exact authored point.
                    reach = min(.45*s[-1], 2.5*style['bend_m'])
                    for k, distance, sign in ((start,s,1), (end,s[-1]-s,-1)):
                        if k==0 or k==len(line)-1:
                            continue
                        v = np.diff(np.array(line[k-1:k+2]), axis=0)
                        direction = (v/np.linalg.norm(v,axis=1)[:,None]).sum(axis=0)
                        tangent = direction/max(.001,np.linalg.norm(direction))
                        u = np.minimum(1,distance/reach)
                        target = np.array(line[k])*1000+sign*distance[:,None]*tangent
                        curve += (target-curve)*((1-u)**2*(1+2*u))[:,None]
                    xy = resample(curve, 12)
                    if obstacle(xy).sum() <= obstacle(resample(guide,12)).sum()+.05:
                        break
                s = chain(xy)
                h = height(xy)
                if not np.all(np.diff(s)>.032):
                    raise ValueError(f'{label} has overlapping or too-close stations')
                y = gaussian_filter1d(h, style['vertical_m']/12, mode='nearest')
                # Insert just the pad boundaries. Even a small junction must
                # survive 12 m station spacing without refining an entire road.
                join = [radii.get(tuple(line[k]),0) for k in (start,end)]
                if any(join):
                    extra = []
                    for t in (join[0]/2,join[0],s[-1]-join[1]/2,s[-1]-join[1]):
                        if 0<t<s[-1] and np.min(abs(s-t))>.1 and all(abs(u-t)>.1 for u in extra):
                            extra.append(t)
                    if extra:
                        refined = np.sort(np.r_[s,extra])
                        xy = np.column_stack([np.interp(refined,s,c) for c in xy.T])
                        y = np.interp(refined,s,y)
                        h,s = height(xy),refined
                # A common level inner pad and smooth outer taper. Enforce the
                # requested maximum grade last, even on short approaches.
                taper = None
                for radius,dist,level in ((join[0],s,h[0]),(join[1],s[-1]-s,h[-1])):
                    if radius:
                        u = np.clip(2*dist/radius-1,0,1)
                        weight = u*u*(3-2*u)
                        y = level+(y-level)*weight
                        taper = weight if taper is None else np.minimum(taper,weight)
                if taper is not None:
                    xy = np.round(xy,3)
                    s = chain(xy)
                project_grade(s,h,y,grade,label,line[end],None if taper is None else taper==0)
                if any(k in style for k in ('max_cut_m','max_fill_m','max_earthwork_m')):
                    for key,delta in (('max_cut_m',h-y),('max_fill_m',y-h)):
                        limit = min(style.get(key,np.inf),style.get('max_earthwork_m',np.inf))
                        worst = delta.argmax()
                        if delta[worst]>limit:
                            x,z = xy[worst]/1000
                            raise ValueError(f'{label} needs {delta[worst]:.2f} m of cut or fill '
                                             f'({key} limit {limit:g} m) at ({x:.3f}, {z:.3f}) km. '
                                             'Move the route or extend its approach.')
                if record:
                    record(label,style,xy,h,y,taper)
                peak = max(peak, np.max(abs(np.diff(y)/np.diff(s))))
                length += s[-1]
                yield kind, np.column_stack((xy-(len(bed)-1)*step/2, y))
        print(kind, round(length/1000,2), 'km, peak fitted grade %', round(100*peak,2))



# Keep the portable text format within RoadNetwork's bounds. This check runs
# for unused presets too, before an invalid map can replace a working preview.
def validate(kind, style, columns):
    ranges = dict(width_m=(.4,40), shoulder_m=(0,10), crossfall=(0,.15),
                  blend_m=(1,40), ditch_m=(0,2), drain=(0,1), grade=(0,1),
                  vertical_m=(0,4096), search_m=(0,4096), bend_m=(0,4096))
    defaults = dict(station_m=44,lateral_m=16)
    codes = {'surface','edge','bank'}
    optional = {'turn_cost','earthwork_cost','max_earthwork_m','max_cut_m','max_fill_m','rut_m','wheel_spacing_m',
                'wheel_width_m','bank_m','encroachment','bank_wave_m','tread_m',
                'rut_variation','rut_lip_ratio','rut_snow_hold','trunk_clearance_m',
                'young_clearance_m','regrowth','strip_m','snow_hold','snow_edge_m',
                'snow_wave_m','slush','runways'}
    missing = (ranges.keys() | codes)-style.keys()
    unknown = style.keys()-ranges.keys()-defaults.keys()-codes-optional
    if missing or unknown:
        raise ValueError(f'{kind} needs valid road fields, missing {sorted(missing)}, unknown {sorted(unknown)}')
    for name in codes:
        value = style[name]
        if not isinstance(value,str) or len(value)!=1 or not 'A'<=value<='Z' or value not in columns:
            raise ValueError(f'{kind} needs a defined {name} soil column, got {value!r}')
    for name in style.keys()-codes-{'runways'}:
        v = style[name]
        if type(v) not in (float,int) or not np.isfinite(v) or v<0:
            raise ValueError(f'{kind} needs a finite nonnegative {name}')
    for key in ('turn_cost','earthwork_cost'):
        if style.get(key,0)>10:
            raise ValueError(f'{kind} needs {key} between 0 and 10')
    ranges.update(station_m=(12,128), lateral_m=(2,64))
    for name,(lo,hi) in ranges.items():
        value = style.get(name,defaults.get(name))
        if not lo<=value<=hi or (name in ('grade','vertical_m') and not value):
            raise ValueError(f'Invalid {name} on {kind} ({lo} to {hi}, grade and vertical smoothing must be positive)')
    if style['search_m'] >= style.get('lateral_m',16)*33:
        raise ValueError(f'{kind} needs at most 65 corridor candidates. Reduce search_m or increase lateral_m.')
    for first,rest in [('trunk_clearance_m',{'young_clearance_m','regrowth','strip_m','snow_hold'}),
                       ('rut_m',{'wheel_spacing_m','wheel_width_m','bank_m','encroachment'})]:
        if (style.get(first,0) and rest-style.keys()) or (first not in style and rest & style.keys()):
            raise ValueError(f'{kind} needs the complete {first} group')
    if 'trunk_clearance_m' in style and style['trunk_clearance_m']<.25:
        raise ValueError(f'{kind} needs trunk_clearance_m of at least 0.25 m')
    if style.keys() & {'bank_wave_m','tread_m','rut_lip_ratio','rut_variation'} and not style.get('rut_m'):
        raise ValueError(f'{kind} needs rut_m for road wear')


def profile(report, label, style, xy, bed, water, step, y):
    """Cache ground and the serialised centreline, never ship UI samples to players."""
    data = report.setdefault(label,dict(id=label,points=[],length_m=0.,peak_grade=0.,
        max_cut_m=0.,max_fill_m=0.,cut_m3=0.,fill_m3=0.,warnings=[],
        width_m=style["width_m"],shoulder_m=style["shoulder_m"],blend_m=style["blend_m"],surface=style["surface"]))
    # One row at a shared station. Preserve centimetres in survey heights
    # and millimetres in fitted heights, matching the exported World 2 records.
    xy = np.round(xy,3)
    y = np.round(y.astype(float),3)
    ground = np.round(map_coordinates(bed,xy[:,::-1].T/step,order=1,mode='nearest').astype(float),2)
    points = np.column_stack((xy/1000,ground,y))
    data['points'].extend(points[1 if data['points'] else 0:].tolist())
    ds = np.linalg.norm(np.diff(xy,axis=0),axis=1)
    data['length_m'] += float(ds.sum())
    peak = float(np.max(np.abs(np.diff(y))/ds))
    data['peak_grade'] = max(data['peak_grade'],peak)
    # Approximate the road prism using centre height and running width.
    # Split a cut/fill crossing at its zero so the two volumes never cancel.
    for side,d in (('cut',ground-y),('fill',y-ground)):
        a,b = d[:-1],d[1:]
        area = (np.maximum(0,a)+np.maximum(0,b))*.5
        cross = a*b<0
        area[cross] *= np.maximum(a[cross],b[cross])/np.abs(a[cross]-b[cross])
        data[side+'_m3'] += float(area@ds)*style['width_m']
        key = 'max_'+side+'_m'
        data[key] = max(data[key],float(d.max()))
    warnings = data['warnings']
    if peak>=.99*style['grade'] and 'Near grade limit' not in warnings:
        warnings.append('Near grade limit')
    wet = map_coordinates(water,xy[:,::-1].T/step,order=0,mode='nearest')
    if np.any(wet>-200) and 'Check stream crossing' not in warnings:
        warnings.append('Check stream crossing')


def write(target, folder, bed, water, step, exclusions=None, profiles=None, individual=()):
    guides = {}
    source, config = layers.routes(folder,guides,individual)
    ground = folder/'ground.json'
    columns = json.loads(ground.read_bytes())['columns'] if ground.exists() else 'ABCDEFGHIJKLMNOPQRSTUVWXYZ'
    for kind,style in config.items():
        validate(kind,style,columns)
        fields = [style[k] for k in ('width_m','shoulder_m','crossfall','blend_m','ditch_m','drain','surface','edge','bank')]
        target.write(('route_section '+' '.join(map(str, fields))+'\n').encode('ascii'))
        edge_keys=('snow_edge_m','snow_wave_m','slush')
        varied=any(k in style for k in edge_keys)
        if 'rut_snow_hold' in style and (varied or 'trunk_clearance_m' not in style or
                style.get('snow_hold')!=1 or not style.get('rut_m') or not 0<=style['rut_snow_hold']<=1):
            raise ValueError('Rut-only snow needs a worn route, snow_hold 1, no edge group and rut_snow_hold in [0,1]')
        if varied and ('trunk_clearance_m' not in style or not all(k in style for k in edge_keys)):
            raise ValueError('Snow edges require a route margin, snow_edge_m, snow_wave_m and slush')
        if 'trunk_clearance_m' in style:
            limits = [style[k] for k in ('trunk_clearance_m','young_clearance_m','regrowth','strip_m','snow_hold')]
            mature,young,growth,strip,snow = limits
            reach = style['blend_m']+style['shoulder_m']
            if not (0<=snow<=1 and .25<=young<=mature<=reach and 0<=growth<=1 and 0<=strip<=reach):
                raise ValueError('Check tree clearances, regrowth probability and verge width')
            if varied:
                reach,wave,slush=(style[k] for k in edge_keys)
                if not (0<=reach<=min(4,style['width_m']/2) and 5<=wave<=40 and 0<=slush<=1):
                    raise ValueError('Check snow edge reach, wavelength and slush fraction')
                limits.extend((reach,wave,slush))
            if 'rut_snow_hold' in style:
                limits.extend(('ruts',style['rut_snow_hold']))
            target.write(('route_margin '+' '.join(map(str,limits))+'\n').encode('ascii'))
        if 'rut_lip_ratio' in style and ('rut_variation' not in style or not 0 <= style['rut_lip_ratio'] <= .6):
            raise ValueError('Provide rut_variation and a rut_lip_ratio from 0 to 0.6')
        if 'rut_variation' in style and not style.get('rut_m',0):
            raise ValueError('Rut variation requires a worn route')
        if style.get('rut_m',0):
            values = [style[k] for k in ('rut_m','wheel_spacing_m','wheel_width_m','bank_m','encroachment')]
            depth,gauge,width,bank,grass = values
            if not (0<depth<=.25 and .1<=width<=2 and width<gauge and gauge+width<style['width_m']
                    and 0<=bank<=1 and 0<=grass<=1):
                raise ValueError('Check rut depth, gauge, width, bank and encroachment')
            if 'bank_wave_m' in style:
                if not 1 <= style['bank_wave_m'] <= 100:
                    raise ValueError('Bank wavelength must be 1 to 100 metres')
                values.append(style['bank_wave_m'])
            if 'tread_m' in style:
                if 'bank_wave_m' not in style or not 0 <= style['tread_m'] <= .03:
                    raise ValueError('Provide bank_wave_m and 0 to 0.03 metres of tread relief')
                values.append(style['tread_m'])
            if 'rut_variation' in style:
                if 'tread_m' not in style or not 0 <= style['rut_variation'] <= 1:
                    raise ValueError('Provide tread_m and rut variation from 0 to 1')
                values.append(style['rut_variation'])
                if 'rut_lip_ratio' in style:
                    values.append(style['rut_lip_ratio'])
            target.write(('route_wear '+' '.join(map(str,values))+'\n').encode('ascii'))
    shore = (water<=-200) if 'geology' in source else np.asarray(Image.open(folder/'shore.png'))
    taper = None
    def record(label,style,xy,h,y,weights):
        nonlocal taper
        taper = weights
        if profiles is not None:
            profile(profiles,label,style,xy,bed,water,step,y)

    span_count = 0
    for kind, points in fit(source, config, bed, water, step, guides, record):
        span_count += len(points)-1
        lengths = np.sum(np.diff(np.round(points[:,:2],3).astype('f'),axis=0)**2,axis=1)
        if span_count > 150000:
            raise ValueError('Road network exceeds 150000 spans. Shorten or split the network.')
        if (not np.isfinite(points).all() or np.max(abs(points[:,2]))>10000 or
                np.max(abs(points[:,:2]))>(len(bed)-1)*step/2 or
                np.any(lengths<=.001) or np.any(lengths>128**2)):
            raise ValueError(f'Invalid route span on {kind}. Check survey bounds and point spacing.')
        # Reject shortcuts over sea or lake. Small stream crossings are raised
        # on the water datum by the same vertical profile as the approaches.
        nodes = np.rint(points[:, :2]/step+(len(bed)-1)/2).astype(int)
        if np.any(nodes<0) or np.any(nodes>=len(bed)) or np.any(shore[nodes[:,1],nodes[:,0]] != 1):
            raise ValueError(f'{kind} enters a lake or sea')
        index = list(config).index(kind)
        style = config[kind]
        if exclusions is not None:
            exclusions.extend((x,z,style['width_m']/2+style['shoulder_m']) for x,z,_ in points)
        drainage = None
        if style.get('rut_variation',0):
            # Store a shared coefficient at each station. Flat bottoms hold
            # water and steep outlets drain faster, including at span seams.
            grades = np.diff(points[:,2])/np.maximum(.01,np.linalg.norm(np.diff(points[:,:2],axis=0),axis=1))
            left, right = np.r_[grades[0], grades], np.r_[grades, grades[-1]]
            outlet = np.maximum(0,np.maximum(left,-right))
            change = np.clip(outlet*6-.10,-.1,.55)
            drainage = np.clip(style['drain']+style['rut_variation']*change,0,1)
        for i,(a,b) in enumerate(zip(points, points[1:])):
            values = ' '.join(f'{v:.3f}' for v in (*a,*b))
            if drainage is not None:
                values += f' {drainage[i]:.4f} {drainage[i+1]:.4f}'
            if taper is not None and min(taper[i],taper[i+1])<1:
                values += f' taper {taper[i]:.5f} {taper[i+1]:.5f}'
            target.write(f'route_span {index} {values}\n'.encode('ascii'))
    return len(config),span_count
