"""Bake sparse physical relief for the public World 2 compiler.
Use the same strata, fractures and downslope transport as author brushes.
Process neighbouring pages with a halo and keep only the interior.
"""
import hashlib
import json
import math
import struct
from pathlib import Path
import numpy as np
from scipy import ndimage as nd
import strata


def validate(cfg,design):
    r=cfg['refinement']
    if not (cfg.get('regional_bed') and design['step']==16 and design['half_extent']<=16384
            and 0<r['grade'][0]<r['grade'][1]<=6 and .01<=r['quantum_m']<=.25
            and 0<r['cut_m']<=120*r['quantum_m']
            and all(type(r[k])==int and 1<=r[k]<=12 for k in ('passes','transport'))
            and 0<=r['shelter']<=1 and 0<=r['snow_breakup']<=1):
        raise ValueError('Invalid seasonal refinement spacing, grades, cut or transport')


def select(bed,safe,cfg,start,stop):
    # Score 32 m pages from all nine shared survey vertices, including
    # both axes so a diagonal escarpment survives the eligibility pass.
    dz,dx=np.gradient(bed,16)
    g=np.hypot(dx,dz)
    strength=nd.maximum_filter(g,3)[1::2,1::2]
    allowed=nd.minimum_filter(safe,3)[1::2,1::2]
    lo,hi=cfg['refinement']['grade']
    levels=np.where(allowed&(strength>=lo),np.where(strength>=hi,2,4),0).astype('u1')
    levels[start[1]//32:stop[1]//32,start[0]//32:stop[0]//32]=0
    return levels


def solve(cfg,fields,rows,cols,spacing):
    bed,hard,loose,safe,climate=fields
    r=cfg['refinement']
    halo=r['transport']+4
    n=32//spacing
    width=n+2*halo
    # Stack disjoint windows vertically. The halo exceeds transport reach
    # plus the material filters. All noise uses absolute survey coordinates.
    z,x=np.mgrid[-halo:n+halo,-halo:n+halo].astype('f')*spacing
    z=(z+rows[:,None,None].astype('f')*32).reshape(-1,width)
    x=(x+cols[:,None,None].astype('f')*32).reshape(-1,width)
    uv=(z/16,x/16)
    def sample(a):
        return nd.map_coordinates(a,uv,order=1,mode='nearest',output=np.float32)
    h=sample(bed)
    g=np.hypot(*np.gradient(h,spacing))
    lo,hi=r['grade']
    weight=strata.smooth((g-lo)/(hi-lo))*sample(safe)
    # Gentle deposits mask hard strata. Retain the surveyed macro slope.
    weight*=1-.64*strata.smooth(sample(loose)/cfg['outcrops']['soil_m'])
    local=dict(cfg,steps=r['passes'],transport_steps=r['transport'],cut_m=r['cut_m'],
               sample_m=spacing)
    delta,silt,rock=strata.carve(local,x,z,h,sample(hard),0,weight)
    delta*=weight
    # Fade out relief at the limit of a page's physical resolution.
    q=r['quantum_m']
    cut=np.clip(np.rint(delta/q),-127,127)
    surface=h+cut*q
    dz,dx=np.gradient(surface,spacing)
    norm=110/(1+abs(dx)+abs(dz))
    # Fill lee pockets and leave projecting, steep fracture lips bare.
    cover=sample(climate)
    gradient=np.hypot(dx,dz)
    snow=cfg['retention']
    angle=math.radians(snow['prevailing_deg'])
    wind=(dx*math.sin(angle)+dz*math.cos(angle))/np.sqrt(1+gradient**2)
    lee=nd.gaussian_filter(surface,.85)-surface
    held=(1-snow['drift']*wind+r['shelter']*np.tanh(lee))
    held*=1-strata.smooth((gradient-snow['grade'][0])/(snow['grade'][1]-snow['grade'][0]))
    held*=1-r['snow_breakup']*strata.smooth(rock)*np.maximum(0,1-silt)
    retention=np.clip(cover+weight*(held*90-cover),0,175)
    packed=[cut+128,retention,-dx*norm+128,-dz*norm+128]
    if spacing==2:
        f=cfg['fractures']
        bend=nd.laplace(delta)
        # Spend a bounded fraction of each page on its strongest lips.
        # A flat page should receive no artificial subdivisions.
        strength=(abs(bend)*weight).reshape(-1,width,width)
        interior=strength[:,halo:-halo,halo:-halo]
        budget=round(f['fine_fraction']*n*n)
        threshold=np.full((len(rows),1,1),np.inf)
        if budget:
            threshold=np.partition(interior.reshape(len(rows),-1),-budget,axis=1)[:,-budget,None,None]
        keep=((strength>=threshold)&(strength>q)).reshape(-1,width)
        packed.append(128+np.where(keep,np.clip(-bend*.19,-1,1)*f['fine_m']*100,0))
    data=np.stack(packed,axis=-1).round().clip(0,255).astype('u1')
    return data.reshape(-1,width,width,len(packed))[:,halo:-halo,halo:-halo].copy()


def bake(target,cache,cfg,bed,hard,loose,safe,regional,start,stop):
    levels=select(bed,safe,cfg,start,stop)
    r=cfg['refinement']
    climate=(regional[:,:,3].astype('f')-33)*2
    fields=bed,hard,np.broadcast_to(loose,bed.shape),safe.astype('f'),climate
    cache.mkdir(parents=True,exist_ok=True)
    # Shading or scan edits do not invalidate physical erosion work.
    settings={k:v for k,v in cfg.items() if k not in ('scan','photo','photo_relief','stone','texture','tint','repeat_m')}
    base=hashlib.sha256(json.dumps(settings,sort_keys=True).encode())
    for source in (__file__,strata.__file__):
        base.update(Path(source).read_bytes())
    # 2 km cache entries, independently keyed by the overlapping inputs.
    total=int(np.count_nonzero(levels))
    size=int(np.count_nonzero(levels==2))*1280+int(np.count_nonzero(levels==4))*256
    if not total:
        return {}
    if size>256*1024**2:
        raise ValueError('Relief exceeds the page budget. Raise the refinement grades.')
    target.write(f"bed_pages {total} {size} {r['quantum_m']}\n".encode())
    fine={}
    rebuilt=0
    for j in range(0,len(levels),64):
        for i in range(0,len(levels),64):
            tile=levels[j:j+64,i:i+64]
            if not tile.any():
                continue
            digest=base.copy()
            digest.update(struct.pack('<II',i,j))
            digest.update(tile.tobytes())
            for a in fields:
                digest.update(a[max(0,j*2-6):j*2+135,max(0,i*2-6):i*2+135].tobytes())
            path=cache/f'{i}-{j}.bin'
            payload=path.read_bytes() if path.exists() else b''
            key=digest.digest()
            expected=32+int((tile==2).sum())*1284+int((tile==4).sum())*260
            if len(payload)!=expected or payload[:32]!=key:
                payload=bytearray(key)
                for pitch in (4,2):
                    y,x=np.nonzero(tile==pitch)
                    for a in range(0,len(y),256):
                        rows,cols=y[a:a+256]+j,x[a:a+256]+i
                        data=solve(cfg,fields,rows,cols,pitch)
                        for z,u,block in zip(rows,cols,data):
                            payload.extend(struct.pack('<HH',u,z+(32768 if pitch==2 else 0)))
                            payload.extend(block.tobytes())
                path.with_suffix('.tmp').write_bytes(payload)
                path.with_suffix('.tmp').replace(path)
                rebuilt+=1
            target.write(payload[32:])
            pos=32
            while pos<len(payload):
                u,z=struct.unpack_from('<HH',payload,pos)
                n,c=(16,5) if z&32768 else (8,4)
                fine[(u,z&32767)]=np.frombuffer(payload,dtype='u1',count=n*n*c,offset=pos+4).reshape(n,n,c)[:,:,0].copy()
                pos+=4+n*n*c
    target.write(b'\n')
    print('Relief pages, fine pages, bytes, rebuilt regions',total,int((levels==2).sum()),size,rebuilt,flush=True)
    return fine
