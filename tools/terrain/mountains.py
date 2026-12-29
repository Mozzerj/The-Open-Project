"""World 2 terrain compiler extension for regional exposed rock.
Reuse the final erosion survey for cover and choose fracture charts only
where the actual bed sustains steep grades. No runtime placement or RNG.
"""
import math
import numpy as np
from scipy import ndimage as nd
import cliff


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
