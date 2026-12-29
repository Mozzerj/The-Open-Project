"""The public strata baker calls this for a single fault in a bare rock bed.
Generate a continuous depth chart offline. All four margins meet the 2 m grid.
"""
import json
import numpy as np
from scipy.ndimage import gaussian_filter


def smooth(t):
    u=np.clip(t,0,1)
    return u*u*(3-2*u)


def validate_profile(cfg):
    if (not 4<=cfg['period_m']<=200 or not abs(cfg['datum_m'])<=10000 or
        cfg['run_m'] not in (4,8,16) or type(cfg['run_m'])!=int or
        not 0<=cfg['bend_m']<=.4*cfg['run_m'] or not 2<=cfg['trace_m']<=64 or
        not 1<=len(cfg['beds'])<=32):
        raise ValueError('Invalid traced fault dimensions or bedding')
    if 'joints' in cfg:
        j=cfg['joints']
        lo,hi=j['split_m']
        if not (.5<=lo<hi<=40 and 0<=j['lean']<=.5 and 0<=j['recess_m']<=2
                and 0<=j['throw_m']<=1 and 0<=j['chip_m']<=.5 and
                0<=j['warp_m']<=1 and 0<=j['wear']<=1 and 0<=j['scar_fraction']<=1):
            raise ValueError('Invalid joint spacing, deformation or weathering')
    last=0
    for end,thickness,offset in cfg['beds']:
        if not last<end<=1 or not .25<=thickness<=10 or not -1<=offset<=1:
            raise ValueError('Invalid rock course')
        last=end
    if last!=1:
        raise ValueError('Incomplete rock courses')


def phase(cfg,z):
    u=z-cfg['toe_m'][1]
    return cfg['dip']*u+.16*np.sin(.56*u)-cfg['datum_m']


def bands(cfg,h):
    t=(h/cfg['period_m'])%1
    result=np.zeros_like(t)
    for end,_,offset in reversed(cfg['beds']):
        result[t<end]=np.clip(.45+offset,0,1)
    return result


