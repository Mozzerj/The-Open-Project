"""Shared non-destructive operations for Creator, survey baking and mod export.
Coordinates use the survey's north-west kilometre origin. Pillow rasterises
only the selected shape. Source JSON and the original shoreline stay intact.
"""
import json
import math
from PIL import Image, ImageDraw
import numpy as np
from scipy import ndimage as nd


BRUSHES = {'sculpt','rock','protect','cliff','no_cliff','resistance'}
SHAPES = {'road','habitat','material','erosion','level','exclude'} | BRUSHES


def read(folder, design, kinds=None):
    path = folder/'layers.json'
    if not path.exists():
        return []
    data = json.loads(path.read_text(encoding='utf8'))
    if data.get('version') != 1:
        raise ValueError('Expected layers.json version 1')
    limit = design['half_extent']/500
    result = []
    ids = set()
    for item in data['features']:
        name, kind = item['id'], item['kind']
        if not name or name in ids or kind not in SHAPES:
            raise ValueError(f'Invalid or duplicate feature {name}')
        ids.add(name)
        pts = item['points']
        minimum = 2 if kind == 'road' else 3
        if kind in BRUSHES:
            minimum = 1
            if 'geology' not in design or not design['step'] <= item['radius_m'] <= design['half_extent']:
                raise ValueError(f'Invalid geology brush radius or survey on {name}')
            if kind=='resistance' and not -1<=item['value']<=1:
                raise ValueError('Resistance adjustment must be in -1..1')
            if kind == 'sculpt' and not math.isfinite(item['value']):
                raise ValueError(f'Expected signed metres on {name}')
            if kind == 'rock' and item['preset'] not in design['geology']['rocks']:
                raise ValueError(f'Unknown rock on {name}')
        if len(set(map(tuple, pts))) < minimum or any(len(p)!=2 or not all(0<=x<=limit for x in p) for p in pts):
            raise ValueError(f'Check points on {name}')
        if not 0 <= item.get('feather_m',0) <= design['half_extent']:
            raise ValueError(f'Invalid feather on {name}')
        if kind in ('level','erosion'):
            lo, hi = (-100,100) if kind == 'level' else (0,4)
            if not lo <= item['value'] <= hi:
                raise ValueError(f'Invalid {kind} value on {name}')
        if item.get('enabled',True) and (kinds is None or kind in kinds):
            result.append(item)
    return result


def mask(item, shape, step):
    image = Image.new('L', shape[::-1])
    points = [(round(x*1000/step), round(z*1000/step)) for x,z in item['points']]
    ImageDraw.Draw(image).polygon(points, fill=1)
    return np.asarray(image, dtype=bool)


def stroke(item, shape, step):
    """Rasterise the centreline once. Density of pointer events cannot change strength."""
    radius = item['radius_m']/step
    pts = np.rint(np.asarray(item['points'])*1000/step).astype(int)
    x,z = np.maximum(0,pts.min(axis=0)-math.ceil(radius))
    w,h = np.minimum(shape[::-1],pts.max(axis=0)+math.ceil(radius)+1)-(x,z)
    image = Image.new('L',(int(w),int(h)))
    path = [tuple(p) for p in (pts-(x,z)).tolist()]
    draw = ImageDraw.Draw(image)
    draw.point(path[0],fill=1)
    draw.line(path,fill=1)
    t = np.maximum(0,1-nd.distance_transform_edt(np.asarray(image)==0)/radius).astype('f')
    return np.s_[z:z+h,x:x+w], t*t*(3-2*t)


def bounds(selected, pad):
    """Limit distance transforms to the painted rectangle plus its falloff."""
    rows, cols = (np.flatnonzero(selected.any(axis=k)) for k in (1,0))
    if not len(rows):
        return np.s_[0:0,0:0]
    return tuple(slice(max(0,v[0]-pad),v[-1]+pad+1) for v in (rows,cols))


