"""Public map baker for local bedrock and talus. The World 2 reader samples
the resulting sparse tiles for all views, navigation and collision. NumPy and
SciPy operate on one bounded region with a feathered edge and no runtime solve.
"""
import json
import math
from pathlib import Path
import numpy as np
from scipy import ndimage as nd
import layers


def inputs(folder):
    name=folder/'strata.json'
    if not name.exists():
        return []
    cfg=json.loads(name.read_text(encoding='utf8'))
    result=[name,Path(__file__)]
    if 'boulder' in cfg:
        mesh=cfg['boulder']['mesh']
        if not mesh.endswith('.json') or Path(mesh).name!=mesh or '\\' in mesh or ':' in mesh:
            raise ValueError('Supply a local stone mesh filename')
        result.append(folder/mesh)
    if 'photo' in cfg:
        photo=cfg['photo']
        if not photo.endswith(('.jpg','.png')) or Path(photo).name!=photo or '\\' in photo or ':' in photo:
            raise ValueError('Supply a local rock photo filename')
        result.append(folder/photo)
    if 'scan' in cfg:
        for key in ('albedo','height','normal','roughness','ao'):
            path=cfg['scan'][key]
            if not path.endswith(('.jpg','.png')) or Path(path).name!=path or any(c in path for c in (chr(92),':','/')):
                raise ValueError('Expected a local scan filename for '+key)
            result.append(folder/path)
    return result


def pack_scan(folder,s):
    """Compile matched PBR inputs once, level first, two BC3 layers per mip.
    The alpha channels preserve independent roughness and height precision."""
    from PIL import Image,ImageEnhance
    from io import BytesIO
    side=s['side']
    def channel(key,mode='L'):
        with Image.open(folder/s[key]) as im:
            if im.width!=im.height or not side<=im.width<=4096:
                raise ValueError('Expected a square scan at or above target size for '+key)
            return im.convert(mode).resize((side,side),Image.Resampling.LANCZOS)
    colour=ImageEnhance.Color(channel('albedo','RGB')).enhance(s['saturation'])
    colour=colour.point(lambda v:v*s['gain'])
    u,v,_=channel('normal','RGB').split()
    maps=[Image.merge('RGBA',(*colour.split(),channel('roughness'))),
          Image.merge('RGBA',(u,v,channel('ao'),channel('height')))]
    data=bytearray()
    while side:
        for i,image in enumerate(maps):
            stream=BytesIO()
            image.save(stream,'DDS',pixel_format='DXT5')
            raw=stream.getvalue()
            if raw[84:88]!=b'DXT5' or len(raw)!=128+max(4,side)**2:
                raise ValueError('Pillow needs DDS DXT5 encoding support to compile scans')
            data.extend(raw[128:])
            if side>1:
                # Alpha is a scalar material channel. Filter it independently.
                maps[i]=Image.merge('RGBA',tuple(c.reduce(2) for c in image.split()))
        side//=2
    return data


