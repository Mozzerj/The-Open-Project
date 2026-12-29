"""Compile geological outcrops into shared World 2 convex instances.
Map builders and mods use the same recipe. SciPy labels connected faces and
screens debris against the final bed. No placement decisions run in the game.
"""
import json
import math
import random
import numpy as np
from scipy import ndimage as nd
import layers


def recipe(folder,design):
    cfg = json.loads((folder/'formations.json').read_text(encoding='utf8'))
    if cfg['version']!=1 or type(cfg['seed'])!=int or cfg['seed']<0:
        raise ValueError('Expected formations version 1 and an integer seed')
    if 'geology' not in design or cfg['profiles'].keys()!=design['geology']['rocks'].keys():
        raise ValueError('Define one formation profile for each geological rock')
    for key,lo,hi in [('min_slope_deg',0,89),('max_loose_m',0,100),('min_area_m2',0,1e10),
                      ('spacing_m',design['step'],4096),('patch_m',design['step'],4096),
                      ('coverage',0,1),('dip_deg',0,35),('jitter',0,.45),('scree_m',0,512),
                      ('scree_density',0,1),('overhang_chance',0,1),('projection_m',0,4),('recess_m',0,4),
                      ('strike_weight',0,1),('detail_ratio',0,1),('visibility_ratio',0,1),
                      ('shadow_m',0,1000)]:
        if not lo<=cfg[key]<=hi:
            raise ValueError(f'Check formation setting {key}')
    if not 1<=len(cfg['profiles'])<=15 or cfg['visibility_ratio']>cfg['detail_ratio']:
        raise ValueError('Check profile count (1–15) and projected size thresholds')
    for profile in cfg['profiles'].values():
        if (not 2<=profile['width_m']<=34 or not 1<=profile['depth_m']<=15 or
                not 2<=profile['height_m']<=25 or type(profile['layers'])!=int or
                not 1<=profile['layers']<=4):
            raise ValueError('Invalid cliff dimensions or layer count')
    validate_shapes([*cfg['profiles'].values()],cfg['boulder'])
    return cfg


def validate_shapes(profiles,boulder):
    lo,hi=boulder['size_m']
    if not .25<=lo<=hi<=8:
        raise ValueError('Invalid boulder diameter')
    for profile in profiles+[boulder]:
        ring = np.asarray(profile['ring'],float)
        if (ring.ndim!=2 or ring.shape[1]!=2 or not 4<=len(ring)<=12 or
                not np.isfinite(ring).all() or abs(ring).max()>1 or
                not .2<=profile['taper']<=1 or not .1<=profile['scale_m']<=100 or
                type(profile['texture'])!=int or profile['texture'] not in range(8) or len(profile['tint'])!=6 or
                not 0<=int(profile['tint'],16)<=0xffffff):
            raise ValueError('Invalid convex rock footprint or material')
        for i,(a,b) in enumerate(zip(ring,np.roll(ring,-1,axis=0))):
            dx,dz=b-a
            q=np.delete(ring,[i,(i+1)%len(ring)],axis=0)-a
            if (dx*q[:,1]-dz*q[:,0]).min()<=.001 or a[0]*b[1]-a[1]*b[0]<=.001:
                raise ValueError('Rock footprint must be strictly convex around zero in positive X/Z order')


def faces(bed,loose,step,cfg):
    dz,dx=np.gradient(bed,step)
    grade=np.hypot(dx,dz)
    exposed=(grade>=math.tan(math.radians(cfg['min_slope_deg']))) & (loose<=cfg['max_loose_m'])
    labels,_=nd.label(exposed,np.ones((3,3)))
    keep=np.bincount(labels.ravel())*step**2>=cfg['min_area_m2']
    keep[0]=False
    return keep[labels],dx,dz


