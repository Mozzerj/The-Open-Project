"""Offline crest envelopes for geological packages. geology.terrain consumes
these heights before valley cutting, sculpting and erosion. No runtime graph.
"""
import math
import numpy as np
from scipy import ndimage as nd


def validate(spec, extent):
    if not isinstance(spec, dict) or spec.keys()-{'structure','morphology'} != {'lines','spacing_m','reach','drop','secondary','toe'}:
        raise ValueError('Expected ridge lines, spacing_m, reach, drop, secondary and toe')
    def valid(x):
        return type(x) in (int,float) and math.isfinite(x)
    if (not all(valid(spec[k]) for k in ('spacing_m','reach','drop','secondary','toe'))
            or spec['spacing_m'] < 1 or not 0 <= spec['reach'] <= 2
            or not 0 < spec['drop'] <= 1 or not 0 <= spec['secondary'] <= 1 or not 0 <= spec['toe'] <= 1
            or not isinstance(spec['lines'],list) or not spec['lines']):
        raise ValueError('Invalid spur spacing, reach, drop, secondary or empty lines')
    if 'morphology' in spec:
        m=spec['morphology']
        if (not isinstance(m,dict) or m.keys()!={'aspect_deg','contrast','shoulder','coherence','apron'}
                or not all(map(valid,m.values())) or not 0<=m['contrast']<=.35
                or not 0<=m['shoulder']<=1 or not 0<=m['coherence']<=1 or not 0<=m['apron']<=1):
            raise ValueError('Expected aspect_deg, contrast 0..0.35, shoulder, apron and coherence 0..1')
    if 'structure' in spec:
        shape=spec['structure']
        keys={'asymmetry','irregularity','foundation_m','blend_m','floor_grade'}
        if (not isinstance(shape,dict) or shape.keys()!=keys
                or not all(valid(v) for v in shape.values())
                or not 0<=shape['asymmetry']<=1 or not 0<=shape['irregularity']<=1
                or shape['floor_grade']<0
                or not 0<=shape['blend_m']<=shape['foundation_m']<=extent*500):
            raise ValueError('Invalid ridge structure strengths or smoothing radii')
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
    variation=spec.get("structure",{}).get("irregularity",0)
    m=spec.get('morphology',{})
    shoulder=m.get('shoulder',0)
    strike=math.radians(m.get('aspect_deg',0))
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
                        s+=gap*rng.uniform(.68-.35*variation,1.32+.8*variation)
                        run=min(a[2]/grade,spacing*2.6)*scale*spec['reach']*rng.uniform(.62-.27*variation,1.2+.19*variation)
                        if run < 3*step:
                            continue
                        angle=math.atan2(vec[1],vec[0])+side*rng.uniform(1.05,2.09)
                        if variation:
                            # Bias branch growth towards the lower end of a
                            # sloping guide. Avoid a regular comb on both sides.
                            angle+=side*variation*(.64*vec[2]/grade+rng.uniform(-.24,.24))
                        fall=min(.93*grade*spec['drop']*rng.uniform(.8,1.02),.93*a[2]/run)
                        # Related outcrops follow a common structural axis.
                        # Keep branch attachments and random streams stable.
                        if shoulder:
                            angle+=.42*shoulder*math.sin(2*(strike-angle))
                        b=a+run*np.array([math.cos(angle),math.sin(angle),-fall])
                        side_grade=grade*rng.uniform(.96,1.25)
                        split=shoulder and not level and run>gap and b[2]>2*step
                        if split:
                            # A shallow saddle gives way to a resistant knob.
                            # Limit both gradients to the valid crest envelope.
                            middle=(a+b)*.5
                            room=.46*run*(side_grade-fall)
                            middle[2]-=min(room,run*fall*.42)*shoulder
                            b[2]+=min(.4*room,run*fall*.46)*shoulder
                            yield a,middle,side_grade,run,0
                            yield middle,b,side_grade,run,0
                        else:
                            yield a,b,side_grade,run,0
                        if not level:
                            children.append(np.stack((a,middle,b)) if split
                                            else np.stack((a,b)))


def _bounds(field):
    # Monotone prefix maxima and suffix minima bound any warped coordinate.
    # A remote extreme displacement cannot inflate every spur's rectangle.
    low=np.minimum.accumulate(field.min(axis=0)[::-1])[::-1]
    high=np.maximum.accumulate(field.max(axis=0))
    def interval(a,b,r):
        return slice(np.searchsorted(high,min(a,b)-r),np.searchsorted(low,max(a,b)+r,'right'))
    return interval


