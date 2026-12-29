"""World 2 authoring pass between ridge construction and historical erosion.
Reuse the strata joint field and the survey flood. Only the finished heights
and their recomputed drainage go to downstream map and material tools.
"""
import math
import numpy as np
from scipy import ndimage as nd
import layers
from strata import faults, smooth


def validate(cfg, step):
    keys = {'strike_deg','dip_deg','period_m','slip_m','joint_spacing_m',
            'joint_width_m','rock_m','area_km2','width_m','channel_m','floor_grade'}
    if not isinstance(cfg,dict) or cfg.keys()-{'differential','facets'}!=keys:
        raise ValueError('Expected bedding, joint and channel controls in geology.networks')
    if 'facets' in cfg:
        f=cfg['facets']
        if (not isinstance(f,dict) or f.keys()!={'span_m','depth_m','cross_deg','min_grade','detail','tip_grade'}
                or not all(type(v) in (float,int) and math.isfinite(v) for v in f.values())
                or not 4*step<=f['span_m'] or not 0<=f['depth_m']<=.5*f['span_m']
                or not 0<f['cross_deg']<180 or f['tip_grade']<=0 or f['min_grade']<0 or not 0<=f['detail']<=1):
            raise ValueError('Expected facets span_m >= four cells, depth_m up to half the span, '
                             'cross_deg between 0 and 180 exclusive, nonnegative min_grade positive tip_grade and detail in [0,1]')
    if 'differential' in cfg:
        erosion=cfg['differential']
        if (not isinstance(erosion,dict) or erosion.keys()!={'span_m','flank_m','gully_m'}
                or not all(type(v) in (float,int) and math.isfinite(v) and v>=0
                           for v in erosion.values()) or not 2*step<=erosion['span_m']<=16*step):
            raise ValueError('Expected nonnegative flank_m and gully_m and span_m of 2 to 16 drainage steps')
    spacing=cfg['joint_spacing_m']
    values=[cfg[key] for key in keys-{'joint_spacing_m'}]
    if (not isinstance(spacing,list) or len(spacing)!=2 or
            not all(type(v) in (float,int) and math.isfinite(v) for v in values+spacing)
            or not -90<=cfg['dip_deg']<=90 or cfg['period_m']<4*step
            or not step<=cfg['joint_width_m']<=min(spacing)/2
            or min(spacing)<4*step or cfg['slip_m']<0
            or cfg['area_km2']<=0 or cfg['width_m']<step or cfg['floor_grade']<=0
            or min(cfg['channel_m'],cfg['rock_m'])<0):
        raise ValueError('Invalid network dimensions, angles or sample spacing')


def rock_field(cfg,seed,h,step,grade):
    axis=np.arange(len(h),dtype='f')*step
    x,z=np.meshgrid(axis,axis)
    strike=math.radians(cfg['strike_deg'])
    dip=math.radians(cfg['dip_deg'])
    u=x*math.cos(strike)+z*math.sin(strike)
    v=z*math.cos(strike)-x*math.sin(strike)
    # Same displaced fracture planes as the close bedrock authoring tool.
    joint,shift,large,broken,minor=faults(dict(cfg,fractures={'seed':seed%2**32}),x,z,u,v)
    phase=(h*math.cos(dip)+v*math.sin(dip)+shift)/cfg['period_m']
    weak=smooth(.5+.56*np.sin(math.tau*phase))
    relief=np.maximum(joint*(.78+.2*broken),weak*(.52+.28*large))
    cuts=nd.gaussian_filter(relief,.52)*cfg['rock_m']*smooth(grade-cfg['floor_grade']*.5)
    f=cfg.get('facets')
    if f and f['depth_m'] and f['detail']<1:
        cuts+=facets(h,grade,u,v,dip,large,broken,minor,f)
    return cuts


def facets(h,grade,u,v,dip,large,broken,minor,f):
    """Intersect inclined bedding with a second joint family. The shallow
    ramp cuts a planar face and the short return leaves a steep scarp.
    Use continuous displacement here so a slip cannot tear a whole slope.
    """
    span=f['span_m']
    angle=math.radians(f['cross_deg'])
    def wedge(distance):
        t=(distance/span)%1
        return np.minimum(t/.72,(1-t)/.28)
    main=wedge(h*math.cos(dip)+v*math.sin(dip)+span*(.35*large+.14*broken))
    cross=wedge(.42*h+u*math.sin(angle)+v*math.cos(angle)+span*(.38*broken+.08*minor))
    profile=np.maximum(main*(.75+.24*large),cross*(.64+.33*broken))
    exposed=smooth((nd.gaussian_filter(grade,.8)-f['min_grade'])/.65)
    return profile*exposed*f['depth_m']*(1-f['detail'])