def anchors(mask,score,stride):
    # One dominant face per spacing cell. Avoid sorting millions of samples.
    z,x=np.nonzero(mask)
    slots=(z//stride)*(1+mask.shape[1]//stride)+x//stride
    order=np.lexsort((-score[z,x],slots))
    for k in order[np.unique(slots[order],return_index=True)[1]]:
        yield int(z[k]),int(x[k])


def write(target,folder,survey,design,bed,water,roads,levels=None):
    cfg=recipe(folder,design) if (folder/'formations.json').exists() else None
    step,half=design['step'],design['half_extent']
    loose=np.load(survey/'Loose.npy',mmap_mode='r') if (folder/'erosion.json').exists() else 0
    ids=np.load(survey/'Rock.npy',mmap_mode='r')
    if cfg:
        rocks=design['geology']['rocks']
        profiles=[cfg['profiles'][name] for name in rocks]
        exposed,dx,dz=faces(bed,loose,step,cfg)
        # Coherent belts of exposed stone leave intact slopes between walls.
        stride=max(1,round(cfg['patch_m']/step))
        n=math.ceil(len(bed)/stride)+1
        noise=np.random.default_rng(cfg['seed']).random((n,n),dtype=np.float32)
        patch=nd.zoom(noise,stride,order=1)[:len(bed),:len(bed)]
        exposed &= patch<cfg['coverage']
    blocked=water>-200
    for x,z,radius in roads:
        j,i=round((z+half)/step),round((x+half)/step)
        r=math.ceil((radius+22)/step)
        blocked[max(0,j-r):j+r+1,max(0,i-r):i+r+1]=True
    for item in layers.read(folder,design,{'protect','cliff','no_cliff'}):
        area,brush=layers.stroke(item,bed.shape,step)
        if item['kind']=='cliff':
            if not cfg:
                raise ValueError('A block brush requires formations.json')
            exposed[area][brush>0]=True
        else:
            blocked[area][brush>0]=True
    margin=math.ceil(24/step+(cfg['jitter'] if cfg else 0))
    safe=~nd.maximum_filter(blocked,size=2*margin+1)
    safe[:margin,:]=safe[-margin:,:]=safe[:,:margin]=safe[:,-margin:]=False
    local=None
    if (folder/'strata.json').exists():
        import strata
        local=strata.bake(target,folder,design,bed,ids,safe,loose,survey.parent/"relief",levels)
        settings,mesh,weight,loose,activity,u,v,final=local
        if bool(cfg)!=bool(mesh):
            raise ValueError('Specify formations and a boulder together or omit both')
        if not cfg:
            return
        validate_shapes([],settings['boulder'])
        if len(profiles)>14:
            raise ValueError('Reserve a profile for the local boulders')
        cx,cz=settings['centre_km']
        rows,cols=np.ogrid[:len(bed),:len(bed)]
        outside=(rows*step-cz*1000)**2+(cols*step-cx*1000)**2>(settings['radius_m']+24+step*cfg['jitter'])**2
        # Keep the original scree field outside the study, including its
        # distance transform. Only discard anchors inside the new bed.
    exposed &= safe
    # Stable per-cell random streams isolate edits from remote formations.
    def rng(z,x):
        return random.Random((cfg['seed']<<32) ^ (z<<16) ^ x)
    def record(*args):
        target.write((' '.join(map(str,args))+'\n').encode('ascii'))
    record('rock_lod',cfg['detail_ratio'],cfg['visibility_ratio'],cfg['shadow_m'])
    for profile in profiles+[cfg['boulder']]+([settings['boulder']] if local else []):
        record('rock_shape',int(profile['tint'],16),profile['texture'],profile['scale_m'],
               profile['taper'],len(profile['ring']),*(a for p in profile['ring'] for a in p))
    if local:
        strata.skin(mesh,record)
    count=0
    def anchor(z,x,r):
        a=x+r.uniform(-1,1)*cfg['jitter']
        b=z+r.uniform(-1,1)*cfg['jitter']
        i,j=int(a),int(b)
        u,v=a-i,b-j
        h=(1-v)*((1-u)*bed[j,i]+u*bed[j,i+1])+v*((1-u)*bed[j+1,i]+u*bed[j+1,i+1])
        return round(a*step-half,3),round(b*step-half,3),float(h)

    def place(index,x,z,bottom,w,h,d,yaw,lean,tilt):
        nonlocal count
        count+=1
        if count>250000:
            raise ValueError('Too many formation instances. Increase spacing or reduce coverage')
        record('rock_block',index,x,z,round(float(bottom),3),
               round(w,3),round(h,3),round(d,3),round(yaw,5),round(lean,3),round(tilt,3))
    grade=np.hypot(dx,dz)
    stride=max(1,round(cfg['spacing_m']/step))
    for z,x in anchors(exposed,grade,stride):
        if local and not outside[z,x]:
            continue
        i=int(ids[z,x])
        p=profiles[i]
        r=rng(z,x)
        # Local +Z projects downhill. Strike is an axis, so choose its closest sign.
        yaw=math.atan2(dx[z,x],-dz[z,x])
        strike=math.radians(list(rocks.values())[i]['strike_deg'])
        yaw+=math.remainder(strike-yaw,math.pi)*cfg['strike_weight']
        a,b,level=anchor(z,x,r)
        height=p['height_m']*r.uniform(.70,1.11)
        depth=p['depth_m']*r.uniform(.72,1)
        bottom=level-r.uniform(.56,.88)*height
        tilt=math.tan(math.radians(cfg['dip_deg']))*r.uniform(-1,1)*p['width_m']*.5
        for layer in range(p['layers']):
            lean=cfg['projection_m']*r.uniform(.55,1) if r.random()<cfg['overhang_chance'] else -cfg['recess_m']*r.random()
            rise=height/p['layers']
            place(i,a,b,bottom+rise*layer,p['width_m']*r.uniform(.58,1),rise*1.14,
                  depth*r.uniform(.66,1),yaw+r.uniform(-.23,.23),lean,tilt)
    cliffs=count
    if cfg['scree_density'] and exposed.any():
        nearby=nd.distance_transform_edt(~exposed)*step<=cfg['scree_m']
        debris=safe & nearby & ~exposed & (grade<.85)
        for z,x in anchors(debris,grade,max(1,stride//2)):
            if local and not outside[z,x]:
                continue
            r=rng(z,x)
            if r.random()>cfg['scree_density']:
                continue
            size=r.uniform(*cfg['boulder']['size_m'])
            a,b,level=anchor(z,x,r)
            place(len(profiles),a,b,level-.31*size,size,.86*size,.8*size,r.random()*math.tau,0,
                  size*r.uniform(-.28,.28))
    if local:
        stone=settings['boulder']
        slope=np.hypot(*np.gradient(final,2))
        start=count
        f=settings.get('fractures')
        if f:
            # Root occasional scanned outcrops into steep lips. The matching
            # convex envelope projects downhill and stays anchored at its foot.
            dz,dx=np.gradient(final,2)
            ledge=(weight>.6)&(slope>1.12)&(loose<.22)&(activity>.3)
            for j,i in anchors(ledge,slope,max(4,round(stone['spacing_m']))):
                r=rng(int(v[j,i]),int(u[j,i]))
                if r.random()>=f['outcrop_density']:
                    continue
                size=r.uniform(*stone['size_m'])
                yaw=math.atan2(dx[j,i],-dz[j,i])
                place(len(profiles)+1,int(u[j,i])-half,int(v[j,i])-half,final[j,i]-.65*size,
                      min(30,2.45*size),1.25*size,min(14,size),yaw,min(3,.32*size),r.uniform(-.3,.3)*size)
            print('Local outcrops',count-start)
        suitable=(weight>.5)&(slope<1.05)&((loose>.12)|(activity>.32))
        start=count
        for j,i in anchors(suitable,loose+.1*activity,round(stone['spacing_m']/2)):
            r=rng(int(v[j,i]/2),int(u[j,i]/2))
            if r.random()>=stone['density']:
                continue
            size=r.uniform(*stone['size_m'])
            if f:
                size=max(stone['size_m'][0],size*(.6+.4*min(1,activity[j,i]+slope[j,i])))
            place(len(profiles)+1,int(u[j,i])-half,int(v[j,i])-half,final[j,i]-.36*size,
                  size,.72*size,.84*size,r.random()*math.tau,0,0)
        print('Local stones',count-start)
    print('Rock layers',cliffs,'boulders',count-cliffs)