def validate(cfg,design):
    if cfg['version']!=1 or 'geology' not in design:
        raise ValueError('Strata version 1 requires geological terrain')
    for k,lo,hi in [('radius_m',64,1024),('fade_m',16,cfg['radius_m']),('strike_deg',-360,360),
                    ('dip_deg',-85,85),('period_m',4,500),('fold_m',0,150),('joint_width_m',.1,20),
                    ('fracture_loss',0,1),('slip_m',0,90),('ice_bearing_deg',-360,360),('cut_m',0,38),
                    ('steps',1,96),('transport_steps',1,96),('slope_deg',0,80),
                    ('shade',0,1),('debris_fraction',0,1),('talus_deg',10,75),('repeat_m',1,64)]:
        if not lo<=cfg[k]<=hi:
            raise ValueError('Invalid strata setting '+k)
    if any(type(cfg[k])!=int for k in ['steps','transport_steps','texture']) or not 0<=cfg['texture']<8:
        raise ValueError('Check integer strata counts and atlas index')
    if len(cfg['tint'])!=6 or not 0<=int(cfg['tint'],16)<=0xffffff:
        raise ValueError('Invalid strata colour')
    edge=0
    for end,hard in cfg['bands']:
        if not edge<end<=1 or not 0<=hard<=1:
            raise ValueError('Use increasing band ends and hardness in 0..1')
        edge=end
    if edge!=1 or len(cfg['joint_spacing_m'])!=2 or not all(2<=v<=1024 for v in cfg['joint_spacing_m']):
        raise ValueError('Check band coverage and both fracture spacings')
    if len(cfg['centre_km'])!=2 or not all(cfg['radius_m']+4<=p*1000<=2*design['half_extent']-cfg['radius_m']-4 for p in cfg['centre_km']):
        raise ValueError('Keep the formation within the map')
    if 'photo_relief' in cfg and ('photo' not in cfg or not 0<=cfg['photo_relief']<=5):
        raise ValueError('Photo relief requires a source photo and strength in 0..5')
    if 'fractures' in cfg:
        f=cfg['fractures']
        if (type(f['seed'])!=int or not 0<=f['seed']<=2147483647 or
            any(not 0<=f[k]<=1 for k in ('variation','collapse','outcrop_density','fine_fraction')) or
            not 0<=f['fine_m']<=.44):
            raise ValueError('Invalid fracture seed, variation, collapse, detail or outcrop settings')
    if type(cfg.get('regional_bed',False))!=bool or (cfg.get('regional_bed') and 'retention' not in cfg):
        raise ValueError('Regional bed needs a retention profile')
    if 'outcrops' in cfg:
        r=cfg['outcrops']
        if not ('fractures' in cfg and .05<=r['soil_m']<=10 and 0<=r['slab_m']<=4 and
                0<=r['grade'][0]<r['grade'][1]<=8 and 2<=r['shelter_m']<=40 and
                0<=r['erosion_bias']<=1 and 0<=r['connection_m']<=8 and
                0<r['fade_m']<=r['reach_m']):
            raise ValueError('Invalid exposed bed settings')
    if 'retention' in cfg:
        r=cfg['retention']
        if not ('outcrops' in cfg and 0<=r['grade'][0]<r['grade'][1]<=8 and
                all(0<=r[k]<=1 for k in ('drift','hollow','sun_loss','lift')) and
                all(0<=r[k]<=360 for k in ('solar_deg','prevailing_deg')) and
                0<=r['rise_m'][0]<r['rise_m'][1]<=.4):
            raise ValueError('Invalid local snow retention profile')
        if 'shelter' in r or 'snow_breakup' in r:
            if 'refinement' in cfg or not all(0<=r.get(k,-1)<=1 for k in ('shelter','snow_breakup')):
                raise ValueError('Set shelter and snow_breakup together in 0..1, under refinement when present')
    if 'stone' in cfg:
        s=cfg['stone']
        a,b,c=s['ranges_m']
        if not (0<a<b<c<=100 and 0<=s['depth_m']<=.08 and 0<=s['height_blend']<=1 and
                2<=s['broad_repeat_m']<=256 and cfg.get('photo_relief',0)>0):
            raise ValueError('Stone relief requires a packed photograph and increasing ranges')
    if 'scan' in cfg:
        s=cfg['scan']
        lo,hi=s['samples']
        if not ('stone' in cfg and 'photo' in cfg and type(s['side'])==int and s['side'] in (1024,2048)
                and 0<=s['saturation']<=1 and 0<s['gain']<=4 and 0<=s['normal_gain']<=2
                and 0<s['near_m']<cfg['stone']['ranges_m'][1] and cfg['stone']['ranges_m'][2]<=s['fade_m']<s['end_m']<=300
                and type(lo)==type(hi)==int and 2<=lo<=hi<=16
                and 0<=s['snow_edge']<=1 and .02<=s['snow_feather']<=.5):
            raise ValueError('Invalid scan resolution, fallback, shading or relief budget')
    if 'boulder' not in cfg:
        return
    stone=cfg['boulder']
    if not 6<=stone['spacing_m']<=128 or not 0<=stone['density']<=1:
        raise ValueError('Invalid debris spacing or density')


