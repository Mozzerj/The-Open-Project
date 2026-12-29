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
    if not isinstance(cfg,dict) or cfg.keys()-{'differential'}!=keys:
        raise ValueError('Expected bedding, joint and channel controls in geology.networks')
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


def rock_field(cfg,seed,h,step):
    axis=np.arange(len(h),dtype='f')*step
    x,z=np.meshgrid(axis,axis)
    strike=math.radians(cfg['strike_deg'])
    dip=math.radians(cfg['dip_deg'])
    u=x*math.cos(strike)+z*math.sin(strike)
    v=z*math.cos(strike)-x*math.sin(strike)
    # Same displaced fracture planes as the close bedrock authoring tool.
    joint,shift,large,broken,_=faults(dict(cfg,fractures={'seed':seed%2**32}),x,z,u,v)
    phase=(h*math.cos(dip)+v*math.sin(dip)+shift)/cfg['period_m']
    weak=smooth(.5+.56*np.sin(math.tau*phase))
    return np.maximum(joint*(.78+.2*broken),weak*(.52+.28*large))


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


def limit_cuts(surface,depth,edges,cuts,gain):
    # Flood edges use padded indices in receiver-first order. Limit incision
    # by the available fall, carrying existing spill heights across hollows.
    # This preserves an escape path without draining authored depressions.
    spill=surface+depth
    proposed=np.pad(spill-cuts*gain,1).ravel().tolist()
    for child,parent in edges:
        if proposed[child]<proposed[parent]:
            proposed[child]=proposed[parent]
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
    if cfg['rock_m']:
        relief=rock_field(cfg,d['seed'],h,step)
        relief=nd.gaussian_filter(relief,.52)
        cuts+=relief*cfg['rock_m']*smooth(grade-cfg['floor_grade']*.5)
    extra=cfg.get('differential')
    cap=cfg['channel_m']+cfg['rock_m']
    if extra and (extra['flank_m'] or extra['gully_m']):
        cuts+=differential(h,rock[sample],g['rocks'],step,extra)
        cap+=extra['flank_m']+extra['gully_m']
    resistance=np.array([r['hardness'] for r in g['rocks'].values()],dtype='f')
    cuts*=active*(1-.4*nd.gaussian_filter(resistance[rock[sample]],1))
    cuts[depth>0]=0
    reserve=protected | (water>0)
    # Without masks a single broadcast scalar avoids a full-resolution
    # allocation and the corresponding multiply.
    gain=None
    if reserve.any() or (folder/'layers.json').exists():
        gain=layers.field(folder,d,bed.shape,'erosion',1)
    if reserve.any():
        layers.protect(gain,reserve,d['step'],cfg['width_m'])
    cuts=limit_cuts(np.maximum(h,water[sample]),depth,edges,cuts,1 if gain is None else gain[sample])
    if stride>1:
        cuts=nd.zoom(cuts,len(bed)/len(h),order=3,mode='nearest')
    np.clip(cuts,0,cap,out=cuts)
    if gain is not None:
        cuts*=gain
    result=bed-cuts
    result=np.round(result,2)
    if not np.isfinite(result).all() or result.min()<=0:
        raise ValueError('Network cuts cross sea level or overflow. Reduce channel or rock depth')
    return result
