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
    mesh=cfg['boulder']['mesh']
    if not mesh.endswith('.json') or Path(mesh).name!=mesh or '\\' in mesh or ':' in mesh:
        raise ValueError('Supply a local stone mesh filename')
    result=[name,folder/mesh,Path(__file__)]
    if 'photo' in cfg:
        photo=cfg['photo']
        if not photo.endswith(('.jpg','.png')) or Path(photo).name!=photo or '\\' in photo or ':' in photo:
            raise ValueError('Supply a local rock photo filename')
        result.append(folder/photo)
    return result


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


def carve(cfg,x,z,h,rock,paint,weight):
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
    dz,dx=np.gradient(h,2)
    grade=np.hypot(dx,dz)
    ice=math.radians(cfg['ice_bearing_deg'])
    lee=np.clip((dz*math.cos(ice)-dx*math.sin(ice))/(grade+.01),-1,1)
    active=smooth((grade-math.tan(math.radians(cfg['slope_deg'])))/.48)*weight
    weather=.76+.12*np.sin(.05*u+.013*v)+.09*np.sin(.16*v+.04*u)+.03*np.cos(.42*u-.31*v)
    rate=active*weather*(.80+.18*lee)*cfg['cut_m']/cfg['steps']
    cut=np.zeros_like(h)
    for _ in range(cfg['steps']):
        depth=((h-cut)*math.cos(dip)+phase)/cfg['period_m']%1
        strength=np.zeros_like(h)
        for end,hard in reversed(cfg['bands']):
            strength[depth<end]=hard
        strength=np.clip(.82*strength+.18*rock+paint,0,1)*(1-joints)
        cut+=rate*(1-strength)
    # Move fragments down the steepest cardinal gradient. Simultaneous
    # transfers avoid directional bias from processing the grid in row order.
    base=h-cut
    loose=cut*cfg['debris_fraction']
    limit=2*math.tan(math.radians(cfg['talus_deg']))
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


def bake(target,folder,design,bed,ids,safe):
    recipe,mesh,_,*photo=inputs(folder)
    cfg=json.loads(recipe.read_text(encoding='utf8'))
    validate(cfg,design)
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
    weight*=smooth((h-1)/max(1,cfg['cut_m']))*(h>cfg['cut_m']+1)
    paint=np.zeros_like(bed)
    for item in layers.read(folder,design,{'resistance'}):
        area,brush=layers.stroke(item,bed.shape,step)
        paint[area]+=brush*item['value']
    hardness=np.array([p['hardness'] for p in design['geology']['rocks'].values()],dtype='f')
    delta,loose,active=carve(cfg,x,z,h,hardness[nd.map_coordinates(ids,sample,order=0)],field(paint),weight)
    columns=json.loads((folder/'ground.json').read_text(encoding='utf8'))['columns']
    if any(cfg[k] not in columns for k in ['bed_column','debris_column']):
        raise ValueError('Unknown local material column')
    def record(*args):
        target.write((' '.join(map(str,args))+'\n').encode('ascii'))
    record('bed_material',cfg['texture'],cfg['repeat_m'],int(cfg['tint'],16),cfg['bed_column'],cfg['debris_column'])
    if photo:
        from PIL import Image
        with Image.open(photo[0]) as image:
            if max(image.size)>4096:
                raise ValueError('Supply a rock photo up to 4096 px')
            pixels=image.convert('RGB').resize((128,128),Image.Resampling.LANCZOS)
            record('bed_pixels',pixels.tobytes().hex())
    cm=np.rint(delta*100).astype('int32')
    # Concave ground receives less sky. Bake low-frequency shading once,
    # without baking any sun direction or time of day into the map.
    surface=h+delta
    crease=np.maximum(0,nd.gaussian_filter(surface,3)-surface)
    shade=weight*cfg['shade']*crease/(crease+2)
    grade=np.hypot(*np.gradient(surface,2))
    exposure=weight*smooth((grade-.26)/.7+.32*active)
    debris=np.clip(loose*.33,0,1)*weight
    # Two base-90 digits for signed centimetres and three normalised masks.
    packed=np.stack(((cm+4000)//90,(cm+4000)%90,np.rint(exposure*89),
                     np.rint(debris*89),np.rint(shade*89)),axis=-1).astype('uint8')+33
    for j in range(0,len(z),128):
        for i in range(0,z.shape[1],128):
            tile=packed[j:j+128,i:i+128]
            if (tile[:,:,2:]>33).any() or cm[j:j+128,i:i+128].any():
                target.write(f'bed_tile {start[0]+2*i} {start[1]+2*j} '.encode()+tile.tobytes()+b'\n')
    print('Local bed pixels',np.count_nonzero(cm),'peak cut m',-cm.min()/100,'loose m',loose.max())
    return cfg,mesh,weight,loose,active,x,z,h+cm*.01
