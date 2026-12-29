"""Offline crest envelopes for geological packages. geology.terrain consumes
these heights before valley cutting, sculpting and erosion. No runtime graph.
"""
import math
import numpy as np


def validate(spec, extent):
    if not isinstance(spec, dict) or spec.keys() != {'lines','spacing_m','reach','drop','secondary','toe'}:
        raise ValueError('Expected ridge lines, spacing_m, reach, drop, secondary and toe')
    def valid(x):
        return type(x) in (int,float) and math.isfinite(x)
    if (not all(valid(spec[k]) for k in ('spacing_m','reach','drop','secondary','toe'))
            or spec['spacing_m'] < 1 or not 0 <= spec['reach'] <= 2
            or not 0 < spec['drop'] <= 1 or not 0 <= spec['secondary'] <= 1 or not 0 <= spec['toe'] <= 1
            or not isinstance(spec['lines'],list) or not spec['lines']):
        raise ValueError('Invalid spur spacing, reach, drop, secondary or empty lines')
    for line in spec['lines']:
        if (not isinstance(line,dict) or set(line)-{'grade','points','half_width_m'}
                or not {'grade','points'} <= line.keys()
                or not valid(line.get('half_width_m',0)) or not 0 <= line.get('half_width_m',0) <= extent*1000
                or not valid(line['grade']) or line['grade'] <= 0
                or not isinstance(line['points'],list) or len(line['points']) < 2):
            raise ValueError('A ridge needs a positive grade, valid half width and at least two points')
        for p in line['points']:
            if (not isinstance(p,list) or len(p)!=3 or not all(map(valid,p))
                    or not 0<=p[0]<=extent or not 0<=p[1]<=extent or p[2]<0):
                raise ValueError('Use ridge points [east km, south km, uplift m] inside the map')
        for a,b in zip(line['points'],line['points'][1:]):
            if math.dist(a[:2],b[:2])*1000*line['grade'] <= abs(a[2]-b[2]):
                raise ValueError('Crest must descend more gently than its flanks')


def segments(spec, seed, step):
    """Sample spurs by arc length. Start children on their parent, with
    shallower longitudinal grade so the new ribs emerge from the face."""
    for index,line in enumerate(spec['lines']):
        rng=np.random.default_rng([seed,index])
        grade=line['grade']
        pts=np.array(line['points'],dtype=float)*[1000,1000,1]
        for a,b in zip(pts,pts[1:]):
            yield a,b,grade,None,line.get('half_width_m',0)
        if not spec['reach']:
            continue
        spacing=max(spec['spacing_m'],4*step)
        for level,scale in enumerate((1,spec['secondary'])):
            if not scale:
                break
            if level==0:
                parents=[pts]
                children=[]
            else:
                parents=children
            for parent in parents:
                length=np.r_[0,np.cumsum(np.linalg.norm(np.diff(parent[:,:2],axis=0),axis=1))]
                gap=max(4*step,spacing*scale)
                for side in (-1,1):
                    s=gap*rng.uniform(.15,.85)
                    while s < length[-1]:
                        j=np.searchsorted(length,s)
                        vec=(parent[j]-parent[j-1])/(length[j]-length[j-1])
                        a=parent[j-1]+vec*(s-length[j-1])
                        s+=gap*rng.uniform(.68,1.32)
                        run=min(a[2]/grade,spacing*2.6)*scale*spec['reach']*rng.uniform(.62,1.2)
                        if run < 3*step:
                            continue
                        angle=math.atan2(vec[1],vec[0])+side*rng.uniform(1.05,2.09)
                        fall=min(.93*grade*spec['drop']*rng.uniform(.8,1.02),.93*a[2]/run)
                        b=a+run*np.array([math.cos(angle),math.sin(angle),-fall])
                        yield a,b,grade*rng.uniform(.96,1.25),run,0
                        if not level:
                            children.append(np.stack((a,b)))


def apply(uplift, u, v, spec, seed, step):
    """Maximise interpolated crest height minus grade times horizontal
    distance analytically. Clamp the optimum along the segment. Restrict
    work to the footprint plus actual warp displacement in each axis."""
    axis=np.arange(len(u),dtype='f')*step
    x,z=u*1000,v*1000
    pad=np.array([np.max(abs(x-axis)),np.max(abs(z-axis[:,None]))])+step
    toe=spec['toe']
    for a,b,grade,run,width in segments(spec,seed,step):
        radius=(1+toe)*max(a[2],b[2])/grade
        margin=(min(radius,run) if run else radius)+pad+width
        lo=np.searchsorted(axis,np.minimum(a[:2],b[:2])-margin)
        hi=np.searchsorted(axis,np.maximum(a[:2],b[:2])+margin)
        if np.any(hi<=lo):
            continue
        region=np.s_[lo[1]:hi[1],lo[0]:hi[0]]
        dx=x[region]-float(a[0])
        dz=z[region]-float(a[1])
        length=math.dist(a[:2],b[:2])
        tx,tz,slope=map(float,(b-a)/length)
        along=tx*dx+tz*dz
        across=np.abs(tx*dz-tz*dx)
        offset=slope/math.sqrt((grade-slope)*(grade+slope))
        t=np.clip(along+offset*(np.maximum(across-width,0) if width else across),0,length)
        crest=float(a[2])+slope*t
        distance=np.hypot(across,along-t)
        if width:
            # Widen a crest into a bench. Along a sloping segment use
            # perpendicular sections so the shelf follows the guide.
            distance=np.maximum(distance-width,0)
        candidate=crest-grade*distance
        if toe:
            # Join the linear face to the floor with a quadratic tangent
            # at both ends. Keep the summit elevation and the upper break.
            knee=np.maximum(crest*toe,1e-6)
            tail=np.maximum(candidate+knee,0)
            candidate=np.where(candidate>=knee,candidate,tail*tail/(4*knee))
        if run:
            # Short secondary spurs must not impose their shape on distant
            # slopes. Their support fades to zero one run from the segment.
            end=np.maximum(-along,along-length)
            dist2=across*across+np.maximum(end,0)**2
            fade=np.clip((1-dist2/(run*run))*1.4,0,1)
            candidate*=fade*fade*(3-2*fade)
        np.maximum(uplift[region],candidate,out=uplift[region])