def protect(gain, selected, step, fade, guard=0):
    # A full extra cell keeps interpolated fine samples inside the brush at zero.
    area = bounds(selected,math.ceil(fade/step)+guard+1)
    if not gain[area].size:
        return
    if fade:
        dist = nd.distance_transform_edt(~selected[area])
        gain[area] *= np.clip((dist-guard)*step/fade,0,1)
    else:
        region = selected[area]
        if guard:
            region = nd.binary_dilation(region,np.ones((3,3)),iterations=guard)
        gain[area][region] = 0


def field(folder, design, shape, kind, initial):
    value = np.full(shape,initial,dtype='f')
    for item in read(folder, design, {kind}):
        selected = mask(item,shape,design['step'])
        width = item.get('feather_m',0)
        if width:
            area = bounds(selected,1)
            weight = np.minimum(1,nd.distance_transform_edt(selected[area])*design['step']/width)
            value[area] += (item['value']-value[area])*weight
        else:
            value[selected] = item['value']
    return value


def paint(folder, design, grid, water, kinds, allowed):
    for item in read(folder,design,kinds):
        code = item['preset']
        if code not in allowed or len(code)!=1:
            raise ValueError(f"Unknown {item['kind']} preset {code} on {item['id']}")
        grid[mask(item,grid.shape,design['step']) & (water<=-200)] = ord(code)


def routes(folder, guides=None, individual=()):
    """Resolve guide overrides once. A preset shared by many guides costs one section.

    Optional metadata is indexed by the resolved section and line number so
    fitting never needs names or point identities embedded in the world file.
    """
    source, config = [json.loads((folder/p).read_text(encoding='utf8')) for p in ('design.json','routes.json')]
    # An optional route section supplies the physical and visual surface of
    # each graded runway. Its axis always follows the same airport record.
    paved = False
    if not isinstance(config, dict):
        raise ValueError("Expected named presets in routes.json")
    for kind,style in config.items():
        if not kind.strip() or kind.startswith('@') or not isinstance(style,dict):
            raise ValueError(f'Invalid route preset {kind}')
        if kind in ('airports','sites','focus') or not isinstance(source.get(kind,[]),list):
            raise ValueError("Use a distinct route name for the airports list")
        source.setdefault(kind,[])
        if type(style.get("runways",False)) is not bool:
            raise ValueError("runways must be a boolean")
        if style.get('runways'):
            if paved or style.get('search_m') or style.get('bend_m') or style.get('crossfall'):
                raise ValueError('Use one straight, flat runway route preset')
            paved = True
            for name,x,z,length,yaw in source.get('airports',[]):
                if name in individual:
                    continue  # A per-airport layout owns this surface.
                a = math.radians(yaw)
                source[kind].append([[x+t*math.cos(a),z+t*math.sin(a)]
                                     for t in (-length/2,length/2)])
    presets = set(config)
    for item in read(folder,source,{'road'}):
        name,style = item['id'],item['preset']
        if style not in presets:
            raise ValueError(f"Unknown road preset on {name}")
        if type(item.get('manual',False)) is not bool:
            raise ValueError(f"Expected manual true or false on {name}")
        if not isinstance(name,str) or any(type(x) not in (int,float) for pt in item['points'] for x in pt):
            raise ValueError(f"Expected a road name and numeric coordinates on {name}")
        pins = item.get('pins',[])
        radius = item.get('junction_radius_m',0)
        if (not isinstance(pins,list) or any(type(i) is not int or not 0<i<len(item['points'])-1 for i in pins)
                or len(set(pins))!=len(pins)):
            raise ValueError(f"Pin each interior road point at most once on {name}")
        if type(radius) not in (int,float) or not 0<=radius<=40:
            raise ValueError(f"Junction radius must be 0–40 m on {name}")
        overrides = item.get('parameters',{})
        extra = {'turn_cost','earthwork_cost','station_m','lateral_m','max_earthwork_m','max_cut_m','max_fill_m'}
        if (not isinstance(overrides,dict) or 'runways' in overrides or
                overrides.keys()-config[style].keys()-extra):
            raise ValueError(f"Unknown road parameter on {name}")
        if overrides or item.get('manual'):
            settings = dict(config[style],**overrides)
            if item.get('manual'):
                settings.update(search_m=0,bend_m=0)
            # Booleans compare equal to 0 / 1 in Python. Reject them before
            # deduplication so a bad override cannot hide behind a preset.
            if any(type(v) is bool for v in overrides.values()):
                raise ValueError(f"Expected numeric or material road parameters on {name}")
            style = next((key for key,value in config.items() if value==settings),None)
            if style is None:
                style = '@'+name
                source[style] = []
                config[style] = settings
                if len(config)>64:
                    raise ValueError(f'Too many road sections on {name}, share route presets')
        if guides is not None:
            guides[style,len(source[style])] = item
        source[style].append(item['points'])
    if len(config)>64:
        raise ValueError('Too many road sections, share route presets')
    for kind,style in config.items():
        if any(isinstance(v,(float,int)) and not math.isfinite(v) for v in style.values()):
            raise ValueError(f'Nonfinite parameter in {kind}')
    return source,config


