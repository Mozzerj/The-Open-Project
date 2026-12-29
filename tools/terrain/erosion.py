"""Offline landscape evolution for the public geology compiler.
NumPy moves ice and loose material across shared faces. SciPy filters the
regional fields. The public flood solver supplies acyclic runoff paths.
Only heights and classified soil reach the game.
"""
import json
import math
import numpy as np
from scipy import ndimage as nd
import layers


def settings(folder, design):
    """Optional versioned recipe. Omitting the file keeps the raw survey."""
    path = folder/'erosion.json'
    if not path.exists():
        return None
    cfg = json.loads(path.read_text(encoding='utf8'))
    if cfg.get('version') != 1 or set(cfg) != {'version','ice','water','weathering','talus_deg','protect_fade_m'}:
        raise ValueError('Expected erosion version 1, ice, water, weathering and talus_deg')
    if not 0<=cfg['protect_fade_m']<=design['half_extent']:
        raise ValueError('Invalid protection fade distance')
    groups = {'ice':'steps snowline_m transition_m accumulation_m melt_m initial_m inherited_surface_m flow scour_m cirque_m width_m till_fraction',
              'water':'rain melt channel_km2 incision_m settling_grade max_deposit_m',
              'weathering':'steps frostline_m band_m break_m transport'}
    for name, fields in groups.items():
        group = cfg[name]
        if group is None:
            continue
        optional = {'quarry_m'} if name=='ice' else set()
        if not isinstance(group,dict) or set(group)-optional!=set(fields.split()):
            raise ValueError(f'Expected {name} parameters {fields}')
        for key,val in group.items():
            if type(val) not in (int,float) or not math.isfinite(val) or val<0:
                raise ValueError(f'Invalid {name}.{key}')
            if key=='steps' and (type(val)!=int or not 1<=val<=128):
                raise ValueError(f'Expected 1 to 128 whole steps for {name}')
            if key in ('flow','till_fraction','transport') and val>1:
                raise ValueError(f'{name}.{key} exceeds one')
            if key in ('transition_m','band_m','channel_km2','settling_grade') and val==0:
                raise ValueError(f'Expected positive {name}.{key}')
    if cfg['ice'] and cfg['ice']['width_m']>design['half_extent']:
        raise ValueError('Ice width exceeds survey half extent')
    if (cfg['talus_deg'].keys()!=design['geology']['rocks'].keys() or
            not all(0<v<90 for v in cfg['talus_deg'].values())):
        raise ValueError('Give each rock a talus angle between 0 and 90 degrees')
    return cfg


def ice_flow(h, cfg):
    """Historical mass balance and bounded downhill transport. A face belongs
    to one pair. A node can give at most a quarter of its ice to each neighbour."""
    balance = np.clip((h-cfg['snowline_m'])/cfg['transition_m'],-1,1)
    source = np.maximum(balance,0)
    ice = source*cfg["initial_m"]+np.maximum(0,cfg["inherited_surface_m"]-h)
    climate = source*cfg['accumulation_m']+np.minimum(balance,0)*cfg['melt_m']
    motion = np.zeros_like(h)
    change = np.empty_like(h)
    for _ in range(cfg['steps']):
        np.maximum(ice+climate,0,out=ice)
        surface = h+ice
        change.fill(0)
        for s,t in ((np.s_[:-1,:],np.s_[1:,:]),(np.s_[:,:-1],np.s_[:,1:])):
            flux = np.clip((surface[s]-surface[t])*cfg['flow'],-ice[t],ice[s])*.25
            change[s] -= flux
            change[t] += flux
            motion[s] += abs(flux)
            motion[t] += abs(flux)
        ice += change
    return ice,motion/cfg['steps']


def glacier(h, resistance, mask, step, cfg):
    ice,speed = ice_flow(h,cfg)
    width = max(.5,cfg['width_m']/step)
    mass = nd.gaussian_filter(ice,width*.35)
    sliding = nd.gaussian_filter(speed,width*.25)
    # Widen deep troughs laterally. Thinner tributaries cut shallower hanging
    # valleys. High accumulation hollows receive a separate cirque contribution.
    hollow = np.clip((nd.gaussian_filter(h,width)-h)/step,0,1)
    activity = mass/(mass+step)*(.24*mass/(mass+step*2)+.76*sliding/(sliding+step*.12))
    trough = nd.gaussian_filter(activity*(1+hollow),width*.48)
    bowls = hollow*np.clip((h-cfg['snowline_m'])/cfg['transition_m'],0,1)
    depth = cfg['scour_m']*trough+cfg['cirque_m']*bowls*activity
    if cfg.get('quarry_m'):
        # Retreat along sloping sides inside an ice-filled hollow broadens
        # a trough. Sample the smoothed flank so narrow valley axes keep
        # their depth. Convex ridges, stationary ice and dry faces stay put.
        grade = np.hypot(*np.gradient(nd.gaussian_filter(h,width*.35),step))
        slip = sliding/(sliding+.1*step)
        depth += cfg['quarry_m']*hollow*np.minimum(grade,1)*slip*mass/(mass+step)
    cut = depth*resistance*mask
    # Debris retained locally settles preferentially on slow ice margins.
    retained = nd.gaussian_filter(cut,width)*cfg['till_fraction']
    till = retained*(1-activity)*mask*np.clip(1-np.hypot(*np.gradient(h,step)),0,1)
    return cut,till,ice