def skin(path,record):
    data=json.loads(path.read_text(encoding='utf8'))
    if len(data['levels'])!=2:
        raise ValueError('Provide two levels for stone meshes')
    for level,lod in enumerate(data['levels']):
        vertices=np.asarray(lod['vertices'],dtype='f')
        indices=np.asarray(lod['indices'])
        if (vertices.ndim!=2 or vertices.shape[1]!=3 or len(vertices)>7500 or
            indices.ndim!=1 or indices.dtype.kind not in 'iu' or len(indices)%3 or
            not 3<=len(indices)<=7500 or indices.min()<0 or indices.max()>=len(vertices) or
            not np.isfinite(vertices).all() or abs(vertices).max()>1 or vertices[:,1].min()<0):
            raise ValueError('Invalid normalised stone mesh')
        record('rock_skin',level,len(vertices),len(indices),*vertices.ravel(),*indices)


def smooth(x):
    t=np.clip(x,0,1)
    return t*t*(3-2*t)


def faults(cfg,x,z,u,v):
    """Two families of broken joints. Each secondary trace ends at a
    primary shear zone. Work in survey metres so edits stay local."""
    f=cfg['fractures']
    def noise(spacing,seed):
        # Fixed lattice offsets avoid a world-sized noise allocation.
        i,j=np.floor(x.min()/spacing),np.floor(z.min()/spacing)
        a,b=x/spacing-i,z/spacing-j
        rows,cols=np.mgrid[-1:int(b.max())+3,-1:int(a.max())+3]
        phase=(rows+j)*71.83+(cols+i)*139.17+seed*13.76
        field=np.sin(phase)*19391.7
        return nd.map_coordinates(2*(field-np.floor(field))-1,(b+1,a+1),
                                  order=1,output=np.float32)
    seed=f['seed']
    a,b=cfg['joint_spacing_m']
    large=noise(a,seed)
    broken=noise(b,seed+1)
    minor=noise(b*.45,seed+2)
    # A variable-width shear offsets strata on either side. Discontinuous
    # cross joints follow the damaged side and die into intact bedrock.
    warp=.35*large+.15*minor
    axis=u+.34*v+a*warp
    plane=v-.18*u+b*(.44*broken+.19*minor)
    main=np.abs((axis+a*.5)%a-a*.5)
    branch=np.abs((plane+b*.5)%b-b*.5)
    width=cfg['joint_width_m']
    slit=1-smooth(main/(width*(1.5+.55*broken)))
    split=(1-smooth(branch/width))*smooth(.47+broken+minor*.57)*smooth(main/width)
    crack=np.maximum(slit,split)
    slip=cfg['slip_m']*(large+.36*minor+np.sign(np.sin(axis*math.pi/a))*slit*.4)
    return crack,slip,large,broken,minor


def scree(base,loose,weight,cfg):
    """Eight-way steepest descent with a diagonal travel cost. Route
    simultaneous transfers only between eligible cells, without wrapping."""
    limit=cfg.get('sample_m',2)*math.tan(math.radians(cfg['talus_deg']))
    valid=weight>0
    valid[[0,-1],:]=False
    valid[:,[0,-1]]=False
    directions=[(1,0),(-1,0),(0,-1),(0,1),(1,1),(-1,1),(1,-1),(-1,-1)]
    for _ in range(cfg['transport_steps']):
        surface=np.where(valid,base+loose,np.inf)
        slope=np.zeros_like(base)
        choice=np.zeros(base.shape,dtype=np.uint8)
        for k,d in enumerate(directions):
            gap=(base+loose-np.roll(surface,d,(0,1)))/math.hypot(*d)
            choice[gap>slope]=k
            np.maximum(slope,gap,out=slope)
        move=np.where(valid,np.minimum(loose,np.maximum(0,slope-limit)*.38),0)
        if move.max()<.001:
            break
        loose-=move
        for k,(j,i) in enumerate(directions):
            loose+=np.roll(np.where(choice==k,move,0),(-j,-i),(0,1))
    return loose


