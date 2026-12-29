"""The public strata baker calls this for a single fault in a bare rock bed.
Generate a continuous depth chart offline. All four margins meet the 2 m grid.
"""
import json
import numpy as np
from scipy.ndimage import gaussian_filter


def smooth(t):
    u=np.clip(t,0,1)
    return u*u*(3-2*u)


def chart(cfg,edges):
    height=float(np.max(edges[:,1])-np.min(edges[:,0]))
    rng=np.random.default_rng(cfg['seed'])
    length=cfg['length_m']
    nx=length*cfg['segments_per_cell']//2
    ny=cfg['rows']
    x=np.linspace(0,length,nx+1)[None,:]
    y=np.linspace(0,height,ny+1)[:,None]
    # Continuous fractures span many courses. Filter after cutting the
    # individual ledges so isolated chips cannot turn into sharp spikes.
    def noise(scale):
        field=gaussian_filter(rng.standard_normal((ny+1,nx+1)),
                              (scale*ny/height,scale*nx/length))
        return field/max(.00001,field.std())
    grain=noise(.35)
    depth=.29*noise(2.6)+.055*grain
    spacing=cfg['joint_spacing_m']
    for centre in np.arange(spacing*.5,length,spacing):
        slit=x-centre+rng.uniform(-.3,.3)*spacing+y*rng.uniform(-.13,.13)+.07*grain
        depth-=rng.uniform(.34,.88)*np.maximum(0,1-abs(slit)/cfg['joint_width_m'])
    # Use actual elevations to keep beds continuous as the toe rises.
    nodes=np.arange(0,length+1,2)
    bottom=np.interp(x,nodes,edges[:,0])-edges[:,0].min()
    top=np.interp(x,nodes,edges[:,1])-edges[:,0].min()
    h=bottom+(top-bottom)*y/height+cfg['dip']*(x-length*.5)+.16*np.sin(.56*x)+.06*grain
    last=0
    for end,thickness,offset in cfg['beds']:
        if not last<end<=1 or not .25<=thickness<=10 or abs(offset)>1:
            raise ValueError('Check cliff bed fraction, thickness and projection')
        at=last*height
        while at<end*height:
            top=min(end*height,at+thickness*rng.uniform(.75,1.3))
            mask=((h>=at) | (at==0)) & ((h<top) | (top==height))
            span=rng.uniform(1.6,4.6)
            u=(x+rng.random()*span+.08*y+.05*grain)/span
            blocks=rng.uniform(-.24,.24,int(u.max()-u.min())+3)
            relief=blocks[np.floor(u-u.min()).astype(int)]-.22*np.maximum(0,1-abs(u%1-.5)*15)
            depth+=mask*(offset+relief+rng.uniform(-.2,.2)-.34*np.exp(-abs(h-at)*7))
            at=top
        last=end
    if last!=1:
        raise ValueError('Cliff beds must cover the entire face')
    sigma=cfg['smooth_m']
    depth=gaussian_filter(depth,(sigma*ny/height,sigma*nx/length))
    taper=smooth(np.minimum(x,length-x)/6)*smooth(np.minimum(y,height-y)/2)
    # Keep even undercuts inside the owning cell. No hidden terrain behind them.
    t=y/height
    return np.rint(1000*np.clip(cfg['depth_m']*np.tanh(depth)*taper,
                                -1.94*(1-t),1.94*t)).astype(int)


def bake(path,record,x,z,h,delta,weight):
    cfg=json.loads(path.read_text(encoding='utf8'))
    a,b=cfg['toe_m']
    length=cfg['length_m']
    near,mid=cfg['detail_m']
    if (cfg['version']!=1 or type(cfg['seed'])!=int or not 0<=cfg['seed']<=2147483647 or any(type(k)!=int or k%2 for k in (a,b,length))
        or length<4 or not 2<=a%32<=28 or not 2<=b%32<=30-length
        or type(cfg['rows'])!=int or cfg['rows']%8 or not 16<=cfg['rows']<=256
        or type(cfg['segments_per_cell'])!=int or cfg['segments_per_cell'] not in (8,16,32)
        or not 0<near<mid<=2000 or not 0<=cfg['throw_m']<=35 or not 8<=cfg['fade_m']<=128
        or not 45<=cfg['minimum_slope_deg']<90 or not .04<=cfg['smooth_m']<=1
        or not 0<cfg['depth_m']<=1.5 or not 1<=cfg['joint_spacing_m']<=40
        or not .1<=cfg['joint_width_m']<=3 or not abs(cfg['dip'])<=.5):
        raise ValueError('Invalid cliff settings or margin outside one 32 m page')
    i,j=(a-int(x.min()))//2,(b-int(z.min()))//2
    strip=np.s_[j:j+length//2+1,i:i+2]
    if min(i,j)<0 or weight[strip].shape!=(length//2+1,2) or weight[strip].min()<.999:
        raise ValueError('Cliff requires unprotected solid bed')
    # Optional signed displacement to either side of an authored fault.
    u=x-a-1
    s=(z-b)/length
    envelope=smooth((s+.08)*3.4)*smooth((1.07-s)*2.6)
    fracture=.86+.11*np.sin(9*s)+.055*np.sin(23*s+.7)
    # Spread the throw into the hillside at both ends. Preserve an
    # asymmetric, broken skyline instead of extruding a rectangular slab.
    apron=smooth(1-(abs(u)-1)/cfg['fade_m'])
    lip=np.where(u<0,-.34+.045*np.sin(13*s),.66+.06*np.cos(17*s))
    offset=cfg['throw_m']*apron*lip*envelope*fracture
    # Roll the adjoining banks into the fault instead of leaving a hard rim.
    halo=gaussian_filter(offset,1.45)
    blend=.68*smooth((abs(u)-1)/4)
    delta[:]=np.clip(delta+weight*(offset*(1-blend)+blend*halo),-39,39)
    edges=h[strip]+np.round(delta[strip],2)
    rise=np.diff(edges,axis=1)
    steep=rise[:,0]>=2*np.tan(np.radians(cfg['minimum_slope_deg']))
    if rise.min()<=1.1 or not steep[1:-1].all():
        print('Retained shallow terrain along fault')
        return
    values=chart(cfg,edges)
    record('cliff',a,b,length,cfg['segments_per_cell'],cfg['rows'],near,mid,*values.ravel())
    print('Cliff rise',rise.min(),rise.max(),'m, samples',values.size)
    return np.s_[j:j+length//2,i]
