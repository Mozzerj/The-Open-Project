"""World 2 terrain compiler extension for regional exposed rock.
Reuse the final erosion survey for cover and choose fracture charts only
where the actual bed sustains steep grades. No runtime placement or RNG.
"""
import math
import numpy as np
from scipy import ndimage as nd
import cliff


def shelter(hold,bed,grade,rock,snow,settings,pitch,step):
    """Wind shadow and rock shedding adjust storage capacity, never snow depth.
    Use identical world distances on the survey and its finer local relief.
    """
    theta=math.radians(snow['prevailing_deg'])
    horizon=np.zeros_like(bed)
    for length in (2,5,12,24):
        d=length*step/pitch
        upwind=nd.shift(bed,(math.cos(theta)*d,math.sin(theta)*d),order=1,mode='nearest')
        np.maximum(horizon,(upwind-bed)/(length*step),out=horizon)
    hold*=1+settings['shelter']*np.tanh(horizon)
    hold*=1-settings['snow_breakup']*rock*cliff.smooth(grade)


def cover(cfg,bed,loose,hard,safe,step):
    """Four bytes per survey node. The local bed replaces these near edit layers."""
    r=cfg['outcrops']
    dz,dx=np.gradient(bed,step)
    grade=np.hypot(dx,dz)
    width=max(step,r['shelter_m'])
    convex=(bed-nd.gaussian_filter(bed,width/step))/width
    buried=cliff.smooth(loose/r['soil_m']-.8*convex)
    low,high=r['grade']
    score=(grade-low)/(high-low)+.73*(hard-.5)+1.6*convex-.58*buried
    rock=cliff.smooth(.42*score+.58*nd.gaussian_filter(score,r['connection_m']/step))*safe
    debris=buried*(1-rock)*cliff.smooth(grade/.55)*safe
    shade=cfg['shade']*np.clip(-convex,0,1)*safe
    snow=cfg['retention']
    def aspect(key):
        angle=math.radians(snow[key])
        return (dx*math.sin(angle)+dz*math.cos(angle))/np.sqrt(1+grade**2)
    low,high=snow['grade']
    hold=(1-snow['drift']*aspect('prevailing_deg'))*(1-snow['sun_loss']*np.maximum(0,-aspect('solar_deg')))
    hold*=(1-snow['hollow']*np.tanh(4*convex))*(1-cliff.smooth((grade-low)/(high-low)))
    if 'refinement' in cfg or 'shelter' in snow:
        shelter(hold,bed,grade,rock,snow,cfg.get('refinement',snow),step,step)
    channels=(rock*89,debris*89,shade*89,np.where(safe,45*np.clip(hold,0,1.95),45))
    return np.stack([np.rint(c).astype('uint8')+33 for c in channels],axis=-1)