def carve(cfg,x,z,h,rock,paint,weight,profile=None):
    # Evaluate the tilted bedding planes again as erosion exposes deeper rock.
    angle=math.radians(cfg['strike_deg'])
    u=x*math.cos(angle)+z*math.sin(angle)
    v=z*math.cos(angle)-x*math.sin(angle)
    fold=cfg['fold_m']*(np.sin(.012*u+.007*v)+.38*np.sin(.028*v-.013*u))
    dip=math.radians(cfg['dip_deg'])
    # Different wavelengths break up continuous shelves. Displaced blocks
    # share the same underlying bands, even where faults interrupt them.
    local=u+.41*v+fold
    shear=np.sin(local*.026)+.49*np.sin(v*.073)+.19*np.cos(u*.16)
    slip=cfg['slip_m']*(np.tanh(5*shear)+.37*np.tanh(3*np.sin(.048*v+.17*fold)))
    phase=v*math.sin(dip)+fold+slip
    a,b=cfg['joint_spacing_m']
    fissure=np.minimum(abs((u+fold*.48)%a-a*.5),abs((v+.29*u+fold*.33)%b-b*.5))
    seam=np.minimum(fissure,abs(shear)*18)
    joints=cfg['fracture_loss']*(1-smooth(seam/cfg['joint_width_m']))
    f=cfg.get('fractures')
    if f:
        crack,offset,large,broken,minor=faults(cfg,x,z,u,v)
        phase=v*math.sin(dip)+fold+offset
        joints=crack*cfg['fracture_loss']
        # Broken rock can lose an exposed wedge along the joint. Broad
        # variations in bed continuity leave long unbroken buttresses.
        collapse=f['collapse']*np.maximum(0,broken+.25)*crack
        variation=f['variation']
        continuity=smooth(.62+variation*(large-.55*minor))
        matrix=np.clip(rock+.25*broken+.13*minor,0,1)
    dz,dx=np.gradient(h,cfg.get('sample_m',2))
    grade=np.hypot(dx,dz)
    ice=math.radians(cfg['ice_bearing_deg'])
    lee=np.clip((dz*math.cos(ice)-dx*math.sin(ice))/(grade+.01),-1,1)
    active=smooth((grade-math.tan(math.radians(cfg['slope_deg'])))/.48)*weight
    weather=.76+.12*np.sin(.05*u+.013*v)+.09*np.sin(.16*v+.04*u)+.03*np.cos(.42*u-.31*v)
    rate=active*weather*(.80+.18*lee)*cfg['cut_m']/cfg['steps']
    # The cliff chart samples these same courses at sub-metre spacing.
    if profile:
        import cliff
        phase2=cliff.phase(profile,z)
        # Limit additional displacement to the surveyed fault neighbourhood.
        r=cfg['outcrops']
        a,b=profile['toe_m']
        dist=np.hypot(np.maximum(0,np.maximum(a-x,x-a-profile['run_m'])),
                      np.maximum(0,np.maximum(b-z,z-b-profile['length_m'])))
        local=smooth((r['reach_m']-dist)/r['fade_m'])
    else:
        local=1
    cut=np.zeros_like(h)
    for _ in range(cfg['steps']):
        depth=((h-cut)*math.cos(dip)+phase)/cfg['period_m']%1
        if f:
            # Warp thickness without changing the order of the layers.
            depth=(depth+.14*variation*broken*np.sin(depth*math.tau))%1
        strength=np.zeros_like(h)
        for end,hard in reversed(cfg['bands']):
            strength[depth<end]=hard
        if f:
            strength=matrix+(strength-matrix)*(.51*continuity)
            strength=np.clip(strength+paint,0,1)*(1-joints)
        else:
            strength=np.clip(.82*strength+.18*rock+paint,0,1)*(1-joints)
        if profile:
            hard=cliff.bands(profile,h-cut+phase2)
            bias=local*cfg['outcrops']['erosion_bias']
            strength=np.clip(strength+bias*(hard-.5)*strength*(1-strength)*3,0,1)
        cut+=rate*(1-strength)
    if f:
        cut=np.minimum(cfg['cut_m'],cut+rate*cfg['steps']*collapse)
        loose=scree(h-cut,cut*cfg['debris_fraction'],weight,cfg)
        # Soften deposits alone. Leave competent edges and cracks angular.
        delta=nd.gaussian_filter(loose,.72)-cut
        if 'outcrops' in cfg:
            r=cfg['outcrops']
            # Differential recession exposes connected shelves in the
            # physical lattice. Retain the same protected survey margins.
            soil=smooth(loose/r['soil_m'])
            relief=strength if not profile else .5*(hard+strength)
            shelves=smooth((relief-.25)*2)*smooth((grade-r['grade'][0])/.45)
            delta+=local*r['slab_m']*nd.gaussian_filter(shelves*(1-soil),.55)
            active=strength
        return np.clip(delta*np.minimum(1,weight*6),-39,39),loose,active
    # Move fragments down the steepest cardinal gradient. Simultaneous
    # transfers avoid directional bias from processing the grid in row order.
    base=h-cut
    loose=cut*cfg['debris_fraction']
    limit=cfg.get('sample_m',2)*math.tan(math.radians(cfg['talus_deg']))
    for _ in range(cfg['transport_steps']):
        surface=base+loose
        low=nd.minimum_filter(surface,footprint=[[0,1,0],[1,1,1],[0,1,0]],mode='nearest')
        move=np.minimum(loose,np.maximum(0,(surface-low-limit)*.45))
        loose-=move
        for axis,d in [(0,-1),(1,1),(0,1),(1,-1)]:
            send=np.where(np.roll(surface,-d,axis)==low,move,0)
            loose+=np.roll(send,d,axis)*weight
            move-=send
    return np.clip(nd.gaussian_filter(loose-cut,.62)*np.minimum(1,weight*6),-39,39),loose,active