def chart(cfg,edges,trace=None):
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
    spacing=cfg['joint_spacing_m']
    joints=cfg.get('joints') if trace is not None else None
    # The long breaks partition the wall. A common lean prevents crossing
    # planes. Course-local splits below terminate at those breaks.
    if joints:
        breaks=np.arange(spacing*.5,length,spacing)
        breaks+=rng.uniform(-.32,.32,len(breaks))*spacing
        warp=joints['warp_m']*noise(2.5)
        axis=x+joints['lean']*(y-height*.5)+.07*grain+warp
        block=np.searchsorted(breaks,axis)
        bounds=np.r_[-spacing-height*.5,breaks,length+spacing+height*.5]
        start=bounds[block]
        edge=np.minimum(axis-start,bounds[block+1]-axis)
        # A broad intact patch can bridge multiple courses. Recesses
        # and slumped sections are concentrated in the fractured zones.
        fault=smooth(.55+.48*noise(3.8))
        depth=.25*noise(3.2)+.04*grain
        depth+=rng.uniform(-1,1,len(bounds))[block]*joints['throw_m']
        depth-=joints['recess_m']*(.25+.75*fault)*np.maximum(0,1-edge/cfg['joint_width_m'])/cfg['depth_m']
    else:
        depth=.29*noise(2.6)+.055*grain
        for centre in np.arange(spacing*.5,length,spacing):
            slit=x-centre+rng.uniform(-.3,.3)*spacing+y*rng.uniform(-.13,.13)+.07*grain
            depth-=rng.uniform(.34,.88)*np.maximum(0,1-abs(slit)/cfg['joint_width_m'])
    # Use actual elevations to keep beds continuous as the toe rises.
    nodes=np.arange(0,length+1,2)
    bottom=np.interp(x,nodes,edges[:,0])-edges[:,0].min()
    top=np.interp(x,nodes,edges[:,1])-edges[:,0].min()
    h=bottom+(top-bottom)*y/height+cfg['dip']*(x-length*.5)+.16*np.sin(.56*x)+.06*grain
    period=height
    if trace is not None:
        period=cfg['period_m']
        h=(bottom+(top-bottom)*y/height+edges[:,0].min()+phase(cfg,x+cfg['toe_m'][1])+.06*grain)%period
    if joints:
        h=(h+.65*warp+rng.uniform(-1,1,len(bounds))[block]*joints['throw_m'])%period
    last=0
    for end,thickness,offset in cfg['beds']:
        if not last<end<=1 or not .25<=thickness<=10 or abs(offset)>1:
            raise ValueError('Check cliff bed fraction, thickness and projection')
        at=last*period
        while at<end*period:
            top=min(end*period,at+thickness*rng.uniform(.75,1.3))
            mask=((h>=at) | (at==0)) & ((h<top) | (top==height))
            if joints:
                # Tilt each slab independently. Clip short joints by course
                # and vary the position of missing chips along the edges.
                span=rng.uniform(*joints['split_m'])
                if not mask.any():
                    at=top
                    continue
                elevation=h[mask]-at
                u=((axis[mask]-start[mask])+rng.uniform(-.45,.45)*elevation)/span+rng.random(len(bounds))[block[mask]]
                stride=int(np.ptp(u))+3
                index=block[mask]*stride+np.floor(u-u.min()).astype(int)
                size=len(bounds)*stride
                face=rng.uniform(-1,1,size)[index]*joints['throw_m']
                face+=rng.uniform(-.13,.13,size)[index]*(u%1-.5)
                scar=rng.random(size)[index]<joints['scar_fraction']
                seam=np.minimum(u%1,1-u%1)*span
                lip=np.minimum(elevation,top-at-elevation)
                split=np.maximum(0,1-seam/(cfg['joint_width_m']*.58))
                chip=np.maximum(0,1-np.minimum(edge[mask],lip)/cfg['joint_width_m'])
                wear=joints['chip_m']*np.clip(.6+grain[mask],0,1)*chip
                cut=joints['recess_m']*(.62*split+.42*np.exp(-lip*6)+scar)
                depth[mask]+=offset*(.74+.61*fault[mask])+(.18+.82*fault[mask])*(face-cut-wear)/cfg['depth_m']
                at=top
                continue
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
    worn=gaussian_filter(depth,(sigma*ny/height,sigma*nx/length))
    # Preserve the steps between courses while wearing softer edges.
    if joints:
        wear=joints['wear']*(1-.65*bands(cfg,h))
        depth+=wear*(worn-depth)
    else:
        depth=worn
    taper=smooth(np.minimum(x,length-x)/6)*smooth(np.minimum(y,height-y)/2)
    # Keep even undercuts inside the owning cell. No hidden terrain behind them.
    t=y/height
    if trace is not None:
        run=cfg['run_m']
        centre=np.clip(np.interp(x,nodes,trace),run*.28,run*.72)
        lip=smooth(t/.22)
        cap=smooth((1-t)/.22)
        exposure=smooth(np.minimum(x,length-x)/cfg['trace_m'])
        # Broad buried banks lead into a steep, folded core. A continuous
        # horizontal section can double back without splitting the terrain.
        section=centre+run*.22*(t-.5)-cfg['depth_m']*np.tanh(depth)*smooth(np.minimum(t,1-t)*7)
        shift=(run*t-section)*lip*cap*exposure
        return np.rint(1000*np.clip(shift,-.997*run*(1-t),.997*run*t)).astype(int)
    return np.rint(1000*np.clip(cfg['depth_m']*np.tanh(depth)*taper,
                                -1.94*(1-t),1.94*t)).astype(int)