def walls(record,cfg,bed,safe,step,start,stop):
    """Rotate a page into uphill coordinates. Leave an uncut perimeter
    so adjacent faces can stream and change detail independently."""
    settings=cfg['automatic']
    threshold=math.tan(math.radians(cfg['minimum_slope_deg']))
    if not isinstance(settings,dict) or set(settings)!={'sustain_m'}:
        raise ValueError('Expected automatic with sustain_m')
    span=settings['sustain_m']
    run=cfg['run_m']
    if step!=16 or len(bed)%2!=1 or type(span)!=int or span%2 or not 4<=span<=28:
        raise ValueError('Automatic faces require a 16 m survey and even sustain_m in 4..28')
    # Bilinear gradients cannot exceed both bounding edge gradients.
    # Cull whole pages before sampling any 2 m stations.
    mask=np.zeros((len(bed)-1,len(bed)-1),bool)
    for axis in (0,1):
        steep=abs(np.diff(bed,axis=axis))>=threshold*step
        mask|=(steep[:len(mask),:len(mask)] | (steep[:,1:] if axis==0 else steep[1:,:]))
    selected=mask.reshape(len(mask)//2,2,-1,2).any(axis=(1,3))
    counts=[0]*4
    v,u=np.mgrid[0:33:2,0:33:2]/step
    for j,i in zip(*np.nonzero(selected)):
        x,z=int(i)*32,int(j)*32
        if not safe[j*2:j*2+3,i*2:i*2+3].all():
            continue
        if start[0]<=x<stop[0] and start[1]<=z<stop[1]:
            continue
        heights=nd.map_coordinates(bed,(v+j*2,u+i*2),order=1)
        best=None
        for turn in range(4):
            # Positive turns put uphill along +Z, -X and -Z respectively.
            rotated=np.rot90(heights,turn)
            for a in (2,30-run):
                strip=rotated[1:-1,a//2:(a+run)//2+1]
                grades=np.diff(strip,axis=1)*.5
                ids=np.flatnonzero(grades.min(axis=1)>=threshold)
                if ids.size<1+span//2:
                    continue
                for group in np.split(ids,np.flatnonzero(np.diff(ids)>1)+1):
                    length=2*(len(group)-1)
                    if length<span:
                        continue
                    score=length*grades[group].mean()
                    if best is None or score>best[0]:
                        best=score,turn,a,int(2+2*group[0]),length,strip[group][:,[0,-1]]
        if best is None:
            continue
        _,turn,a,b,length,edges=best
        # The chart origin is the minimum world corner, even on reversed slopes.
        ox,oz=((a,b),(32-b-length,a),(32-a-run,32-b-length),(b,32-a-run))[turn]
        local=dict(cfg,length_m=length,toe_m=[x+ox,z+oz],seed=cfg['seed']^(x<<12)^z)
        trace=run*.5+cfg['bend_m']*.38*np.sin(np.arange(len(edges))*.41+local['seed']%19)
        chart=cliff.chart(local,edges,trace)
        record('bed_face',turn,run,x+ox,z+oz,length,cfg['segments_per_cell'],cfg['rows'],
               *cfg['detail_m'],*chart.ravel())
        counts[turn]+=1
    print('Automatic faces (+X +Z -X -Z)',counts)


def connected(target,cfg,bed,safe,start,stop,fine,quantum):
    """Trace sustained scarps before splitting into independently owned pages.
    Each strip follows the strongest local break. Shared sides land exactly
    on the physical bank even if the next page has not streamed in yet.
    """
    settings=cfg['automatic']
    span=settings['sustain_m']
    run=cfg['run_m']
    rows=settings['rows']
    if (type(span)!=int or span<4 or span%2 or type(rows)!=int or
            not 16<=rows<=256 or rows%(4*run)):
        raise ValueError('Expected even sustain_m and rows divisible by four times run_m')
    threshold=math.tan(math.radians(cfg['minimum_slope_deg']))
    # Maximum grade in each bilinear cell bounds the grade anywhere inside.
    dz,dx=np.abs(np.diff(bed,axis=0)),np.abs(np.diff(bed,axis=1))
    mask=np.hypot(np.maximum(dx[1:],dx[:-1]),np.maximum(dz[:,1:],dz[:,:-1]))>=threshold*16
    candidates=mask.reshape(len(mask)//2,2,-1,2).any(axis=(1,3))
    grid=np.mgrid[0:17,0:17].astype('f')/8
    strips={}
    for j,i in zip(*np.nonzero(candidates)):
        i,j=int(i),int(j)
        x,z=i*32,j*32
        if (not safe[2*j:2*j+3,2*i:2*i+3].all() or
                (start[0]<=x<stop[0] and start[1]<=z<stop[1])):
            continue
        h=nd.map_coordinates(bed,grid+np.array([2*j,2*i])[:,None,None],order=1)
        grade=np.hypot(*np.gradient(h,2))
        actual=h.copy()
        for u,v in ((0,0),(1,0),(0,1),(1,1)):
            patch=fine.get((i+u,j+v))
            if patch is not None and len(patch)==16:
                area=actual[16*v:16*v+16,16*u:16*u+16]
                area+=quantum*(patch[:len(area),:area.shape[1]].astype('f')-128)
        best=None
        for turn in range(4):
            rot=np.rot90(h,turn)
            if np.max(rot[:,-1]-rot[:,0])<run: continue
            for a in (16-run//2,2,30-run):
                col=slice(a//2,(a+run)//2+1)
                bank=rot[:,col]
                physical=np.rot90(actual,turn)[:,col]
                rising=(bank[:,-1]-bank[:,0])>threshold*run*.62
                valid=(np.rot90(grade,turn)[:,col].mean(axis=1)>=threshold)&rising
                valid&=physical[:,-1]-physical[:,0]>2
                ids=np.flatnonzero(valid)
                if len(ids)<3: continue
                for group in np.split(ids,np.flatnonzero(np.diff(ids)>1)+1):
                    if len(group)<3: continue
                    a0,a1=int(group[0]),int(group[-1])
                    score=len(group)*(1+.04*(bank[group,-1]-bank[group,0]).mean()/run)
                    if a==16-run//2: score*=1.12
                    if best is None or score>best[0]:
                        best=score,turn,a,a0,a1,physical[group].copy()
        if best:
            _,turn,a,b,e,section=best
            along=(j,-i,-j,i)[turn]
            lane=(i,j,i,j)[turn]
            strips[turn,lane,a,along]=(x,z,b,e,section)
    counts=[0]*4
    lengths=[]
    seg=cfg['segments_per_cell']
    for turn,lane,a,along in sorted(strips):
        chain=[]
        while (turn,lane,a,along) in strips:
            block=strips.pop((turn,lane,a,along))
            chain.append(block)
            along+=1
            nxt=strips.get((turn,lane,a,along))
            if block[3]!=16 or not nxt or nxt[2]!=0: break
        length=sum(2*(e-b) for x,z,b,e,h in chain)
        if length<span: continue
        lengths.append(length)
        # Generate joint breaks and courses in one coordinate system. The
        # page cuts share an unshifted column for mixed resolution seams.
        banks=np.vstack([part[4][:-1] for part in chain]+[chain[-1][4][-1:]])
        trace=run*.5+cfg['bend_m']*np.clip(nd.gaussian_filter1d(
            (np.argmax(np.diff(banks,axis=1),axis=1)*2.+1-run*.5)/(run*.5),cfg['trace_m']/2),-1,1)
        x,z=chain[0][:2]
        local=dict(cfg,length_m=length,rows=rows,toe_m=[x,z],seed=cfg['seed']^(x<<12)^z)
        chart=cliff.chart(local,banks[:,[0,-1]],trace)
        offset=0
        for x,z,b,e,h in chain:
            size=(e-b)*seg
            ox,oz=((a,b*2),(32-e*2,a),(32-a-run,32-e*2),(b*2,32-a-run))[turn]
            slab=chart[:,offset:offset+size+1].copy()
            slab[:,[0,-1]]=0
            # Keep the fixed edge from creating a spiked transition.
            for k in range(1,seg//2):
                slab[:,[k,-1-k]]=np.rint(slab[:,[k,-1-k]]*cliff.smooth(k*2/seg))
            offset+=size
            near,mid=cfg['detail_m']
            target.write(f'bed_strip {turn} {run} {x+ox} {z+oz} {(e-b)*2} {seg} {rows} {near} {mid}\n'.encode())
            target.write(slab.astype('<i2').tobytes()+b'\n')
            counts[turn]+=1
    print('Connected strips',counts,'chains',len(lengths),'max m',max(lengths,default=0),
          'total m',sum(lengths),flush=True)