def eroded_tiles(target, folder, bed, water):
    """Run a second, bounded erosion pass at 2 m inside selected regions.
    24 samples of overlap cover 16 transport steps and the deposition filter.
    Quantise residuals only, keeping the base survey available to all LODs.
    """
    from author import erode
    design = json.loads((folder/'design.json').read_text(encoding='utf8'))
    regions = read(folder,design,{'erosion'})
    if not regions:
        return
    step, half = design['step'], design['half_extent']
    gain = field(folder,design,bed.shape,'erosion',0)
    gain[water>-200] = 0
    brushes = read(folder,design,{'protect'})
    if brushes:
        selected = np.zeros(bed.shape,bool)
        for item in brushes:
            area, weight = stroke(item,bed.shape,step)
            selected[area] |= weight>0
        recipe = folder/'erosion.json'
        fade = json.loads(recipe.read_text(encoding='utf8'))['protect_fade_m'] if recipe.exists() else 0
        protect(gain,selected,step,fade,guard=2)
    # Protect every authored runway and its shoulders.
    axis = np.arange(len(bed))*step/1000
    for _,x,z,length,angle in design.get('airports',[]):
        c,s = np.cos(np.radians(angle)),np.sin(np.radians(angle))
        dx,dz = axis[None,:]-x,axis[:,None]-z
        gain[(abs(c*dx+s*dz)<length/2+.1)&(abs(c*dz-s*dx)<.14)] = 0
    if step>256 or 256%step:
        raise ValueError('Local erosion requires a survey spacing dividing 256 m')
    stride = 256//step
    for z in range(0,len(bed)-1,stride):
        for x in range(0,len(bed)-1,stride):
            if not gain[z:z+stride+1,x:x+stride+1].any():
                continue
            v,u = np.mgrid[-24:152,-24:152]*2
            indices = (z+v/step,x+u/step)
            def sample(values):
                return nd.map_coordinates(values,indices,order=1,mode='nearest')
            h = sample(bed)
            power = sample(gain)
            # Break up long planar slopes without changing the outer survey.
            a,b = u+x*step,v+z*step
            seed = design['seed']%4096
            h += .14*np.sin(.24*a+.13*b+seed)*np.cos(.32*b-.08*a)
            delta = erode(h.copy(),2,power)-h
            residual = np.clip(delta,-.45,.45)*np.minimum(power,1)
            section = np.rint(residual[24:-24,24:-24]*100).astype('int16')
            if np.any(section):
                target.write(f'erosion_tile {x*step} {z*step} '.encode('ascii'))
                target.write((section+78).astype('uint8').tobytes()+b'\n')