def rivers(h, ice, resistance, mask, step, cfg, fill):
    """Route rain and melt on filled elevations. The flood discovery order
    reverses to a topological order, including flats and overdeepened basins."""
    runoff = np.full_like(h,cfg['rain'])
    runoff += cfg['melt']*ice/(ice+step)
    edges = []
    spill = fill(h,runoff=runoff,edges=edges)
    discharge = runoff*(step/1000)**2
    strength = np.log1p(discharge/cfg['channel_km2'])
    slope = np.hypot(*np.gradient(spill,step))
    cut = cfg['incision_m']*strength*np.minimum(1,slope)*resistance*mask
    cut[spill>h] = 0
    # Trap the load in basins and on gentle slopes. Pass excess to the
    # next cell, counting anything reaching a boundary as exported sediment.
    settle = np.clip(1-slope/cfg['settling_grade'],0,1)*mask
    load = np.pad(cut,1).ravel()
    fraction = np.pad(settle,1).ravel()
    cap = cfg['max_deposit_m']
    for i,j in reversed(edges):
        keep = min(cap,load[i]*fraction[i])
        load[j] += load[i]-keep
        load[i] = keep
    deposits = load.reshape(len(h)+2,-1)[1:-1,1:-1]
    deposits[[0,-1],:] = deposits[:,[0,-1]] = 0
    return cut,deposits


def scree(bed, loose, slope_limit, strength, allowed, step, cfg):
    """Mobilise freeze-thaw rubble, then move only loose grains downhill.
    Sparse active indices avoid evaluating steepest neighbours for flat ground.
    A step can never cross a map edge or enter a protected cell."""
    frost = np.clip(1-abs(bed-cfg['frostline_m'])/cfg['band_m'],0,1)
    grade = (bed-nd.minimum_filter(bed,size=3))/step
    loose += cfg['break_m']*strength*frost*np.minimum(grade,1)
    n = len(bed)
    threshold = slope_limit.ravel()*step
    # Freeze-thaw converts bedrock in place. Total height changes on transport only.
    h,grains = bed.ravel(),loose.ravel()
    ok = allowed.ravel()
    valid = allowed.copy()
    valid[[0,-1],:] = valid[:,[0,-1]] = False
    source = np.flatnonzero(valid & (loose>0) & (grade>slope_limit))
    for _ in range(cfg['steps']):
        if not source.size:
            break
        best = np.zeros(len(source),'f')
        dest = source.copy()
        for offset in (-n,n,-1,1,-n-1,-n+1,n-1,n+1):
            j = source+offset
            scale = 1 if offset in (-n,n,-1,1) else math.sqrt(.5)
            drop = (h[source]-h[j])*scale
            take = (drop>best)&ok[j]
            np.copyto(dest,j,where=take)
            np.copyto(best,drop,where=take)
        move = np.minimum(grains[source],np.maximum(0,best-threshold[source])*(.25*cfg['transport']))
        moving = move>0
        a,b,q = source[moving],dest[moving],move[moving]
        for field in (h,grains):
            field[a] -= q
            np.add.at(field,b,q)
        source = np.union1d(a,b)
        source = source[valid.ravel()[source] & (grains[source]>0)]


def evolve(folder, design, bed, rock, protected, cfg, fill):
    """Operate on the drainage lattice first. Interpolate signed differences
    back onto the original survey once, so small ridges and edits survive."""
    g = design['geology']
    step = g['drainage_step_m']
    stride = step//design['step']
    if (not isinstance(stride,int) or stride<1 or stride*design['step']!=step or
            (len(bed)-1)%stride or (len(bed)-1)//stride>512):
        raise ValueError('Check drainage spacing before erosion')
    sample = np.s_[::stride,::stride]
    presets = list(g['rocks'].values())
    resistance = np.array([math.sqrt(p['erodibility']*(1-.5*p['hardness']))
                           for p in presets],dtype='f')
    mask = layers.field(folder,design,bed.shape,'erosion',1)
    if protected.any():
        # Taper outside protected areas. A hard switch would create a cliff
        # the full depth of the erosion along the boundary of every stroke.
        layers.protect(mask,protected,design['step'],cfg['protect_fade_m'])
    # The regional guide can be stronger than one. Apply the gain once only.
    allowed = mask>0
    coarse = bed[sample]
    weights = nd.gaussian_filter(resistance[rock[sample]],1)
    active = allowed[sample]
    cut = np.zeros_like(coarse)
    loose = np.zeros_like(coarse)
    ice = np.zeros_like(coarse)
    if cfg['ice']:
        cut,loose,ice = glacier(coarse,weights,active,step,cfg['ice'])
    if cfg['water']:
        channel,delta = rivers(coarse+(loose-cut)*mask[sample],ice,weights,active,
                               step,cfg['water'],fill)
        # Abrade the loose veneer before reaching the underlying rock.
        removed = np.minimum(channel,loose)
        loose += delta-removed
        cut += channel-removed
    def expand(field):
        return nd.zoom(nd.gaussian_filter(field,.58),len(bed)/len(field),order=1)*mask
    deposits = expand(loose)
    result = bed+deposits-expand(cut)
    if cfg['weathering']:
        angles = np.array([math.tan(math.radians(cfg['talus_deg'][k])) for k in g['rocks']],dtype='f')
        scree(result,deposits,angles[rock],resistance[rock]*mask,allowed,design['step'],cfg['weathering'])
    if not np.isfinite(result).all() or result.min()<=0:
        raise ValueError('Eroded inland terrain crosses sea level or overflows. Reduce erosion strength')
    result = np.round(result,2)
    result[~allowed] = bed[~allowed]
    print('Erosion (m) peak ice, mean lowering, maximum cut, maximum gain',
          ice.max(),(bed-result).mean(),(bed-result).max(),(result-bed).max())
    return result,deposits