def page_errors(record,origin,height,changed,centre=None):
    """Test the actual ACB/ADC diagonals against every fine sample once.
    Measure perpendicular deviation from the triangle plane on steep walls.
    Retain vertical error at crests and a vertical bound on every page.
    """
    for width in (64,128,256):
        step=width//32
        v,u=np.mgrid[:16*step+1,:16*step+1].astype('f')/step
        i=np.minimum(u.astype(int),15)
        j=np.minimum(v.astype(int),15)
        u-=i
        v-=j
        n=width//2
        for z in range(0,len(height)-n,n):
            for x in range(0,height.shape[1]-n,n):
                if not changed[z:z+n+1,x:x+n+1].any():
                    continue
                fine=height[z:z+n+1,x:x+n+1]
                grid=fine[::step,::step]
                a,c=grid[j,i],grid[j+1,i+1]
                b,d=grid[j,i+1],grid[j+1,i]
                dx,dz=np.where(u>=v,b-a,c-d),np.where(u>=v,c-b,d-a)
                residual=fine-(a+dx*u+dz*v)
                rise=dx*dx+dz*dz
                span=4*step*step
                # Full vertical deviation at local ridges and troughs.
                beyond=np.maximum(fine-np.maximum.reduce([a,b,c,d]),np.minimum.reduce([a,b,c,d])-fine)
                peak=float(abs(residual).max())
                error=max(float((abs(residual)*np.sqrt(span/(span+rise))).max()),
                          float(beyond.max()),.55*peak)
                if centre is not None:
                    # The centre lies on the A-C diagonal. Evaluate its own
                    # error instead of adding unrelated maxima on a page.
                    offsets=centre[z:z+n,x:x+n]
                    changed_centres=offsets!=0
                    if changed_centres.any():
                        mid=(residual[:-1,:-1]+residual[1:,1:])*.5+offsets
                        error=max(error,float(abs(mid[changed_centres]).max()))
                record('bed_lod',origin[0]+2*x,origin[1]+2*z,width,
                       math.ceil(error*100)/100,math.floor(fine.min())-1,math.ceil(fine.max())+1)


