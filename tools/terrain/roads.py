"""Materials export fits survey corridors before writing World 2 centre lines.
NumPy searches lateral options with slope costs. SciPy smooths bends and
samples the same bed and water rasters the ground classifier uses.
"""
from collections import Counter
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


def corridor(line, radius, grade, heights, forbidden, station=44, lateral=16):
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
        total = score[:,None]+cost
        parents.append(total.argmin(axis=0))
        score = total.min(axis=0)+penalty[i]
    path = [mid]
    for parent in parents[::-1]:
        path.append(parent[path[-1]])
    return pts[np.arange(len(base)), path[::-1]]


def fit(source, config, bed, water, step):
    def sample(grid, xy):
        return map_coordinates(grid, np.moveaxis(xy[..., ::-1], -1, 0)/step, order=1, mode='nearest')
    surface = np.maximum(bed, water)
    def height(xy):
        return sample(surface, xy)
    wet = (water > -200).astype(float)
    def obstacle(xy):
        return sample(wet, xy)
    lines = [(kind, line) for kind in config for line in source[kind]]
    counts = Counter(tuple(p) for _, line in lines for p in line)
    for kind, style in config.items():
        earthwork = style.get('max_earthwork_m')
        if 'max_earthwork_m' in style and (type(earthwork) not in (int,float)
                or not np.isfinite(earthwork) or earthwork<0):
            raise ValueError(f'{kind} needs a finite nonnegative max_earthwork_m')
        peak = length = 0
        for name, line in lines:
            if name != kind:
                continue
            knots = [0]+[i for i,p in enumerate(line[1:-1],1) if counts[tuple(p)]>1]+[len(line)-1]
            for start, end in zip(knots, knots[1:]):
                guide = np.array(line[start:end+1])*1000
                if min(np.diff(chain(guide))) <= 0 or not 0 < style['grade'] <= 1:
                    raise ValueError('Expected distinct route points and positive grade')
                grade = style['grade']
                route = corridor(guide, style['search_m'], grade, height, obstacle,
                                 style.get("station_m",44), style.get("lateral_m",16))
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
                y = gaussian_filter1d(h, style['vertical_m']/12, mode='nearest')
                y[0], y[-1] = h[0], h[-1]
                limit = max(grade, abs(h[-1]-h[0])/s[-1]+1e-6)
                for i in range(1,len(s)-1):
                    delta, rem = limit*(s[i]-s[i-1]), limit*(s[-1]-s[i])
                    y[i] = np.clip(y[i], max(y[i-1]-delta,y[-1]-rem), min(y[i-1]+delta,y[-1]+rem))
                # A fitted grade can still bury a track or lift it far above
                # a valley. Report the worst station in Creator coordinates.
                if earthwork is not None:
                    delta = np.abs(y-h)
                    worst = delta.argmax()
                    if delta[worst] > earthwork:
                        x,z = xy[worst]/1000
                        raise ValueError(f'{kind} needs {delta[worst]:.2f} m of cut or fill '
                                         f'at ({x:.3f}, {z:.3f}) km. Move the route or extend its approach.')
                peak = max(peak, np.max(abs(np.diff(y)/np.diff(s))))
                length += s[-1]
                yield kind, np.column_stack((xy-(len(bed)-1)*step/2, y))
        print(kind, round(length/1000,2), 'km, peak fitted grade %', round(100*peak,2))


def write(target, folder, bed, water, step, exclusions=None):
    source, config = layers.routes(folder)
    for style in config.values():
        if not (0<=style['search_m']<=4096 and 0<=style['bend_m']<=4096 and 0<style['vertical_m']<=4096):
            raise ValueError('Invalid alignment parameters')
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
    for kind, points in fit(source, config, bed, water, step):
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
            target.write(f'route_span {index} {values}\n'.encode('ascii'))
