"""World 2 mountain authoring for build_world and independent creators.
NumPy/SciPy work in metric coordinates. Pillow draws ridge guides. The game
only sees the common survey, soil and water records, never the generation graph.
"""
import math
import numpy as np
from scipy import ndimage as nd
from PIL import Image, ImageDraw
import layers
import grid


def validate(d):
    g = d['geology']
    half, step = d['half_extent'], d['step']
    if (g['version'] != 1 or not isinstance(step,int) or step < 1 or
            not isinstance(half,int) or half & (half-1) or not 1024 <= half <= 131072 or
            2*half%step or not 2 <= 2*half//step <= 2048 or not 0 <= d['seed'] < 2**64):
        raise ValueError('Check geology version, extent, sample spacing and seed')
    if 'ridges' in g:
        import ridges
        ridges.validate(g['ridges'],half/500)
    def point(p):
        if len(p)!=2 or not all(0<=a<=half/500 for a in p):
            raise ValueError(f'Expected a point in kilometres inside the survey, got {p}')
    for name, rock in g['rocks'].items():
        if (not 0<=rock['hardness']<=1 or not 0<=rock['erodibility']<=1 or
                not math.isfinite(rock['strike_deg']) or len(rock['soil'])!=1):
            raise ValueError(f'Invalid rock preset {name}')
    if g['default'] not in g['rocks'] or len(g['rocks'])>255:
        raise ValueError('Invalid default or too many rock presets')
    if not (g['relief_m']>0 and g['fracture_km']>0 and isinstance(g['branches'],int)):
        raise ValueError('Expected positive relief and fracture scales and a whole branch count')
    for detail in [g]+g.get('detail',[]):
        if 'centre' in detail:
            point(detail['centre'])
        if any(scale<=0 or not math.isfinite(amp) for scale,amp in detail['bands']):
            raise ValueError('Invalid noise wavelength or amplitude')
    if any(p['radius_km']<=0 for p in g['passes']+g['peaks']):
        raise ValueError('Peaks and passes require positive radii')
    for region in g['uplift']:
        point(region['centre'])
        if min(region['axes_km'])<=0 or region['rock'] not in g['rocks']:
            raise ValueError('Invalid geological region')
    for guide in g['ranges']+g['valleys']:
        if len(guide['points'])<2 or not guide['width_km']>0:
            raise ValueError('Invalid range or valley guide')
        for p in guide['points']:
            point(p)
    for feature in g['passes']+g['peaks']+g['lakes']:
        point(feature['centre'])
    for channel in g.get('channels',[]):
        nodes = channel.get('points',[])
        if (not 2<=len(nodes)<=512 or not step<=channel.get('bank_m',0)<=half
                or not .02<=channel.get('depth_m',0)<channel.get('level_m',0)-.01
                or not math.isfinite(channel['level_m'])):
            raise ValueError('Check channel point count, bank width, depth and level')
        for i,p in enumerate(nodes):
            point(p[:2])
            if len(p)!=3 or not 3*step<=p[2]<=half*2 or (i and p[:2]==nodes[i-1][:2]):
                raise ValueError('Distinct channel points need a full width of at least three grid steps')
    for lake in g['lakes']:
        if not math.isfinite(lake['level_m']) or not lake['level_m']>0:
            raise ValueError('Inland lakes require a positive level')
        width, relief, shelf = (lake.get(k,0) for k in ('shore_width_m','shore_relief_m','shore_shelf'))
        if (any(type(v) not in (float,int) for v in (width,relief,shelf))
                or not (width==0 and relief==shelf==0 or
                        step<=width<=half and 0<=relief<=width/2 and 0<=shelf<=1)):
            raise ValueError('Lake shore width must span one grid step to half the map, '
                             'relief at most half that width and shelf strength 0 to 1')
    if not 0<=g['branches']<=128 or len(g['ranges'])>128 or not 0<=g['warp_km']<=half/1000:
        raise ValueError('Invalid branch count, range count or warp')


def terrain(folder,d):
    validate(d)
    g = d['geology']
    step = d['step']
    n = 1+2*d['half_extent']//step
    km = step/1000
    shape = (n,n)
    rng = np.random.default_rng(d['seed'])
    axis = np.arange(n,dtype='f')*km
    x,z = axis[None,:],axis[:,None]

    def noise(size):
        # Interpolate a small lattice instead of filtering the entire map.
        m = min(n,max(2,round(n*km/size)+1))
        return nd.zoom(rng.standard_normal((m,m),dtype='f'),n/m,order=3,mode='reflect')

    def warp():
        return g['warp_km']*(.58*noise(2.6)+.19*noise(.94)+.052*noise(.31)+.012*noise(.09))

    u,v = x+warp(),z+warp()
    rocks = list(g['rocks'])
    lithology = np.full(shape,rocks.index(g['default']),dtype='uint8')
    bed = np.full(shape,g['base_m'],dtype='f')
    for region in g['uplift']:
        a,b = region['centre']
        w,h = region['axes_km']
        angle = math.radians(region['angle_deg'])
        c,s = math.cos(angle),math.sin(angle)
        r2 = ((c*(u-a)+s*(v-b))/w)**2+((c*(v-b)-s*(u-a))/h)**2
        bed += region['height_m']*np.exp(-r2)
        lithology[r2<=1] = rocks.index(region['rock'])
    strokes = layers.read(folder,d,layers.BRUSHES)
    for item in strokes:
        if item['kind']=='rock':
            area,weight = layers.stroke(item,shape,step)
            lithology[area][weight>0] = rocks.index(item['preset'])

    def prop(key):
        return np.array([g['rocks'][r][key] for r in rocks],dtype='f')[lithology]

    # Draw one distance field per width group, independent of branch count.
    guide_step = g['guide_step_m']
    if guide_step<step or 2*d['half_extent']%guide_step:
        raise ValueError('Guide lattice must divide the map extent')
    side = 1+2*d['half_extent']//guide_step
    guide_km = guide_step/1000
    indices = np.stack((v,u))/guide_km
    def distance(lines):
        image = Image.new('L',(side,side),1)
        pen = ImageDraw.Draw(image)
        for pts in lines:
            pen.line([tuple(p) for p in np.rint(np.asarray(pts)/guide_km).astype(int).tolist()],fill=0)
        dist = nd.distance_transform_edt(np.asarray(image)).astype('f')*guide_km
        return nd.map_coordinates(dist,indices,order=1,mode='nearest')

    uplift = np.zeros_like(bed)
    for group in g['ranges']:
        pts = np.asarray(group['points'])
        length = np.r_[0,np.cumsum(np.linalg.norm(np.diff(pts,axis=0),axis=1))]
        width = group['width_km']
        primary = np.maximum(0,1-distance([pts])/width)**1.65
        branches = []
        for t in rng.uniform(0,length[-1],g['branches']):
            i = min(len(pts)-2,np.searchsorted(length,t,side='right')-1)
            origin = np.array([np.interp(t,length,p) for p in pts.T])
            angle = math.atan2(*(pts[i+1]-pts[i])[::-1])+rng.choice([-1,1])*rng.uniform(.65,1.55)
            end = origin+width*rng.uniform(.28,.91)*np.array([math.cos(angle),math.sin(angle)])
            branches.append([origin,end])
        if branches:
            flank = np.maximum(0,1-distance(branches)/(.31*width))**1.5
            primary += .29*flank*np.sqrt(primary)*(1-primary)
        np.maximum(uplift,primary*group['height_m'],out=uplift)
    uplift *= np.clip(1+.16*noise(1.55)+.065*noise(.54),.6,1.4)
    if 'ridges' in g:
        import ridges
        ridges.apply(uplift,u,v,g['ridges'],d['seed'],step)
    bed += uplift
    for sign,items in ((1,g['peaks']),(-1,g['passes'])):
        for p in items:
            a,b = p['centre']
            t = np.maximum(0,1-np.hypot(u-a,v-b)/p['radius_km'])
            bed += sign*p['height_m']*t**(1.5 if sign>0 else 2)
    # Trough guides establish initial catchments. Ice erosion belongs to G02.
    relief = noise(1.25)*.65+noise(.48)*.28+noise(.17)*.11
    for valley in g['valleys']:
        width = valley['width_km']*np.clip(1+valley['variation']*relief,.55,1.55)
        t = np.minimum(1,distance([valley['points']])/width)
        t = t*t*(3-2*t)
        bed += (valley['floor_m']+valley['roughness_m']*relief-bed)*(1-t)
    del indices, uplift, relief
    factor = np.clip((bed-g['base_m'])/g['relief_m'],.05,1)
    # Smooth the influence on geometry across rock contacts while retaining hard soil labels.
    strength = nd.gaussian_filter(.4+.6*prop('hardness'),1.5)*factor
    # Reduce only the procedural detail bands on low-gradient shelves and
    # basin floors. Leave the regional height, sculpt brushes and rock intact.
    floor=g.get('ridges',{}).get('structure',{}).get('floor_grade',0)
    band_strength=strength
    if floor:
        # Average slope magnitudes, not opposing normals. A narrow summit
        # otherwise reads as flat and cuts a one-sample hole in the mask.
        grade=np.hypot(*np.gradient(bed,step))
        window=2*max(1,round(g['ridges']['structure']['blend_m']/step))+1
        mean=nd.uniform_filter(grade,window)
        t=np.minimum(nd.uniform_filter(mean,window)/floor,1)
        band_strength=strength*t*t*(3-2*t)
    coherence=g.get('ridges',{}).get('morphology',{}).get('coherence',0)
    for scale,amplitude in g['bands']:
        if coherence:
            # Leave long uplift waves intact while exposing coherent faces.
            amplitude*=1-coherence*max(0,1-scale*1000/g['ridges']['spacing_m'])
        bed += amplitude*band_strength*(.65-np.abs(noise(scale)))
    angle = np.deg2rad(prop('strike_deg'))
    phase = (u*np.cos(angle)+v*np.sin(angle))*math.tau/g['fracture_km']
    bed += strength*g['fracture_m']*nd.gaussian_filter(np.sin(phase+noise(.36)),1)
    # Only evaluate the smallest wavelengths inside the designated detail window.
    for detail in g.get('detail',[]):
        a,b = detail['centre']
        radius = detail['size_km']/2
        if not km<radius<=d['half_extent']/1000 or not km<=a<=axis[-1] or not km<=b<=axis[-1]:
            raise ValueError('Invalid detail window')
        i,j = [slice(max(0,round((p-radius)/km)),min(n,round((p+radius)/km))) for p in (b,a)]
        fade = np.clip((radius-np.maximum(abs(x[:,j]-a),abs(z[i]-b)))/(.15*radius),0,1)
        for scale,amplitude in detail['bands']:
            shape2 = tuple(max(2,min(m,round(m*km/scale))) for m in fade.shape)
            fine = nd.zoom(rng.standard_normal(shape2,dtype='f'),np.divide(fade.shape,shape2))
            bed[i,j] += fade*strength[i,j]*amplitude*(.65-np.abs(fine))

    if layers.read(folder,d,{'level'}):
        bed += layers.field(folder,d,shape,'level',0)
    protected = np.zeros_like(bed,dtype=bool)
    for item in strokes:
        if item['kind']=='sculpt':
            area,weight = layers.stroke(item,shape,step)
            bed[area] += item['value']*weight
        if item['kind']=='protect':
            area,weight = layers.stroke(item,shape,step)
            protected[area] |= weight>0
    if not np.isfinite(bed).all() or bed.min()<=0:
        raise ValueError('Inland survey needs finite, above-sea-level elevations')
    return np.round(bed,2),lithology,protected


def carve_channels(bed,d,protected):
    """Cut level reaches after erosion. Limit work to each segment's bounds.
    Use the deepest section at bends so repeated segments cannot dig twice.
    Coordinates are km from the NW corner and width is bank to bank in m.
    """
    step = d['step']
    for channel in d['geology'].get('channels',[]):
        bank,depth,level = (channel[k] for k in ('bank_m','depth_m','level_m'))
        # Two corner cuts round a guide while retaining both endpoints.
        path = np.array(channel['points'],dtype=float)*[1000,1000,.5]
        for _ in range(2):
            a,b = path[:-1],path[1:]
            path = np.vstack((path[0],np.stack((.75*a+.25*b,.25*a+.75*b),axis=1).reshape(-1,3),path[-1]))
        result = bed.copy()
        for (x,z,r),(ex,ez,er) in zip(path,path[1:]):
            radius = max(r,er)+bank
            x0,z0 = (max(0,math.floor((v-radius)/step)) for v in (min(x,ex),min(z,ez)))
            x1,z1 = (min(len(bed),math.ceil((v+radius)/step)+1) for v in (max(x,ex),max(z,ez)))
            rows,cols = np.ogrid[z0:z1,x0:x1]
            u,v = cols*step-x,rows*step-z
            dx,dz = ex-x,ez-z
            t = np.clip((u*dx+v*dz)/max(dx*dx+dz*dz,1e-12),0,1)
            dist = np.hypot(u-t*dx,v-t*dz)
            width = r+(er-r)*t
            # Parabolic bed and a smooth join into the unmodified hillside.
            fade = np.clip((dist-width)/bank,0,1)
            original = bed[z0:z1,x0:x1]
            target = level-depth*np.maximum(0,1-(dist/width)**2)
            target += (original-target)*fade**2*(3-2*fade)
            patch = result[z0:z1,x0:x1]
            np.minimum(patch,target,out=patch,where=(fade<1)&~protected[z0:z1,x0:x1])
        np.round(result,2,out=bed)


def flood_lake(bed,seed,level):
    """Use identical connectivity for the shoreline preview and final water."""
    if bed[seed]>=level:
        raise ValueError('Move lake seed below water or adjust lake level')
    flooded = np.zeros(bed.shape,dtype=bool)
    flooded[seed] = True
    nd.binary_propagation(flooded,mask=bed<level,output=flooded)
    return flooded


def shape_shores(bed,d,rock,protected):
    """Alter the actual bed before the final flood. Work in the connected
    margin, with ledges following local rock strike and shelves in gentle bays.
    A fixed lattice keeps detail stable when moving the seed within a lake.
    """
    step = d['step']
    for lake in d['geology']['lakes']:
        width = lake.get('shore_width_m',0)
        relief,shelf = lake.get('shore_relief_m',0),lake.get('shore_shelf',0)
        if not width or not (relief or shelf):
            continue
        level = round(lake['level_m'],2)
        seed = tuple(round(p*1000/step) for p in lake['centre'][::-1])
        wet = flood_lake(bed,seed,level)
        pad = math.ceil(width/step)+1
        area = tuple(slice(max(0,i.start-pad),min(len(bed),i.stop+pad))
                     for i in nd.find_objects(wet.view('uint8'),max_label=1)[0])
        patch = wet[area]
        edge = nd.binary_dilation(patch)^nd.binary_erosion(patch)
        distance = nd.distance_transform_edt(~edge)*step
        z,x = np.nonzero((distance<width)&~protected[area])
        t = 1-distance[z,x]/width
        weight = t*t*(3-2*t)
        z,x = z+area[0].start,x+area[1].start
        # Keep the boundary, seed and protected survey points unchanged.
        mask = ((x>0)&(z>0)&(x<len(bed)-1)&(z<len(bed)-1)&
                ((z!=seed[0])|(x!=seed[1])))
        x,z,weight = x[mask],z[mask],weight[mask]
        delta = bed[z,x]-level
        grade = np.hypot(bed[z,x+1]-bed[z,x-1],bed[z+1,x]-bed[z-1,x])/(2*step)
        geology = list(d['geology']['rocks'].values())
        index = rock[z,x]
        strike = np.radians([r['strike_deg'] for r in geology])[index]
        hardness = np.array([r['hardness'] for r in geology])[index]
        # Two coherent scales. Orient the shorter variation along bedding.
        rng = np.random.default_rng(d['seed'])
        span = max(2,width/step)
        size = math.ceil(len(bed)/span)+4
        def variation(u,v):
            lattice = rng.standard_normal((size,size),dtype='f')
            return nd.map_coordinates(lattice,[u/span,v/span],mode='reflect',order=1)
        form = variation(x,z)
        ledge = variation(x*np.cos(strike)+z*np.sin(strike),
                          2*(z*np.cos(strike)-x*np.sin(strike)))
        steep = np.clip(grade*2,0,1)
        shift = np.tanh(.8*form+.55*ledge)*relief*steep*(.5+.5*hardness)
        bench = shelf*(1-steep)*np.clip(.65+.5*form,0,1)
        height = level+delta+weight*(shift-bench*delta)
        bed[z,x] = np.round(np.maximum(.01,height),2)


def drainage(bed,d,fill,edges=None):
    """Flood connected lake beds at survey resolution. Route initial catchments
    at the configured coarser spacing on a copy, retaining closed basins."""
    g = d['geology']
    water = np.full_like(bed,-200)
    seeds = list(g['lakes'])
    if edges is None:
        seeds.extend(dict(centre=c['points'][0][:2],level_m=c['level_m'])
                     for c in g.get('channels',[]))
    for i,lake in enumerate(seeds):
        level = round(lake['level_m'],2)
        seed = tuple(round(p*1000/d['step']) for p in lake['centre'][::-1])
        if i>=len(g['lakes']) and water[seed]==np.float32(level):
            continue  # Joined reaches share a single flood.
        flooded = flood_lake(bed,seed,level)
        if (flooded[[0,-1]].any() or flooded[:,[0,-1]].any() or (water[flooded]>0).any()):
            raise ValueError('Lake overlaps another lake or spills outside the survey')
        water[flooded] = level
    stride = g['drainage_step_m']//d['step']
    if not isinstance(stride,int) or (len(bed)-1)//max(1,stride)>512 or stride<1 or stride*d['step']!=g['drainage_step_m'] or (len(bed)-1)%stride:
        raise ValueError('Drainage spacing must divide the map, align to nodes and give at most 512 intervals')
    surface = np.maximum(bed[::stride,::stride],water[::stride,::stride])
    runoff = np.ones_like(surface,dtype='i')
    if edges is not None:
        # Preliminary routing needs the ordered graph, not basin labels.
        spill=fill(surface,runoff=runoff,edges=edges)
        return water,None,runoff,spill-surface
    basins = np.zeros(surface.shape,'i')
    # Every edge node is an open outlet. Give each a unique catchment ID.
    basins[[0,-1],:] = np.arange(1,2*len(surface)+1).reshape(2,-1)
    basins[1:-1,[0,-1]] = np.arange(2*len(surface)+1,4*len(surface)-3).reshape(-1,2)
    spill = fill(surface,basins,runoff)
    return water,basins,runoff,spill-surface


def bake(folder,out,d,fill):
    import erosion
    cfg = erosion.settings(folder,d)
    bed,rock,protected = terrain(folder,d)
    if 'networks' in d['geology']:
        import networks
        profile=d['geology']['networks']
        networks.validate(profile,d['geology']['drainage_step_m'])
        if (profile['channel_m'] or profile['rock_m'] or 'differential' in profile
                    or profile.get('facets',{}).get('depth_m')):
            edges=[]
            water,_,flow,depth=drainage(bed,d,fill,edges)
            bed=networks.shape(folder,d,bed,rock,protected,water,flow,depth,edges)
            del edges,water,flow,depth
    if cfg:
        bed,loose = erosion.evolve(folder,d,bed,rock,protected,cfg,fill)
        out.mkdir(parents=True, exist_ok=True)
        np.save(out/'Loose.npy',loose,allow_pickle=False)
    shape_shores(bed,d,rock,protected)
    carve_channels(bed,d,protected)
    if d.get('airports'):
        from author import grade_runways, check_runways
        km = d['step']/1000
        axis = np.arange(len(bed))*km
        grade_runways(d,bed,np.broadcast_to(axis,bed.shape),np.broadcast_to(axis[:,None],bed.shape))
        np.round(bed,2,out=bed)
    water,basins,flow,sinks = drainage(bed,d,fill)
    if d.get('airports'):
        check_runways(d,bed,km,water)
    out.mkdir(parents=True,exist_ok=True)
    grid.write(out/'survey.map',bed,d['half_extent'],d['focus'])
    for key,values in [('Bed',bed),('Water',water),('Rock',rock)]:
        np.save(out/(key+'.npy'),values,allow_pickle=False)
    np.savez(out/'flow.npz',receivers=basins,area=flow,depressions=sinks,
             protected=np.packbits(protected))
    image = Image.fromarray(np.rint(255*np.clip(np.log1p(flow)/np.log1p(flow.max()),0,1)).astype('uint8'))
    image.resize(bed.shape,Image.Resampling.BILINEAR).save(out/'Runoff.png')
    # Optional editor underlay. Never overwrite an author's source folder.
    small = bed[::2,::2]
    v,u = np.gradient(small,2*d['step'])
    light = (.6*u+.5*v+.48)/np.sqrt(1+u*u+v*v)
    shade = np.clip(102+105*light+.024*(small-1100),20,245)
    rgb = np.stack([shade*.96,shade,shade*1.02],axis=-1).astype('uint8')
    rgb[water[::2,::2]>0] = [38,125,166]
    Image.fromarray(rgb).save(out/'relief.jpg',quality=88)
    print('Survey (m)',bed.min(),bed.max(),'Lake area (km²)',np.count_nonzero(water>0)*(d['step']/1000)**2)