def scarps(bed,cfg,step,gain,clearance,stride):
    """Resolve smaller fracture edges on steep survey samples. A cut cannot
    consume the full fall to the lowest neighbour on either grid. Exclude
    closed basins and reuse the painted erosion gain and protected margins.
    """
    f=cfg['facets']
    fall=bed-nd.minimum_filter(bed,size=3)
    np.minimum(fall[::stride,::stride],clearance,out=fall[::stride,::stride])
    strike=math.radians(cfg['strike_deg'])
    dip=math.radians(cfg['dip_deg'])
    cross=strike+math.radians(f['cross_deg'])
    span=max(step*6,f['span_m']*.29)
    def plane(angle,slope,offset):
        pos=step*(row*math.cos(angle)-col*math.sin(angle))
        t=((h*math.cos(slope)+pos*math.sin(slope)+offset)/span)%1
        return np.minimum(t/.8,(1-t)/.2)
    # Limit scratch to a strip even on a full 2049 by 2049 survey.
    # All neighbour reads used the unmodified bed above.
    for start in range(0,len(bed),128):
        z,x=np.nonzero(fall[start:start+128]>step*f['min_grade'])
        if not len(x):
            continue
        z+=start
        row,col=z.astype('f'),x.astype('f')
        h=bed[z,x]
        # Offset both sets by a shared, slowly varying fracture field.
        warp=.31*span*np.sin((col+.73*row)*(step/span)+h/cfg['period_m'])
        face=plane(strike,dip,warp)
        joint=plane(cross,-1.1,-warp)
        delta=np.maximum(face,joint*.82)*f['depth_m']*f['detail']*.4
        if gain is not None:
            delta*=gain[z,x]
        local=fall[z,x]
        delta*=smooth(local/step-f['min_grade'])
        bed[z,x]-=np.minimum(delta,.72*local)


def channels(flow,depth,step,cfg):
    # Accumulated area grows at tributary junctions. Use nested kernels to
    # keep a narrow thalweg inside the broad valley. Preserve closed basins.
    area=flow.astype('f')*(step/1000)**2
    stream=np.maximum(0,area/cfg['area_km2']-1)
    stream=stream/(stream+3)
    stream[depth>0]=0
    radius=min(len(flow),cfg['width_m']/step)
    narrow=nd.gaussian_filter(stream,.55)
    broad=nd.gaussian_filter(stream,radius)
    return np.minimum(1,.72*narrow+.64*radius*broad)


def differential(h,rock,rocks,step,cfg):
    """Lower convex shoulders beside the divide and steepen incipient gullies.
    Sample symmetrically to avoid favouring one side of the ridge.
    The caller applies hardness, slope, protection and the downstream limit once.
    """
    erodibility=np.array([r['erodibility'] for r in rocks.values()],dtype='f')
    wear=nd.gaussian_filter(np.sqrt(erodibility[rock]),.8)
    radius=cfg['span_m']/step
    # Measure curvature across the face, following the local contour.
    # Long profiles suppress small bumps that would become isolated pits.
    surface=nd.gaussian_filter(h,1,mode='nearest')
    dz,dx=np.gradient(surface)
    grade=np.hypot(dx,dz)/step
    scale=radius/(step*np.maximum(grade,.1))
    z,x=np.indices(h.shape,dtype='f')
    # Shorten both arms near an edge to avoid creating false curvature.
    border=np.minimum(z,x)
    border=np.minimum(border,len(h)-1-np.maximum(z,x))
    scale*=np.minimum(1,border/radius)
    left=nd.map_coordinates(surface,[z+dx*scale,x-dz*scale],order=1,mode='nearest')
    right=nd.map_coordinates(surface,[z-dx*scale,x+dz*scale],order=1,mode='nearest')
    bend=(surface-.5*(left+right))/cfg['span_m']
    flank=smooth(grade*.95)*(1-smooth(bend*2))
    gully=smooth(-bend*2.6)*smooth(grade*1.5)
    cut=cfg['flank_m']*flank+cfg['gully_m']*gully
    # Blend along the fall line, retaining the sharp cross-section.
    scale*=.36
    upslope=nd.map_coordinates(cut,[z+dz*scale,x+dx*scale],order=1,mode='nearest')
    downslope=nd.map_coordinates(cut,[z-dz*scale,x-dx*scale],order=1,mode='nearest')
    return wear*(.5*cut+.25*(upslope+downslope))