def _shape(field, shape, seed, step, scale):
    """Bend connected crests together. Broaden their feet and soften valley
    junctions, retaining the sharper convex edges above the valley floor."""
    size=len(field)
    if shape['asymmetry']:
        rng=np.random.default_rng([seed,0x4741])
        # Bands share a displacement grid. Resolve the shortest bend
        # with at least four samples, then upsample each component once.
        waves=[(min(size,scale*span/step),gain) for span,gain in
               ((2.4,.19),(.88,.16),(.34,.115)) if scale*span>=4*step]
        spacing=min((w for w,_ in waves),default=4)/4
        side=1+math.ceil((size-1)/spacing)
        displacement=np.zeros((2,side,side),dtype='f')
        for wave,weight in waves:
            n=max(2,round(size/wave)+1)
            for axis in displacement:
                offsets=rng.standard_normal((n,n),dtype='f')
                axis+=nd.zoom(offsets,side/n,order=3,mode='reflect')*(shape['asymmetry']*weight*wave)
        coords=np.indices(field.shape,dtype='f')
        for coord,shift in zip(coords,displacement):
            coord+=nd.zoom(shift,size/side,order=1)
        field[:]=nd.map_coordinates(field,coords,order=1,mode='reflect')
    for key,gain in (('foundation_m',.63),('blend_m',.84)):
        radius=shape[key]/step
        if radius<.5:
            continue
        # Evaluate broad support on a reduced grid, keeping the original
        # height at narrow summits. Positive curvature fills valley seams.
        stride=1
        while stride*6<=radius and (size-1)%(stride*2)==0:
            stride*=2
        coarse=field[::stride,::stride]
        avg=nd.gaussian_filter(coarse,radius/stride)
        if stride>1:
            avg=nd.zoom(avg,size/len(avg),order=1)
        delta=avg-field
        field+=np.maximum(delta,0)*gain


def apply(uplift, u, v, spec, seed, step):
    """Maximise interpolated crest height minus grade times horizontal
    distance analytically. Clamp the optimum along the segment. Restrict
    work to the footprint plus actual warp displacement in each axis."""
    x,z=u*1000,v*1000
    cols,rows=_bounds(x),_bounds(z.T)
    shape=spec.get('structure')
    field=np.zeros_like(uplift) if shape or spec.get('morphology',{}).get('apron') else uplift
    toe=spec['toe']
    m=spec.get('morphology',{})
    apron=m.get('apron',0)
    bearing=math.radians(m.get('aspect_deg',0))
    for a,b,grade,run,width in segments(spec,seed,step):
        contrast=m.get('contrast',0) if not run else 0
        radius=(1+toe)*max(a[2],b[2])/(grade*(1-contrast))
        margin=(min(radius,run) if run else radius)+step+width
        region=(rows(a[1],b[1],margin),cols(a[0],b[0],margin))
        target=field[region]
        if not target.size or target.min()>=max(a[2],b[2]):
            continue
        dx=x[region]-float(a[0])
        dz=z[region]-float(a[1])
        length=math.dist(a[:2],b[:2])
        tx,tz,slope=map(float,(b-a)/length)
        along=tx*dx+tz*dz
        across=np.abs(tx*dz-tz*dx)
        along_grade=slope
        if contrast and not width:
            # A tilted cone is still a linear envelope. Its apparent
            # longitudinal slope changes in the opposite direction.
            lean_x=contrast*math.cos(bearing)
            lean_z=contrast*math.sin(bearing)
            along_grade-=grade*(tx*lean_x+tz*lean_z)
        if abs(along_grade)>=grade:
            # The extremum for a steep crest is at the higher endpoint.
            t=length if along_grade>0 else 0
        else:
            offset=along_grade/math.sqrt((grade-along_grade)*(grade+along_grade))
            t=np.clip(along+offset*(np.maximum(across-width,0) if width else across),0,length)
        crest=float(a[2])+slope*t
        distance=np.hypot(across,along-t)
        if width:
            # Widen a crest into a bench. Along a sloping segment use
            # perpendicular sections so the shelf follows the guide.
            distance=np.maximum(distance-width,0)
        if contrast and not width:
            distance-=lean_x*(dx-tx*t)+lean_z*(dz-tz*t)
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
        np.maximum(target,candidate,out=target)
    if shape:
        _shape(field,shape,seed,step,spec['spacing_m'])
    if apron:
        # Broader uplift beneath a chain of crests. Keep drainage and
        # explicit valleys downstream of this regional contribution.
        stride=1
        sigma=spec['spacing_m']/step
        while stride*8<=sigma and (len(field)-1)%(stride*2)==0:
            stride*=2
        support=nd.gaussian_filter(field[::stride,::stride],min(sigma,len(field))/stride)
        if stride>1:
            support=nd.zoom(support,len(field)/len(support),order=1)
        field+=apron*support
    if field is not uplift:
        np.maximum(uplift,field,out=uplift)