def bake(path,record,x,z,h,delta,weight):
    cfg=json.loads(path.read_text(encoding='utf8'))
    a,b=cfg['toe_m']
    length=cfg['length_m']
    near,mid=cfg['detail_m']
    traced=cfg['version']==2
    if traced:
        validate_profile(cfg)
    run=cfg['run_m'] if traced else 2
    if (cfg['version'] not in (1,2) or type(cfg['seed'])!=int or not 0<=cfg['seed']<=2147483647 or any(type(k)!=int or k%2 for k in (a,b,length))
        or length<4 or not 2<=a%32<=30-run or
        (not traced and not 2<=b%32<=30-length) or
        (traced and (length>256 or cfg['rows']%(4*run) or length*cfg['segments_per_cell']*cfg['rows']>524288))
        or type(cfg['rows'])!=int or cfg['rows']%8 or not 16<=cfg['rows']<=256
        or type(cfg['segments_per_cell'])!=int or cfg['segments_per_cell'] not in (8,16,32)
        or not 0<near<mid<=2000 or not 0<=cfg['throw_m']<=35 or not 8<=cfg['fade_m']<=128
        or not 45<=cfg['minimum_slope_deg']<90 or not .04<=cfg['smooth_m']<=1
        or not 0<cfg['depth_m']<=1.5 or not 1<=cfg['joint_spacing_m']<=40
        or not .1<=cfg['joint_width_m']<=3 or not abs(cfg['dip'])<=.5):
        raise ValueError('Invalid cliff settings or margin outside one 32 m page')
    i,j=(a-int(x.min()))//2,(b-int(z.min()))//2
    strip=np.s_[j:j+length//2+1,i:i+run//2+1]
    if min(i,j)<0 or weight[strip].shape!=(length//2+1,run//2+1) or weight[strip].min()<.999:
        raise ValueError('Cliff requires unprotected solid bed')
    # Optional signed displacement to either side of an authored fault.
    u=x-a-run*.5
    if traced:
        # Route the fault along the strongest connected local break.
        # Smoothing the ridge positions stops it jumping between cells.
        h0=h[strip]+delta[strip]
        strongest=np.argmax(np.diff(h0,axis=1),axis=1)*2+1
        bend=gaussian_filter(strongest.astype(float),cfg['trace_m']/2)-run*.5
        u-=np.interp(z-b,np.arange(0,length+1,2),bend)
    s=(z-b)/length
    envelope=smooth((s+.08)*3.4)*smooth((1.07-s)*2.6)
    fracture=.86+.11*np.sin(9*s)+.055*np.sin(23*s+.7)
    # Spread the throw into the hillside at both ends. Preserve an
    # asymmetric, broken skyline instead of extruding a rectangular slab.
    apron=smooth(1-(abs(u)-1)/cfg['fade_m'])
    lip=np.where(u<0,-.34+.045*np.sin(13*s),.66+.06*np.cos(17*s))
    offset=cfg['throw_m']*apron*lip*envelope*fracture
    if traced:
        winding=cfg['bend_m']*(.64*np.sin(11*s)+.33*np.sin(19*s+.4))
        # Keep both banks outside the rising part even on tight bends.
        axis=x-a-run*.5
        u=axis-np.clip(axis-u+winding,-run*.30,run*.30)
        offset=cfg['throw_m']*apron*envelope*fracture*(smooth(.5+u/3)-.34)
    # Roll the adjoining banks into the fault instead of leaving a hard rim.
    halo=gaussian_filter(offset,1.45)
    blend=.68*smooth((abs(u)-1)/4)
    delta[:]=np.clip(delta+weight*(offset*(1-blend)+blend*halo),-39,39)
    edges=h[strip]+np.round(delta[strip],2)
    if traced:
        gradients=np.diff(edges,axis=1)/2
        over=gradients>=np.tan(np.radians(cfg['minimum_slope_deg']))
        # Keep the longest uninterrupted exposure and two transition stations.
        exposed=np.flatnonzero(over.any(axis=1))
        if exposed.size<3:
            return
        group=max(np.split(exposed,np.where(np.diff(exposed)>1)[0]+1),key=len)
        if len(group)<3:
            return
        lo=max(0,group[0]-1)
        hi=min(len(edges)-1,group[-1]+1)
        if np.min(np.diff(edges[lo:hi+1],axis=1))<=0:
            raise ValueError('Fault crosses a reversed bank. Move the survey corridor.')
        positions=np.arange(1,run,2)
        mass=np.maximum(.001,gradients-1)
        trace=gaussian_filter((mass@positions)/mass.sum(axis=1),.85)
        local=dict(cfg,length_m=int(hi-lo)*2,toe_m=[a,b+2*lo],datum_m=cfg['datum_m']-cfg['dip']*2*lo)
        values=chart(local,edges[lo:hi+1,[0,-1]],trace[lo:hi+1])
        record('escarpment',run,*local['toe_m'],local['length_m'],cfg['segments_per_cell'],cfg['rows'],near,mid,*values.ravel())
        print('Traced cliff',local['toe_m'],local['length_m'],'m, samples',values.size)
        return np.s_[j+lo:j+hi,i:i+run//2]
    rise=np.diff(edges,axis=1)
    steep=rise[:,0]>=2*np.tan(np.radians(cfg['minimum_slope_deg']))
    if rise.min()<=1.1 or not steep[1:-1].all():
        print('Retained shallow terrain along fault')
        return
    values=chart(cfg,edges)
    record('cliff',a,b,length,cfg['segments_per_cell'],cfg['rows'],near,mid,*values.ravel())
    print('Cliff rise',rise.min(),rise.max(),'m, samples',values.size)
    return np.s_[j:j+length//2,i]