def bake(target,folder,design,bed,ids,safe,sediment=0,cache=None,levels=None):
    recipe=inputs(folder)[0]
    cfg=json.loads(recipe.read_text(encoding='utf8'))
    validate(cfg,design)
    if 'refinement' in cfg:
        import relief as region_tools
        region_tools.validate(cfg,design)
        if (folder/'habitats.json').exists():
            raise ValueError('Refinement requires plain ground')
    step=design['step']
    centre=np.array(cfg['centre_km'])*1000
    radius=cfg['radius_m']
    start=np.floor((centre-radius-4)/256).astype(int)*256
    stop=np.ceil((centre+radius+4)/256).astype(int)*256
    z,x=np.mgrid[start[1]:stop[1]:2,start[0]:stop[0]:2].astype('f')
    sample=(z/step,x/step)
    def field(source):
        return nd.map_coordinates(source,sample,order=1,mode='nearest',output=np.float32)
    h=field(bed)
    weight=smooth((radius-np.hypot(x-centre[0],z-centre[1]))/cfg['fade_m'])
    weight*=field(safe)
    weight*=h>cfg['cut_m']+1
    paint=np.zeros_like(bed)
    for item in layers.read(folder,design,{'resistance'}):
        area,brush=layers.stroke(item,bed.shape,step)
        paint[area]+=brush*item['value']
    hardness=np.array([p['hardness'] for p in design['geology']['rocks'].values()],dtype='f')
    profile=None
    if 'outcrops' in cfg and (folder/'cliff.json').exists():
        settings=json.loads((folder/'cliff.json').read_text())
        if settings['version']==2:
            import cliff
            cliff.validate_profile(settings)
            auto=settings.get('automatic',{})
            if not isinstance(auto,dict) or type(auto.get('connected',False))!=bool:
                raise ValueError('Expected automatic settings and boolean connected')
            if auto.get('connected') and ('refinement' not in cfg or set(auto)!={'sustain_m','connected','rows'}):
                raise ValueError('Connected cliffs require refinement, sustain_m and rows')
            if 'automatic' in settings and not cfg.get('regional_bed'):
                raise ValueError('Automatic faces require regional_bed')
            profile=settings
    delta,loose,active=carve(cfg,x,z,h,hardness[nd.map_coordinates(ids,sample,order=0)],field(paint),weight,profile)
    columns=json.loads((folder/'ground.json').read_text(encoding='utf8'))['columns']
    if any(cfg[k] not in columns for k in ['bed_column','debris_column']):
        raise ValueError('Unknown local material column')
    def record(*args):
        target.write((' '.join(map(str,args))+'\n').encode('ascii'))
    record('bed_material',cfg['texture'],cfg['repeat_m'],int(cfg['tint'],16),cfg['bed_column'],cfg['debris_column'])
    mesh=folder/cfg['boulder']['mesh'] if 'boulder' in cfg else None
    if 'photo' in cfg:
        from PIL import Image
        with Image.open(folder/cfg['photo']) as image:
            if max(image.size)>4096:
                raise ValueError('Supply a rock photo up to 4096 px')
            pixels=image.convert('RGB').resize((128,128),Image.Resampling.LANCZOS)
            if cfg.get('photo_relief',0):
                # Grayscale and two wrap-safe gradients share the same RGB
                # tap. These are shallow material cues, never collision data.
                mono=np.asarray(pixels.convert('L'),dtype='f')
                grain=mono-nd.gaussian_filter(mono,3,mode='wrap')
                relief=cfg['photo_relief']
                dx,dz=[(np.roll(mono,1,k)-np.roll(mono,-1,k))*relief for k in (1,0)]
                packed=np.stack((mono+.7*grain,128+dx,128+dz),axis=-1)
                record('bed_relief',np.clip(np.rint(packed),0,255).astype('uint8').tobytes().hex())
            else:
                record('bed_pixels',pixels.tobytes().hex())
    if 'stone' in cfg:
        s=cfg['stone']
        record('bed_optics',s['depth_m'],s['height_blend'],s['broad_repeat_m'],*s['ranges_m'])
    if 'scan' in cfg:
        s=cfg['scan']
        record('bed_scan',s['side'],s['normal_gain'],s['near_m'],s['fade_m'],s['end_m'],
               *s['samples'],s['snow_edge'],s['snow_feather'])
        # Bound loading scratch space independently of texture resolution.
        chain=pack_scan(folder,s)
        for pos in range(0,len(chain),32768):
            target.write(chain[pos:pos+32768].hex().encode('ascii')+b'\n')
    wall=None
    if (folder/"cliff.json").exists():
        if (folder/"habitats.json").exists():
            raise ValueError("Cliffs require bare rock terrain")
        import cliff
        wall=cliff.bake(folder/"cliff.json",record,x,z,h,delta,weight)
    cm=np.rint(delta*100).astype('int32')
    # Concave ground receives less sky. Bake low-frequency shading once,
    # without baking any sun direction or time of day into the map.
    surface=h+delta
    crease=np.maximum(0,nd.gaussian_filter(surface,3)-surface)
    shade=weight*cfg['shade']*crease/(crease+2)
    if 'fractures' in cfg:
        # Track fracture lips in the exposure mask, independent of sunlight.
        fine=np.maximum(0,nd.gaussian_filter(delta,.85)-delta)
        shade=np.minimum(.8,shade+weight*cfg['shade']*fine/(fine+.65))
    if wall is not None:
        # Avoid treating the entire foot of a vertical face as a deep crack.
        lip=np.zeros_like(shade)
        lip[wall]=1
        shade*=.45+.55*smooth(nd.distance_transform_edt(1-lip)/4)
    grade=np.hypot(*np.gradient(surface,2))
    exposure=weight*smooth((grade-.26)/.7+.32*active)
    debris=np.clip(loose*.33,0,1)*weight
    if 'outcrops' in cfg:
        r=cfg['outcrops']
        # Sheltered gullies collect till. Exposed spurs lose it. A filtered
        # grade avoids classifying every sample on a steep slope as solid rock.
        convex=(surface-nd.gaussian_filter(surface,r['shelter_m']/2))/r['shelter_m']
        cover=smooth(loose/r['soil_m']-.8*convex)
        low,high=r['grade']
        score=(grade-low)/(high-low)+.73*(active-.5)+1.6*convex-.58*cover
        connected=nd.gaussian_filter(score,r['connection_m']/2)
        exposure=weight*smooth(.42*score+.58*connected)
        debris=weight*cover*(1-exposure)*smooth(grade/.55)
        if wall is not None:
            # The physical cut itself always resolves to bedrock.
            exposure[wall]=1
            debris[wall]=0
    snow=None
    if 'retention' in cfg:
        r=cfg['retention']
        record('bed_winter',*r['rise_m'],r['lift'])
        dz,dx=np.gradient(nd.gaussian_filter(surface,.7),2)
        def aspect(key):
            theta=math.radians(r[key])
            return (dx*math.sin(theta)+dz*math.cos(theta))/np.sqrt(1+dx*dx+dz*dz)
        # Long-term exposure modulates the live regional reservoir. It
        # stores no seasonal state, so the same bytes work throughout thaw.
        low,high=r['grade']
        lee=1-r['drift']*aspect('prevailing_deg')
        sun=1-r['sun_loss']*np.maximum(0,-aspect('solar_deg'))
        hollow=1-r['hollow']*np.tanh(4*convex)
        hold=lee*sun*hollow*(1-smooth((grade-low)/(high-low)))
        if 'shelter' in r:
            import mountains
            mountains.shelter(hold,surface,grade,exposure,r,r,2,step)
        snow=np.rint(45*np.clip(1+weight*(hold-1),0,1.95)).astype('uint8')+33
    if cfg.get('regional_bed'):
        import mountains
        regional=mountains.cover(cfg,bed,sediment,
                                 np.clip(hardness[ids]+paint,0,1),safe,step)
        record('bed_region',len(bed))
        for row in regional:
            target.write(row.tobytes()+b'\n')
        # Match the coarse field at the boundary of the detailed study.
        for k,channel in enumerate((exposure,debris,shade)):
            channel+=(1-weight)*(field(regional[:,:,k])-33)/89
        snow=np.clip(snow.astype('f')+(1-weight)*(field(regional[:,:,3])-78),33,121).round().astype('uint8')
    fine_pages={}
    if 'refinement' in cfg:
        fine_pages=region_tools.bake(target,cache,cfg,bed,np.clip(hardness[ids]+paint,0,1),
                               sediment,safe,regional,start,stop)
    if profile and 'automatic' in profile:
        import mountains
        if profile['automatic'].get('connected'):
            mountains.connected(target,profile,bed,safe,start,stop,fine_pages,cfg['refinement']['quantum_m'])
        else:
            mountains.walls(record,profile,bed,safe,step,start,stop)
    # Two base-90 digits for signed centimetres and three normalised masks.
    detail=None
    centre=None
    if 'fractures' in cfg:
        f=cfg['fractures']
        # Store the signed relief of exceptional 1 m cell centres only.
        # Edge midpoints remain on the parent edges, even across tile seams.
        dz,dx=np.gradient(surface,2)
        bend=nd.laplace(delta)
        stress=abs(bend)*exposure
        live=stress[stress>0]
        level=np.quantile(live,1-f['fine_fraction']) if live.size else np.inf
        centre=np.where(stress>level,np.clip(-.19*bend,-1,1)*f['fine_m'],0)
        centre=np.rint(centre*100)*.01
        centre[weight<.5]=0
        if wall is not None:
            # Only the replacement strip loses its centre refinement.
            centre[wall]=0
        if (folder/'habitats.json').is_file():
            # These maps already have finer live traffic tessellation.
            centre.fill(0)
        # Octahedral upper hemisphere. Reserve zero slope for flat rock.
        scale=44/(1+abs(dx)+abs(dz))
        detail=np.rint(np.stack((centre*100,-dx*scale,-dz*scale),axis=-1)).astype('i')+77
        detail=detail.astype('uint8')
        print('Fine centres',np.count_nonzero(centre))
    packed=np.stack(((cm+4000)//90,(cm+4000)%90,np.rint(exposure*89),
                     np.rint(debris*89),np.rint(shade*89)),axis=-1).astype('uint8')+33
    for j in range(0,len(z),128):
        for i in range(0,z.shape[1],128):
            tile=packed[j:j+128,i:i+128]
            if (tile[:,:,2:]>33).any() or cm[j:j+128,i:i+128].any():
                target.write(f'bed_tile {start[0]+2*i} {start[1]+2*j} '.encode()+tile.tobytes()+b'\n')
                if snow is not None:
                    target.write(f'bed_hold {start[0]+2*i} {start[1]+2*j} '.encode()+
                                 snow[j:j+128,i:i+128].tobytes()+b'\n')
                if detail is not None:
                    target.write(f'bed_detail {start[0]+2*i} {start[1]+2*j} '.encode()+
                                 detail[j:j+128,i:i+128].tobytes()+b'\n')
    print('Local bed pixels',np.count_nonzero(cm),'peak cut m',-cm.min()/100,'loose m',loose.max())
    # Supply the shared south and east boundary to every parent page.
    edges=nd.map_coordinates(bed,np.mgrid[start[1]:stop[1]+2:2,start[0]:stop[0]+2:2]/step,
                             order=1,mode='nearest',output=np.float32)
    def store(tag,x,z,w,error,low,high):
        if levels is None:
            record(tag,x,z,w,error,low,high)
        else:
            levels[x,z,w]=error,low,high
    page_errors(store,start,edges+np.pad(cm*.01,((0,1),(0,1))),cm!=0,centre)
    if fine_pages:
        import terrain_error
        terrain_error.write(record,bed,fine_pages,cfg['refinement']['quantum_m'],start,stop,cm*.01)
    return cfg,mesh,weight,loose,active,x,z,h+cm*.01