def limit_cuts(surface,depth,edges,cuts,gain,clearance=None):
    # Flood edges use padded indices in receiver-first order. Limit incision
    # by the available fall, carrying existing spill heights across hollows.
    # This preserves an escape path without draining authored depressions.
    spill=surface+depth
    proposed=np.pad(spill-cuts*gain,1).ravel().tolist()
    for child,parent in edges:
        if proposed[child]<proposed[parent]:
            proposed[child]=proposed[parent]
        if clearance is not None:
            clearance[child]=proposed[child]-proposed[parent]
    allowed=spill-np.asarray(proposed,dtype='f').reshape(len(spill)+2,-1)[1:-1,1:-1]
    return np.divide(np.maximum(allowed,0),gain,out=np.zeros_like(cuts),where=gain>0)


def shape(folder,d,bed,rock,protected,water,flow,depth,edges):
    g=d['geology']
    cfg=g['networks']
    step=g['drainage_step_m']
    stride=step//d['step']
    sample=np.s_[::stride,::stride]
    h=bed[sample]
    grade=np.hypot(*np.gradient(h,step))
    active=smooth((nd.gaussian_filter(grade,.65)/cfg['floor_grade']-.22)/.78)
    # An inclined plane has runoff but no valley. Compare elevation with
    # the surrounding banks before widening a route into a trough.
    if cfg['channel_m']:
        radius=min(len(h),cfg['width_m']/step)
        banks=nd.gaussian_filter(h,radius)-h
        convergence=smooth(banks/(cfg['width_m']*.23))
        cuts=channels(flow,depth,step,cfg)*cfg['channel_m']*convergence
    else:
        cuts=np.zeros_like(h)
    face_depth=cfg.get('facets',{}).get('depth_m',0)
    if cfg['rock_m'] or face_depth:
        cuts+=rock_field(cfg,d['seed'],h,step,grade)
    extra=cfg.get('differential')
    cap=cfg['channel_m']+cfg['rock_m']+face_depth
    if extra and (extra['flank_m'] or extra['gully_m']):
        cuts+=differential(h,rock[sample],g['rocks'],step,extra)
        cap+=extra['flank_m']+extra['gully_m']
    resistance=np.array([r['hardness'] for r in g['rocks'].values()],dtype='f')
    cuts*=active*(1-.4*nd.gaussian_filter(resistance[rock[sample]],1))
    if face_depth:
        # Truncate isolated tips that rise too far above their shoulders.
        # Bound the loss against the existing profile and the author budget.
        profile=cfg['facets']
        shoulder=step*1.5
        shaped=h-cuts
        excess=shaped-nd.gaussian_filter(shaped,1.5)-shoulder*profile['tip_grade']
        cuts+=np.clip(excess,0,face_depth*profile['detail'])*active
    coherence=g.get('ridges',{}).get('morphology',{}).get('coherence',0)
    if coherence:
        # Retain convex crests and attenuate small repeated cuts on open faces.
        # The same allowance applies to local scarps below the survey scale.
        crown=smooth((h-nd.gaussian_filter(h,1.5))/step)
        cuts*=1-coherence*(.26+.6*crown)
    cuts[depth>0]=0
    reserve=protected | (water>0)
    # Without masks a single broadcast scalar avoids a full-resolution
    # allocation and the corresponding multiply.
    gain=None
    if reserve.any() or (folder/'layers.json').exists():
        gain=layers.field(folder,d,bed.shape,'erosion',1)
    if reserve.any():
        layers.protect(gain,reserve,d['step'],cfg['width_m'])
    # Keep enough drop along the existing route for the fine pass. Padded
    # indices are shared with the flood. Boundary outlets remain fixed.
    clearance=None
    if face_depth and cfg['facets']['detail']:
        clearance=np.zeros((len(h)+2)**2,dtype='f')
    cuts=limit_cuts(np.maximum(h,water[sample]),depth,edges,cuts,
                    1 if gain is None else gain[sample],clearance)
    if stride>1:
        cuts=nd.zoom(cuts,len(bed)/len(h),order=3,mode='nearest')
    np.clip(cuts,0,cap,out=cuts)
    if gain is not None:
        cuts*=gain
    result=bed-cuts
    if clearance is not None:
        remaining=clearance.reshape(len(h)+2,-1)[1:-1,1:-1]
        remaining[depth>0]=0
        if coherence:
            cfg=dict(cfg,facets=dict(cfg['facets'],depth_m=face_depth*(1-.6*coherence)))
        scarps(result,cfg,d['step'],gain,remaining,stride)
    result=np.round(result,2)
    if not np.isfinite(result).all() or result.min()<=0:
        raise ValueError('Network cuts cross sea level or overflow. Reduce channel or rock depth')
    return result
